//  String library extensions.
//
//  Copyright (C) 2024, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#pragma once

#include <string>
#include <string_view>
#include <algorithm>
#include <vector>
#include <type_traits>
#include <functional>
#include <concepts>
#include <charconv>
#include <optional>
#include <set>
#include <unordered_set>
#include <stdexcept>
#include <map>
#include <memory>
#include <ranges>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <iomanip>  // std::quoted
#include <version>  // __cpp_lib_* feature-test macros

#ifdef __cpp_lib_format
#include <format>
#else
#include <cstdio>
#endif

#include "strjoin.hpp"
#include "utf8ext.hpp"

namespace cppwheels {

// Suffix conventions for function names:
//    s  - returns an std::string
//    sv - returns an std::string_view
//    rf - returns a reference to the object
//
// Prefix conventions for function names:
//    l  - left or lowercase
//    r  - right
//    u  - uppercase
//
// Notes since C++17:
// . Overloading std::string_view with const std::string& is not recommended.
// . std::string_view& is not recommended.

using TStrVec = std::vector<std::string>;
using TSvVec  = std::vector<std::string_view>;

using TStrSet  = std::set<std::string>;
using TStrMSet = std::multiset<std::string>;

using TStrUoSet  = std::unordered_set<std::string>;
using TStrUoMSet = std::unordered_multiset<std::string>;

using TStrPair = std::pair<std::string, std::string>;
using TSvPair  = std::pair<std::string_view, std::string_view>;

using TStrMap  = std::map<std::string, std::string, std::less<>>;  // no temporary std::string needed for find("literal"sv)
using TSvMap   = std::map<std::string_view, std::string_view>;
using TStrMMap = std::multimap<std::string, std::string>;

//------------------------------------------------------------------------
// Internal formatting helper shared by the HTML/URL escaping code.
//------------------------------------------------------------------------
namespace detail {

// Width of the hexadecimal text produced by fmt_char. The std::format
// branch requires compile-time format strings, so the width is selected
// via this tag instead of a runtime pattern.
enum class hex_width : std::uint8_t { two, four };

#ifdef __cpp_lib_format
inline void fmt_char(std::string& dest, hex_width width, char c)
{
    const auto value = static_cast<unsigned int>(static_cast<unsigned char>(c));
    if (width == hex_width::four)
        dest += std::format("{:04X}", value);
    else
        dest += std::format("{:02X}", value);
}
#else
inline void fmt_char(std::string& dest, hex_width width, char c)
{
    char buf[16];
    const auto value = static_cast<unsigned int>(static_cast<unsigned char>(c));
    const int n = std::snprintf(buf, sizeof(buf),
                                 width == hex_width::four ? "%04X" : "%02X", value);
    dest.append(buf, static_cast<std::size_t>(n));
}
#endif

// Deduce the character type of any string-like type convertible to one of
// the standard basic_string_view specializations. Returns void for
// unsupported types, including nullptr_t.
template <typename T>
constexpr auto deduce_char_type() {
    using D = std::remove_cvref_t<T>;
    if constexpr (std::is_void_v<D> || std::is_null_pointer_v<D>) {
        return;
    } else if constexpr (std::convertible_to<const D&, std::string_view>) {
        return char{};
    } else if constexpr (std::convertible_to<const D&, std::u8string_view>) {
        return char8_t{};
    } else if constexpr (std::convertible_to<const D&, std::u16string_view>) {
        return char16_t{};
    } else if constexpr (std::convertible_to<const D&, std::u32string_view>) {
        return char32_t{};
    } else if constexpr (std::convertible_to<const D&, std::wstring_view>) {
        return wchar_t{};
    } else {
        return;
    }
}

template <typename T>
using string_char_t = decltype(deduce_char_type<T>());

// Converts any supported string-like input to std::basic_string_view.
// Runtime null pointers safely map to an empty view.
template <typename T>
[[nodiscard]] constexpr auto to_string_view(const T& s) noexcept
    -> std::basic_string_view<string_char_t<T>> {
    using CharT = string_char_t<T>;
    if constexpr (std::is_pointer_v<std::remove_cvref_t<T>>) {
        return s ? std::basic_string_view<CharT>(s)
                 : std::basic_string_view<CharT>{};
    } else {
        return s;
    }
}

} // namespace detail

//------------------------------------------------------------------------
// Quote a string for embedding in SQL text (single-quoted).
//------------------------------------------------------------------------
template <typename T>
[[nodiscard]] auto sql_quoted(const T& s)
{
    return std::quoted(s, '\'', '\'');
}

//------------------------------------------------------------------------------------------------
constexpr std::string_view left_of (std::string_view src, const char mark,       bool return_empty_if_not_found=true, bool including_mark=false) noexcept;
constexpr std::string_view left_of (std::string_view src, std::string_view mark, bool return_empty_if_not_found=true, bool including_mark=false) noexcept;
constexpr std::string_view right_of(std::string_view src, const char mark,       bool return_empty_if_not_found=true, bool including_mark=false) noexcept;
constexpr std::string_view right_of(std::string_view src, std::string_view mark, bool return_empty_if_not_found=true, bool including_mark=false) noexcept;

constexpr std::string_view left_of_from_tail (std::string_view src,       const char mark, bool return_empty_if_not_found=true, bool including_mark=false) noexcept;
constexpr std::string_view left_of_from_tail (std::string_view src, std::string_view mark, bool return_empty_if_not_found=true, bool including_mark=false) noexcept;
constexpr std::string_view right_of_from_tail(std::string_view src,       const char mark, bool return_empty_if_not_found=true, bool including_mark=false) noexcept;
constexpr std::string_view right_of_from_tail(std::string_view src, std::string_view mark, bool return_empty_if_not_found=true, bool including_mark=false) noexcept;

template <typename T2> inline std::string&  erase_left_at (std::string& src, T2 mark, bool including_mark=true) noexcept;
template <typename T2> inline std::string&  erase_right_at(std::string& src, T2 mark, bool including_mark=true) noexcept;

constexpr std::string_view rightsv(std::string_view sv, std::size_t n=std::string_view::npos) noexcept { n = std::min(n, sv.size()); return {sv.data() + sv.size() - n, n}; }

constexpr std::string_view ltrimsv(std::string_view sv) noexcept { return {std::find_if_not(sv.begin(), sv.end(), [](unsigned char c) {return std::isspace(c);}), sv.end()}; }
inline    std::string      ltrims (std::string_view sv) noexcept { return std::string(ltrimsv(sv)); }
inline    std::string&     ltrimrf(std::string& s)      noexcept { s.erase(s.begin(), std::find_if_not(s.begin(), s.end(), [](unsigned char c) {return std::isspace(c);})); return s; }

constexpr std::string_view rtrimsv(std::string_view sv)  noexcept { return {sv.begin(), std::find_if_not(sv.rbegin(), sv.rend(), [](unsigned char c) {return std::isspace(c);}).base()}; }
inline    std::string      rtrims (std::string_view sv)  noexcept { return std::string(rtrimsv(sv)); }
inline    std::string&     rtrimrf(std::string& s)       noexcept { s.erase(std::find_if_not(s.rbegin(), s.rend(), [](unsigned char c) {return std::isspace(c);}).base(), s.end()); return s; }

constexpr std::string_view trimsv  (std::string_view sv) noexcept { return ltrimsv(rtrimsv(sv)); }
inline    std::string      trims   (std::string_view sv) noexcept { return std::string(ltrimsv(rtrimsv(sv))); }
inline    std::string&     trimrf  (std::string& src)    noexcept;

inline std::string  lcases (std::string_view src) noexcept { std::string dst{}; dst.resize(src.size()); std::transform(src.cbegin(), src.cend(), dst.begin(), [](unsigned char c) noexcept -> char { return static_cast<char>(std::tolower(c)); }); return dst; }
inline std::string  ucases (std::string_view src) noexcept { std::string dst{}; dst.resize(src.size()); std::transform(src.cbegin(), src.cend(), dst.begin(), [](unsigned char c) noexcept -> char { return static_cast<char>(std::toupper(c)); }); return dst; }
inline std::string& lcaserf(std::string& str) noexcept { std::transform(str.begin(), str.end(), str.begin(), [](unsigned char c) -> char {return static_cast<char>(std::tolower(c));}); return str; }
inline std::string& ucaserf(std::string& str) noexcept { std::transform(str.begin(), str.end(), str.begin(), [](unsigned char c) -> char {return static_cast<char>(std::toupper(c));}); return str; }

//------------------------------------------------------------------------------------------------
// Locale-independent ASCII case conversion and comparison.
// Only [A-Z]/[a-z] are touched; high-bit bytes of UTF-8 multibyte sequences
// remain unchanged, so every helper is safe to use on UTF-8 text.
//------------------------------------------------------------------------------------------------

// Matches standard character types plus signed/unsigned char (excludes bool and integers).
template <typename T>
concept ascii_char =
    std::same_as<std::remove_cv_t<T>, char> ||
    std::same_as<std::remove_cv_t<T>, signed char> ||
    std::same_as<std::remove_cv_t<T>, unsigned char> ||
    std::same_as<std::remove_cv_t<T>, wchar_t> ||
    std::same_as<std::remove_cv_t<T>, char8_t> ||
    std::same_as<std::remove_cv_t<T>, char16_t> ||
    std::same_as<std::remove_cv_t<T>, char32_t>;

// Matches string-like types convertible to std::basic_string_view<CharT>
// (rejects nullptr at compile time to avoid undefined behavior in C++20).
template <typename T>
concept ascii_string_like = !std::is_void_v<detail::string_char_t<T>>;

// Matches mutable contiguous character buffers (e.g. std::string, std::span<char>, std::vector<char>).
// Excludes raw C arrays to avoid iterating over uninitialized trailing bytes.
template <typename T>
concept mutable_ascii_string =
    !std::is_array_v<std::remove_reference_t<T>> &&
    std::ranges::contiguous_range<T> &&
    ascii_char<std::ranges::range_value_t<T>> &&
    !std::is_const_v<std::remove_reference_t<std::ranges::range_reference_t<T>>>;

// --- Single-character ASCII case conversion (locale-independent, UTF-8 safe) ---

template <ascii_char CharT>
[[nodiscard]] constexpr CharT ascii_lower(CharT c) noexcept {
    return (c >= CharT{'A'} && c <= CharT{'Z'})
               ? static_cast<CharT>(c + CharT{'a' - 'A'})
               : c;
}

template <ascii_char CharT>
[[nodiscard]] constexpr CharT ascii_upper(CharT c) noexcept {
    return (c >= CharT{'a'} && c <= CharT{'z'})
               ? static_cast<CharT>(c - CharT{'a' - 'A'})
               : c;
}

// --- In-place ASCII case conversion (zero allocation) ---

template <mutable_ascii_string S>
constexpr void ascii_lower_inplace(S& s) noexcept {
    for (auto& c : s) {
        c = ascii_lower(c);
    }
}

template <mutable_ascii_string S>
constexpr void ascii_upper_inplace(S& s) noexcept {
    for (auto& c : s) {
        c = ascii_upper(c);
    }
}

// --- Returning ASCII case conversion ---
// Kept inline (non-constexpr) for GCC 11 libstdc++ compatibility.

template <ascii_string_like S>
[[nodiscard]] inline auto ascii_lower(const S& s)
    -> std::basic_string<detail::string_char_t<S>> {
    using CharT = detail::string_char_t<S>;
    std::basic_string<CharT> out(detail::to_string_view(s));
    ascii_lower_inplace(out);
    return out;
}

template <ascii_string_like S>
[[nodiscard]] inline auto ascii_upper(const S& s)
    -> std::basic_string<detail::string_char_t<S>> {
    using CharT = detail::string_char_t<S>;
    std::basic_string<CharT> out(detail::to_string_view(s));
    ascii_upper_inplace(out);
    return out;
}

// --- Heterogeneous ASCII case-insensitive equality ---

template <ascii_string_like A, ascii_string_like B>
    requires std::same_as<detail::string_char_t<A>, detail::string_char_t<B>>
[[nodiscard]] constexpr bool ascii_iequals(const A& a, const B& b) noexcept {
    const auto sa = detail::to_string_view(a);
    const auto sb = detail::to_string_view(b);
    if (sa.size() != sb.size()) {
        return false;
    }
    for (std::size_t i = 0; i < sa.size(); ++i) {
        if (ascii_lower(sa[i]) != ascii_lower(sb[i])) {
            return false;
        }
    }
    return true;
}

//------------------------------------------------------------------------------------------------
// Split options. Multiple options are combined with operator|.
//------------------------------------------------------------------------------------------------
enum class split_option : std::uint8_t {
    none     = 0,
    trim     = 1 << 0,
    noempty  = 1 << 1
};

constexpr split_option operator|(split_option a, split_option b) noexcept
{
    return static_cast<split_option>(
        static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
}

[[nodiscard]] constexpr bool has_split_option(split_option set, split_option test) noexcept
{
    return static_cast<std::uint8_t>(set) & static_cast<std::uint8_t>(test);
}

template <typename T> class  splitiv;
template <typename T> inline TStrVec& splits (TStrVec& dst, const std::string& src, T delimiters, split_option opt=split_option::none) noexcept;
template <typename T> inline TStrVec  splits (const std::string& src, T delimiters, split_option opt=split_option::none) noexcept { TStrVec dst; splits(dst,src,delimiters,opt); return dst; }
template <typename T> inline TSvVec   splitsv(std::string_view src, T delimiters, split_option opt=split_option::none) noexcept;

template <typename T> inline TSvPair splitpairsv(std::string_view src, T separator, bool itrim=true) noexcept;

// Find and replace every occurrence (intentionally avoids <regex> in small projects):
       std::string  replall(std::string_view src, std::string_view sfind, std::string_view swith);
inline std::string& replall(std::string& src, const char cfind, const char cwith) noexcept { std::replace(src.begin(),src.end(),cfind,cwith); return src; }

// Remove the trailing comment starting at the rightmost marker character, e.g. '#' or ';'.
constexpr std::string_view  rmcommsv  (std::string_view  srcv, const char mark='#', bool itrim=true) noexcept;

// Scanning over string_view windows delimited by left and right markers:
template <typename T1, typename T2> constexpr std::string_view lrmarksv (std::string_view sv, T1 leftmark, T2 rightmark, std::size_t begin_pos=0) noexcept;
template <typename T1, typename T2> inline TSvVec           strwinsvv(std::string_view sv, T1 leftmark, T2 rightmark, std::size_t begin_pos=0) noexcept;
template <typename T1, typename T2> class strwinsv;
inline TSvVec multiwinsvv(std::string_view sv, const std::vector<TSvPair> lrmarks, std::size_t begin_pos=0) noexcept;

// Password generation and checking:
enum class PasswordSecurityLevel {LOW,MEDIUM,HIGH};
std::string genPassword(PasswordSecurityLevel level=PasswordSecurityLevel::MEDIUM, std::size_t length=8)  noexcept;
bool        chkPassword(std::string_view password, PasswordSecurityLevel level, std::size_t min_length=4) noexcept;

// Test whether a character range is exactly one integer parsed by
// std::from_chars with no leftover characters.
template<std::integral T = int>
inline bool from_c_succ(const char* first, const char* last, T& value, int base=10) noexcept
{
    auto [ptr,ec] = std::from_chars(first, last, value, base);
    return ec==std::errc{} && ptr==last;
}

// Convert a string_view to an integer without error messages or exceptions.
// Returns std::nullopt on a parse failure or when the value falls outside the
// optional [minvalue, maxvalue] range.
template<std::integral T = int>
inline std::optional<T> str2int(std::string_view sv,
                                std::optional<T> minvalue = {},
                                std::optional<T> maxvalue = {},
                                int base = 10) noexcept
{
    if (sv.empty()) return std::nullopt;

    T value{};
    if (!from_c_succ(sv.data(), sv.data() + sv.size(), value, base)
        || (minvalue.has_value() && value < minvalue.value())
        || (maxvalue.has_value() && value > maxvalue.value()))
        return std::nullopt;

    return value;
}

//------------------------------------------------------------------------------------------------
// Delimiter-position cache for repeated splitting of the same source string.
//------------------------------------------------------------------------------------------------
template <typename T>
class splitiv {
private:
    T delimiters_;
    std::string_view sv_;
    mutable std::vector<std::size_t> delimiters_cache_;
    mutable bool cache_valid_{};

    // Lazily build the delimiter-position cache.
    void build_cache() const {
        if (cache_valid_) return;

        delimiters_cache_.clear();
        std::size_t pos{};
        while (true) {
            const std::size_t found = sv_.find_first_of(delimiters_, pos);
            if (found == std::string::npos) break;

            delimiters_cache_.push_back(found);
            pos = found + 1;
        }
        delimiters_cache_.push_back(sv_.size());
        cache_valid_ = true;
    }

public:
    explicit splitiv(T delimiters): delimiters_(delimiters), sv_("") {}
    splitiv(const std::string& src, T delimiters): delimiters_(delimiters), sv_(src) {}

    // Attach a new source string.
    void reset(const std::string& src) {
        sv_ = src;
        cache_valid_ = false;
    }

    splitiv& operator=(const std::string& src) { reset(src); return *this; }

    [[nodiscard]] std::size_t size() const {
        if (!cache_valid_) build_cache();
        return delimiters_cache_.size();
    }

    // Access a token by index.
    std::string_view operator[](std::size_t n) const {
        if (!cache_valid_) build_cache();
        if (n >= delimiters_cache_.size())
            throw std::out_of_range("splitiv: token index out of range");

        const std::size_t start = (n == 0) ? 0 : delimiters_cache_[n-1] + 1;
        const std::size_t end = delimiters_cache_[n];
        return sv_.substr(start, end - start);
    }

    // Iterate every token via a callback.
    template <typename F>
    void for_each(F&& callback) const {
        std::size_t start{};
        sv_.find_first_of(delimiters_, 0, [&](std::size_t found) {
            callback(sv_.substr(start, found - start));
            start = found + 1;
            return false; // keep scanning
        });
    }
};

//------------------------------------------------------------------------------------------------
template <typename T>
TStrVec& splits(TStrVec& dst, const std::string& src, T delimiters, split_option opt) noexcept
{
    dst.clear();
    if (src.empty()) return dst;

    const char* const data{src.data()};
    const std::size_t src_len{src.size()};
    std::size_t start{};

    // Reserve capacity based on a heuristic estimate.
    if (dst.capacity() < 16) {
        dst.reserve(src_len / 8 + 2);  // empirical: one delimiter per eight characters
    }

    if constexpr (std::is_same_v<std::remove_cv_t<T>, char>) {
        // Optimized path for a single-character delimiter.
        while (true) {
            const std::size_t end {src.find(delimiters, start)};
            const bool is_end {end == std::string::npos};
            const std::size_t len {(is_end?src_len:end) - start};
            std::string s(data+start, len);
            if (has_split_option(opt, split_option::trim)) trimrf(s);
            if (!s.empty() || !has_split_option(opt, split_option::noempty)) dst.push_back(std::move(s));
            if (is_end) break;
            start = end + 1;
        }
    } else {
        // General path for a multi-character delimiter set.
        const std::string_view delims{delimiters};

        while (true) {
            const std::size_t end {src.find_first_of(delims, start)};
            const bool is_end {end == std::string::npos};
            const std::size_t len {(is_end?src_len:end) - start};
            std::string s(data+start, len);
            if (has_split_option(opt, split_option::trim)) trimrf(s);
            if (!s.empty() || !has_split_option(opt, split_option::noempty)) dst.push_back(std::move(s));
            if (is_end) break;
            start = end + 1;
        }
    }

    // Release excess capacity to avoid over-allocation.
    if (dst.capacity() > dst.size() * 4) {
        dst.shrink_to_fit();
    }

    return dst;
}

//------------------------------------------------------------------------------------------------
template <typename T>
TSvVec splitsv(std::string_view src, T delimiters, split_option opt) noexcept
{
    TSvVec dst;
    if (src.empty()) return dst;

    const char* const data{src.data()};
    const std::size_t src_len {src.size()};
    std::size_t start {};

    if constexpr (std::is_same_v<std::remove_cv_t<T>, char>) {
        // Optimized path for a single-character delimiter.
        while (true) {
            const std::size_t end {src.find(delimiters, start)};
            const bool is_end  {end == std::string_view::npos};
            const std::size_t len {(is_end? src_len:end) - start};
            std::string_view sv(data+start, len);
            if (has_split_option(opt, split_option::trim)) sv = trimsv(sv);
            if (!sv.empty() || !has_split_option(opt, split_option::noempty)) dst.push_back(sv);
            if (is_end) break;
            start = end + 1;
        }
    } else {
        // General path for a multi-character delimiter set.
        const std::string_view delims(delimiters);
        while (true) {
            const std::size_t end {src.find_first_of(delims, start)};
            const bool is_end  {end == std::string_view::npos};
            const std::size_t len {(is_end? src_len:end) - start};
            std::string_view sv(data+start, len);
            if (has_split_option(opt, split_option::trim)) sv = trimsv(sv);
            if (!sv.empty() || !has_split_option(opt, split_option::noempty)) dst.push_back(sv);
            if (is_end) break;
            start = end + 1;
        }
    }

    return dst;
}

//------------------------------------------------------------------------------------------------
std::string& trimrf(std::string& src) noexcept
{
    src.erase(std::find_if_not(src.rbegin(), src.rend(), [](unsigned char c) {return std::isspace(c);}).base(), src.end());
    src.erase(src.begin(), std::find_if_not(src.begin(), src.end(), [](unsigned char c) {return std::isspace(c);}));
    return src;
}

//------------------------------------------------------------------------------------------------
template <typename T1, typename T2>
class strwinsv {
private:
    std::string_view src;
    T1 leftmark;
    T2 rightmark;
    std::size_t current_pos{};

    template <typename T>
    std::size_t find_mark(T mark, std::size_t pos) const {
        if constexpr (std::is_same_v<std::remove_cv_t<T>, char>)
            return src.find(mark, pos);
        else
            return src.find(std::string_view(mark), pos);
    }

public:
    std::string_view winsv;

    strwinsv(std::string_view s, T1 lm, T2 rm, std::size_t begin_pos = 0)
        : src(s), leftmark(lm), rightmark(rm), current_pos(begin_pos) {}

    bool next() {
        const std::size_t lpos {find_mark(leftmark, current_pos)};
        if (lpos == std::string_view::npos) return false;

        std::size_t start {lpos};
        if constexpr (std::is_same_v<std::remove_cv_t<T1>, char>)
            start += 1;
        else
            start += leftmark.size();

        const std::size_t rpos = find_mark(rightmark, start);
        if (rpos == std::string_view::npos) return false;

        winsv = src.substr(start, rpos - start);

        if constexpr (std::is_same_v<std::remove_cv_t<T2>, char>)
            current_pos = rpos + 1;
        else
            current_pos = rpos + rightmark.size();

        return true;
    }
};

//------------------------------------------------------------------------------------------------
template <typename T1, typename T2>
constexpr std::string_view lrmarksv(std::string_view sv, T1 leftmark, T2 rightmark, std::size_t begin_pos) noexcept
{
    auto findmark = [&sv](auto mark, std::size_t pos) {
        if constexpr (std::is_same_v<std::remove_cv_t<decltype(mark)>, char>)
            return sv.find(mark, pos);
        else
            return sv.find(std::string_view(mark), pos);
    };

    const std::size_t lpos {findmark(leftmark, begin_pos)};
    if (lpos == std::string_view::npos) return {};

    std::size_t start {lpos};
    if constexpr (std::is_same_v<std::remove_cv_t<T1>, char>)
        start += 1;
    else
        start += std::string_view(leftmark).size();

    const std::size_t rpos {findmark(rightmark, start)};
    if (rpos == std::string_view::npos) return {};

    return sv.substr(start, rpos - start);
}

//------------------------------------------------------------------------------------------------
template <typename T1, typename T2>
TSvVec strwinsvv(std::string_view sv, T1 leftmark, T2 rightmark, std::size_t begin_pos) noexcept
{
    TSvVec results;
    strwinsv<T1, T2> scanner(sv, leftmark, rightmark, begin_pos);
    if constexpr (std::is_same_v<std::remove_cv_t<T1>, char> && std::is_same_v<std::remove_cv_t<T2>, char>)
        results.reserve(sv.size() / 8);  // heuristic reserve: one match per eight characters
    while (scanner.next()) results.emplace_back(scanner.winsv);
    results.shrink_to_fit();
    return results;
}

//------------------------------------------------------------------------------------------------
// The separator is either a character or a STRING. Examples:
//      splitpairsv("key=value", '=');        // {"key", "value"}
//      splitpairsv("key=>value", "=>");      // {"key", "value"}
template <typename T>
TSvPair splitpairsv(std::string_view src, T separator, bool itrim) noexcept
{
    std::size_t pos {std::string_view::npos};
    std::size_t delimiter_length {};

    if constexpr (std::is_same_v<std::remove_cv_t<T>, char>) {
        pos = src.find(separator);
        delimiter_length = 1;
    } else {
        const std::string_view sv_delimiter(separator);
        pos = src.find(sv_delimiter);
        delimiter_length = sv_delimiter.size();
    }

    if (pos == std::string_view::npos || delimiter_length == 0)
        return {itrim?trimsv(src):src, {}};

    const std::size_t second_start {pos+delimiter_length};
    return {
        itrim? trimsv(src.substr(0, pos)) : src.substr(0, pos),
        second_start<src.size()? (itrim? trimsv(src.substr(second_start)) : src.substr(second_start)) : std::string_view{}
    };
}

//------------------------------------------------------------------------------------------------
// If the first character is the marker, the whole string is a comment; otherwise
// the comment runs from the rightmost marker to the end of the string.
constexpr std::string_view rmcommsv(std::string_view srcv, const char mark, bool itrim) noexcept
{
    if (itrim) srcv = trimsv(srcv);
    if (srcv.empty() || srcv[0]==mark) return {};

    const std::size_t comment_pos = srcv.rfind(mark);
    if (comment_pos == std::string_view::npos) return srcv;
    return itrim? rtrimsv(srcv.substr(0, comment_pos)) : srcv.substr(0, comment_pos);
}

//------------------------------------------------------------------------------------------------
constexpr std::string_view left_of(std::string_view src, const char mark, bool return_empty_if_not_found, bool including_mark) noexcept
{
    if (const std::size_t pos = src.find(mark); pos != std::string_view::npos) {
        return src.substr(0, including_mark ? pos + 1 : pos);
    }
    return return_empty_if_not_found ? std::string_view{} : src;
}
constexpr std::string_view left_of(std::string_view src, std::string_view mark, bool return_empty_if_not_found, bool including_mark) noexcept
{
    if (const std::size_t pos = src.find(mark); pos != std::string_view::npos) {
        return src.substr(0, including_mark ? pos + mark.size() : pos);
    }
    return return_empty_if_not_found ? std::string_view{} : src;
}

// -----------------------------------------------------------------------------
constexpr std::string_view right_of(std::string_view src, const char mark, bool return_empty_if_not_found, bool including_mark) noexcept
{
    if (const std::size_t pos = src.find(mark); pos != std::string_view::npos) {
        return src.substr(including_mark ? pos : pos + 1);
    }
    return return_empty_if_not_found ? std::string_view{} : src;
}
constexpr std::string_view right_of(std::string_view src, std::string_view mark, bool return_empty_if_not_found, bool including_mark) noexcept
{
    if (const std::size_t pos = src.find(mark); pos != std::string_view::npos) {
        return src.substr(including_mark ? pos : pos + mark.size());
    }
    return return_empty_if_not_found ? std::string_view{} : src;
}
// -----------------------------------------------------------------------------
constexpr std::string_view left_of_from_tail(std::string_view src, const char mark, bool return_empty_if_not_found, bool including_mark) noexcept
{
    if (const std::size_t pos = src.rfind(mark); pos != std::string_view::npos) {
        return src.substr(0, including_mark ? pos + 1 : pos);
    }
    return return_empty_if_not_found ? std::string_view{} : src;
}
constexpr std::string_view left_of_from_tail(std::string_view src, std::string_view mark, bool return_empty_if_not_found, bool including_mark) noexcept
{
    if (const std::size_t pos = src.rfind(mark); pos != std::string_view::npos) {
        return src.substr(0, including_mark ? pos + mark.size() : pos);
    }
    return return_empty_if_not_found ? std::string_view{} : src;
}

// -----------------------------------------------------------------------------
constexpr std::string_view right_of_from_tail(std::string_view src, const char mark, bool return_empty_if_not_found, bool including_mark) noexcept
{
    if (const std::size_t pos = src.rfind(mark); pos != std::string_view::npos) {
        return src.substr(including_mark ? pos : pos + 1);
    }
    return return_empty_if_not_found ? std::string_view{} : src;
}
constexpr std::string_view right_of_from_tail(std::string_view src, std::string_view mark, bool return_empty_if_not_found, bool including_mark) noexcept
{
    if (const std::size_t pos = src.rfind(mark); pos != std::string_view::npos) {
        return src.substr(including_mark ? pos : pos + mark.size());
    }
    return return_empty_if_not_found ? std::string_view{} : src;
}

//------------------------------------------------------------------------------------------------
template <typename T2>
inline std::string& erase_left_at(std::string& src, T2 mark, bool including_mark) noexcept
{
    const std::size_t pos {src.find(mark)};
    if (pos == std::string::npos) return src;

    std::size_t erase_len {pos};
    if (including_mark) {
        if constexpr (std::is_same_v<std::remove_cv_t<T2>, char>)
            erase_len += 1;
        else
            erase_len += std::string_view(mark).size();
    }

    if (erase_len >= src.size())
        src.clear();
    else
        src.erase(0, erase_len);

    return src;
}
//------------------------------------------------------------------------------------------------
template <typename T2>
inline std::string& erase_right_at(std::string& src, T2 mark, bool including_mark) noexcept
{
    const std::size_t pos {src.find(mark)};
    if (pos == std::string::npos) return src;

    std::size_t erase_pos {pos};
    if (!including_mark) {
        if constexpr (std::is_same_v<std::remove_cv_t<T2>, char>)
            erase_pos += 1;
        else
            erase_pos += std::string_view(mark).size();
    }

    return src.erase(erase_pos);
}
//------------------------------------------------------------------------------------------------
TSvVec multiwinsvv(std::string_view sv, const std::vector<TSvPair> lrmarks, std::size_t begin_pos) noexcept
{
    TSvVec results;
    results.reserve(lrmarks.size());
    std::size_t current_search_pos {begin_pos};

    for (const auto& [left_mark,right_mark] : lrmarks) {
        const std::size_t lpos {sv.find(left_mark, current_search_pos)};
        if (lpos == std::string_view::npos) {
            results.emplace_back();
            continue;
        }
        const std::size_t start_content_pos {lpos + left_mark.length()};
        const std::size_t rpos {sv.find(right_mark, start_content_pos)};
        if (rpos == std::string_view::npos) {
            results.emplace_back();
            continue;
        }
        results.emplace_back(sv.substr(start_content_pos, rpos - start_content_pos));
        current_search_pos = rpos + right_mark.length();
    }
    return results;
}
//------------------------------------------------------------------------------------------------

} // namespace cppwheels
