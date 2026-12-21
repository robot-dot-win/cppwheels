//  Algorithm library extensions.
//
//  Copyright (C) 2025, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

// inContainer      - test whether an element is present in a container
// subContainer     - remove the elements (or their keys) of one container contained in another (difference/except)
// uniContainer     - add all elements of one container into another (union)
// mvtoContainer    - move all elements from one container into another

#pragma once

#include <vector>
#include <list>
#include <forward_list>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <type_traits>
#include <optional>
#include <algorithm>
#include <cmath>
#include <concepts>
#include <ranges>
#include <utility>

namespace cppwheels {

// ==================== Concepts ====================

template <typename Container>
concept SequentialContainer
    = std::is_same_v<std::decay_t<Container>, std::vector<typename Container::value_type>> ||
      std::is_same_v<std::decay_t<Container>, std::list<typename Container::value_type>> ||
      std::is_same_v<std::decay_t<Container>, std::forward_list<typename Container::value_type>>;

template <typename Container>
concept OrderedAssociativeContainer
    = std::is_same_v<std::decay_t<Container>, std::map<typename Container::key_type, typename Container::mapped_type>> ||
      std::is_same_v<std::decay_t<Container>, std::multimap<typename Container::key_type, typename Container::mapped_type>> ||
      std::is_same_v<std::decay_t<Container>, std::set<typename Container::value_type>> ||
      std::is_same_v<std::decay_t<Container>, std::multiset<typename Container::value_type>>;

template <typename Container>
concept UnorderedAssociativeContainer
    = std::is_same_v<std::decay_t<Container>, std::unordered_map<typename Container::key_type, typename Container::mapped_type>> ||
      std::is_same_v<std::decay_t<Container>, std::unordered_multimap<typename Container::key_type, typename Container::mapped_type>> ||
      std::is_same_v<std::decay_t<Container>, std::unordered_set<typename Container::value_type>> ||
      std::is_same_v<std::decay_t<Container>, std::unordered_multiset<typename Container::value_type>>;

template <typename Container>
concept AssociativeContainer = OrderedAssociativeContainer<Container> || UnorderedAssociativeContainer<Container>;

template <typename Container>
concept ForwardListContainer = std::is_same_v<std::decay_t<Container>, std::forward_list<typename Container::value_type>>;

// ==================== Type traits (for key extraction) ====================

template <typename Container>
struct container_key { using type = typename Container::value_type; };

// Specializations for key-value containers.
template <typename Key, typename T, typename... Args>
struct container_key<std::map<Key, T, Args...>> { using type = Key; };
template <typename Key, typename T, typename... Args>
struct container_key<std::multimap<Key, T, Args...>> { using type = Key; };
template <typename Key, typename T, typename... Args>
struct container_key<std::unordered_map<Key, T, Args...>> { using type = Key; };
template <typename Key, typename T, typename... Args>
struct container_key<std::unordered_multimap<Key, T, Args...>> { using type = Key; };

// Specializations for set containers.
template <typename Key, typename... Args>
struct container_key<std::set<Key, Args...>> { using type = Key; };
template <typename Key, typename... Args>
struct container_key<std::multiset<Key, Args...>> { using type = Key; };
template <typename Key, typename... Args>
struct container_key<std::unordered_set<Key, Args...>> { using type = Key; };
template <typename Key, typename... Args>
struct container_key<std::unordered_multiset<Key, Args...>> { using type = Key; };

template <typename Container>
using container_key_t = typename container_key<Container>::type;

// Key extraction ---------------------------------------
template <typename Container>
struct key_extractor {
    static const auto& get(const typename Container::value_type& elem) { return elem; }
};

// Specializations for map-like containers.
template <typename Key, typename T, typename... Args>
struct key_extractor<std::map<Key, T, Args...>> {
    static const Key& get(const typename std::map<Key, T, Args...>::value_type& elem) { return elem.first; }
};
template <typename Key, typename T, typename... Args>
struct key_extractor<std::multimap<Key, T, Args...>> {
    static const Key& get(const typename std::multimap<Key, T, Args...>::value_type& elem) { return elem.first; }
};
template <typename Key, typename T, typename... Args>
struct key_extractor<std::unordered_map<Key, T, Args...>> {
    static const Key& get(const typename std::unordered_map<Key, T, Args...>::value_type& elem) { return elem.first; }
};
template <typename Key, typename T, typename... Args>
struct key_extractor<std::unordered_multimap<Key, T, Args...>> {
    static const Key& get(const typename std::unordered_multimap<Key, T, Args...>::value_type& elem) { return elem.first; }
};

// Test whether a type exposes a nested ::value_type.
template <typename C>
concept HasValueType = requires { typename C::value_type; };

// Test whether a container can be cleared.
template <typename C>
concept Clearable = requires(C& c) { c.clear(); };

// Test whether a container accepts elements via push_back or insert (movably).
template <typename C, typename ElementType = typename C::value_type>
concept MovableElementSink =
    requires(C& c, ElementType&& e) { c.push_back(std::move(e)); } ||
    requires(C& c, ElementType&& e) { c.insert(std::move(e)); };

// Test whether a container exposes reserve() and size().
template <typename C>
concept Reservable = requires(C& c, typename C::size_type n) {
    { c.reserve(n) };
    { c.size() } -> std::convertible_to<typename C::size_type>;
};

// Test whether a container accepts elements via push_back or insert (by copy).
template <typename C, typename ElementType = typename C::value_type>
concept CopyableElementSink =
    requires(C& c, const ElementType& e) { c.push_back(e); } ||
    requires(C& c, const ElementType& e) { c.insert(e); };

// Test whether a container supports C++17 node extraction.
template<typename ContainerB_t>
concept ExtractSupportingContainer =
    requires(ContainerB_t& cb) {
        typename ContainerB_t::node_type;
        { cb.extract(cb.begin()) } -> std::same_as<typename ContainerB_t::node_type>;
    } &&
    requires(typename ContainerB_t::node_type& nh) {
        { std::move(nh.value()) };
        { !nh.empty() } -> std::convertible_to<bool>;
    };

// ==================== Cost calculation ====================
template <typename Container>
constexpr double lookup_cost_per_element(std::size_t container_size) {
    if constexpr (SequentialContainer<Container>) {
        return static_cast<double>(container_size); // O(n) linear search
    } else if constexpr (OrderedAssociativeContainer<Container>) {
        return std::log2(static_cast<double>(container_size) + 1.0); // O(log n)
    } else if constexpr (UnorderedAssociativeContainer<Container>) {
        return 1.0; // O(1) hash lookup
    } else {
        return static_cast<double>(container_size); // default to linear for unknown types
    }
}

//------------------------------------------------------------------------------------------------
// Since C++20 most container types provide contains(), and all provide find().
template <typename Container, typename Element>
inline bool inContainer(const Container& c, const Element& e) {
    if constexpr (requires { c.contains(e); }) return c.contains(e);
    else  return std::find(c.begin(), c.end(), e) != c.end();
}

//------------------------------------------------------------------------------------------------
// subContainer - subtract the elements (or their keys) of A that are contained in B.
//
// Supported container types:
//      vector, list, forward_list, map, multimap, set, multiset,
//      unordered_map, unordered_multimap, unordered_set, unordered_multiset
//
template <typename ContainerA, typename ContainerB>
ContainerA& subContainer(ContainerA& a, const ContainerB& b) {
    using KeyType = container_key_t<ContainerA>;
    static_assert(std::is_same_v<KeyType, container_key_t<ContainerB>>,
                  "Container key types must be compatible");

    const std::size_t a_size = std::distance(a.begin(), a.end());
    const std::size_t b_size = std::distance(b.begin(), b.end());

    // Calculate the potential strategy costs.
    enum Strategy { ScanA, HashB, ScanB };
    std::optional<double> costs[3];

    const double scan_a_cost = a_size * lookup_cost_per_element<ContainerB>(b_size);
    const double scan_b_cost = b_size * lookup_cost_per_element<ContainerA>(a_size);

    costs[ScanA] = scan_a_cost;
    costs[ScanB] = scan_b_cost;

    // HashB is only valid when B is a sequential container.
    if constexpr (SequentialContainer<ContainerB>) {
        costs[HashB] = static_cast<double>(b_size + a_size); // O(B) build + O(A) scan
    }

    // Select the cheapest strategy.
    Strategy best_strategy = ScanA;
    double min_cost = scan_a_cost;

    for (int i = 1; i < 3; ++i)
        if (costs[i].has_value() && costs[i] < min_cost) {
            min_cost = *costs[i];
            best_strategy = static_cast<Strategy>(i);
        }

    // Execute the selected strategy.
    switch (best_strategy) {
    case ScanA: {
        // Scan A and remove elements present in B.
        auto predicate = [&](const auto& elem) {
            const KeyType& key = key_extractor<ContainerA>::get(elem);
            if constexpr (AssociativeContainer<ContainerB>)
                return b.find(key) != b.end();
            else
                return std::any_of(b.begin(), b.end(),
                    [&](const auto& belem) { return key_extractor<ContainerB>::get(belem) == key; });
        };

        if constexpr (SequentialContainer<ContainerA>)
            if constexpr (ForwardListContainer<ContainerA>) {
                auto prev = a.before_begin();
                auto curr = a.begin();
                while (curr != a.end())
                    if (predicate(*curr))  curr = a.erase_after(prev);
                    else { prev = curr; ++curr; }
            } else
                a.erase(std::remove_if(a.begin(), a.end(), predicate), a.end());
        else
            for (auto it = a.begin(); it != a.end(); )
                if (predicate(it)) it = a.erase(it); else ++it;
        break; }
    case HashB: {
        // Build a hash set from B and remove matching elements from A.
        std::unordered_set<KeyType> b_keys;
        for (const auto& elem : b)
            b_keys.insert(key_extractor<ContainerB>::get(elem));

        auto predicate = [&](const auto& elem) {
            return b_keys.contains(key_extractor<ContainerA>::get(elem));
        };

        if constexpr (SequentialContainer<ContainerA>)
            if constexpr (ForwardListContainer<ContainerA>) {
                auto prev = a.before_begin();
                auto curr = a.begin();
                while (curr != a.end())
                    if (predicate(*curr)) curr = a.erase_after(prev);
                    else { prev = curr; ++curr; }
            } else
                a.erase(std::remove_if(a.begin(), a.end(), predicate), a.end());
        else
            for (auto it = a.begin(); it != a.end(); )
                if (predicate(it)) it = a.erase(it); else ++it;
        break; }
    case ScanB: {
        // Scan B and erase matching elements from A.
        for (const auto& elem : b) {
            const KeyType& key = key_extractor<ContainerB>::get(elem);
            if constexpr (AssociativeContainer<ContainerA>)
                a.erase(key);
            else
                if constexpr (ForwardListContainer<ContainerA>) {
                    auto prev = a.before_begin();
                    auto curr = a.begin();
                    while (curr != a.end())
                        if (key_extractor<ContainerA>::get(*curr) == key) curr = a.erase_after(prev);
                        else { prev = curr; ++curr; }
                } else
                    a.erase(std::remove_if(a.begin(), a.end(),
                                           [&](const auto& e) { return key_extractor<ContainerA>::get(e) == key; }),
                                           a.end());
        }
        break; }
    }

    return a;
}

//------------------------------------------------------------------------------------------------
// mvtoContainer - move all elements of container B into A.
//
// Supported container types:
//      vector, set, multiset, unordered_set, unordered_multiset, map, multimap
//
template <typename ContainerA,typename ContainerB>
requires HasValueType<ContainerA> &&
         HasValueType<ContainerB> &&
         std::same_as<typename ContainerA::value_type, typename ContainerB::value_type> &&
         std::is_move_constructible_v<typename ContainerA::value_type> &&
         MovableElementSink<ContainerA, typename ContainerA::value_type> &&
         std::ranges::input_range<ContainerB> &&
         Clearable<ContainerB>
ContainerA& mvtoContainer(ContainerA& a, ContainerB& b)
{
    if constexpr (std::is_same_v<ContainerA, ContainerB>)
        if (a.empty()) { a = std::move(b); b.clear(); return a; }

    if constexpr (Reservable<ContainerA> && std::ranges::sized_range<ContainerB>)
        if (!std::ranges::empty(b)) a.reserve(a.size() + std::ranges::size(b));

    if constexpr (ExtractSupportingContainer<ContainerB>) {
        // B is a node-based container (set, map, etc.).
        while (!b.empty()) {
            typename ContainerB::node_type node_handle = b.extract(b.begin());
            if (!node_handle.empty()) {
                // Insert the node directly when the containers are compatible;
                // the most efficient path for map-to-map / set-to-set.
                if constexpr (requires(ContainerA& ca, typename ContainerB::node_type&& nh_from_b) { ca.insert(std::move(nh_from_b)); })
                    a.insert(std::move(node_handle));
                // Otherwise extract the value and push/insert it.
                else if constexpr (requires(ContainerA& ca, typename ContainerA::value_type&& val) { ca.push_back(std::move(val)); })
                    a.push_back(std::move(node_handle.value()));
                else if constexpr (requires(ContainerA& ca, typename ContainerA::value_type&& val) { ca.insert(std::move(val)); })
                    a.insert(std::move(node_handle.value()));
            }
        }
    } else {
        // B is a sequence container or does not support node extraction;
        // move the elements one by one.
        if constexpr (requires(ContainerA& ca, typename ContainerA::value_type&& val) { ca.push_back(std::move(val)); }) {
            for (auto&& elem : b) a.push_back(std::move(elem));
        } else if constexpr (requires(ContainerA& ca, typename ContainerA::value_type&& val) { ca.insert(std::move(val)); }) {
            for (auto&& elem : b) a.insert(std::move(elem));
        }
    }

    b.clear();
    return a;
}

//------------------------------------------------------------------------------------------------
// uniContainer - add all elements of container B into A.
//
// Supported container types:
//      vector, set, multiset, unordered_set, unordered_multiset, map, multimap
//
template <typename ContainerA, typename ContainerB>
requires HasValueType<ContainerA> &&
         HasValueType<ContainerB> &&
         std::same_as<typename ContainerA::value_type, typename ContainerB::value_type> &&
         std::is_copy_constructible_v<typename ContainerA::value_type> &&
         CopyableElementSink<ContainerA, typename ContainerA::value_type> &&
         std::ranges::input_range<const ContainerB>
ContainerA& uniContainer(ContainerA& a, const ContainerB& b)
{
    if constexpr (Reservable<ContainerA> && std::ranges::sized_range<const ContainerB>)
        if (!std::ranges::empty(b))
            a.reserve(a.size() + std::ranges::size(b));

    // Copy element by element. The CopyableElementSink concept guarantees
    // that one of the two entry points is available.
    if constexpr (requires(ContainerA& ca, const typename ContainerA::value_type& val) { ca.push_back(val); })
        for (const auto& elem : b)  a.push_back(elem);

    else if constexpr (requires(ContainerA& ca, const typename ContainerA::value_type& val) { ca.insert(val); })
        for (const auto& elem : b)  a.insert(elem);

    return a;
}
//------------------------------------------------------------------------------------------------

} // namespace cppwheels
