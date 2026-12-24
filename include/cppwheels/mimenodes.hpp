//  Zero-copy structural MIME parser (RFC 5322 / RFC 2045 / RFC 2046).
//
//  Header-and-source module, platform-independent.
//
//  Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace cppwheels {

// Parses structure only; performs no transfer-encoding, charset, or RFC 2047/2231 decoding.
// Lifetime contract:
//   1. The source buffer passed to parse() must outlive the mimenodes object and all views.
//   2. node_view / child_range / header_match_range must not outlive or survive a move of mimenodes.
class mimenodes {
public:
    static constexpr std::uint32_t npos = ~std::uint32_t{0};

    enum class error_code : std::uint8_t {
        none = 0,
        max_depth_exceeded,
        max_nodes_exceeded,
        missing_boundary,
        unterminated_multipart
    };

    struct options {
        std::uint32_t max_depth = 32;
        std::uint32_t max_nodes = 4096;
        bool parse_rfc822 = false; // If true, parses message/rfc822 body as a child node.
    };

    // Raw header entry pointing directly into the source buffer.
    // For folded headers, value spans across continuation lines verbatim (keeping internal CRLF/LWS).
    struct header_field {
        std::string_view name;
        std::string_view value;
    };

private:
    struct node_data {
        std::string_view raw;
        std::string_view raw_headers;
        std::string_view body;
        std::string_view preamble;
        std::string_view epilogue;

        std::uint32_t header_begin = 0;
        std::uint32_t header_count = 0;

        std::uint32_t parent = npos;
        std::uint32_t first_child = npos;
        std::uint32_t last_child = npos;
        std::uint32_t next_sibling = npos;
        std::uint32_t child_count = 0;
        std::uint32_t depth = 0;
    };

    std::vector<node_data> nodes_;
    std::vector<header_field> headers_;
    error_code error_ = error_code::none;

    void set_error(error_code ec) noexcept {
        if (error_ == error_code::none) {
            error_ = ec;
        }
    }

    std::uint32_t parse_node(std::string_view src, std::uint32_t parent_idx,
                             std::uint32_t depth, const options& opts);
    void parse_headers(std::uint32_t node_idx, std::string_view src);
    void parse_multipart(std::uint32_t node_idx, std::uint32_t depth, const options& opts);

    static constexpr bool is_lws(char c) noexcept {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    }

    static constexpr bool is_hws(char c) noexcept {
        return c == ' ' || c == '\t';
    }

    static constexpr std::size_t skip_cfws(std::string_view sv, std::size_t pos) noexcept {
        const std::size_t n = sv.size();
        while (pos < n) {
            if (is_lws(sv[pos])) {
                ++pos;
            } else if (sv[pos] == '(') {
                ++pos;
                int depth = 1;
                while (pos < n && depth > 0) {
                    if (sv[pos] == '\\' && pos + 1 < n) {
                        pos += 2;
                    } else if (sv[pos] == '(') {
                        ++depth;
                        ++pos;
                    } else if (sv[pos] == ')') {
                        --depth;
                        ++pos;
                    } else {
                        ++pos;
                    }
                }
            } else {
                break;
            }
        }
        return pos;
    }

    static constexpr std::size_t skip_to_semicolon(std::string_view sv, std::size_t pos) noexcept {
        const std::size_t n = sv.size();
        while (pos < n) {
            pos = skip_cfws(sv, pos);
            if (pos >= n || sv[pos] == ';') {
                break;
            }
            if (sv[pos] == '"') {
                ++pos;
                while (pos < n && sv[pos] != '"') {
                    if (sv[pos] == '\\' && pos + 1 < n) {
                        pos += 2;
                    } else {
                        ++pos;
                    }
                }
                if (pos < n) {
                    ++pos;
                }
            } else {
                ++pos;
            }
        }
        return pos;
    }

public:
    // --- Standalone constexpr ASCII & header helpers ---

    static constexpr char ascii_lower(char c) noexcept {
        return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
    }

    static constexpr bool ascii_iequals(std::string_view a, std::string_view b) noexcept {
        if (a.size() != b.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (ascii_lower(a[i]) != ascii_lower(b[i])) {
                return false;
            }
        }
        return true;
    }

    static constexpr std::string_view trim_lws(std::string_view sv) noexcept {
        std::size_t begin = 0;
        std::size_t end = sv.size();
        while (begin < end && is_lws(sv[begin])) {
            ++begin;
        }
        while (end > begin && is_lws(sv[end - 1])) {
            --end;
        }
        return sv.substr(begin, end - begin);
    }

    // Extracts the primary value before the first unquoted/uncommented ';' or '('.
    // Example: "text/html; charset=\"utf-8\"" -> "text/html"
    static constexpr std::string_view header_main_value(std::string_view value) noexcept {
        std::size_t pos = skip_cfws(value, 0);
        const std::size_t start = pos;
        while (pos < value.size() && value[pos] != ';' && value[pos] != '(') {
            ++pos;
        }
        return trim_lws(value.substr(start, pos - start));
    }

    // Iterates all "; key=value" parameters in a header value without allocating.
    // Quoted values have enclosing quotes stripped; escape sequences are NOT unescaped.
    template <std::invocable<std::string_view, std::string_view> Fn>
    static constexpr void for_each_param(std::string_view value, Fn&& fn) {
        const std::size_t n = value.size();
        std::size_t pos = skip_to_semicolon(value, 0);

        while (pos < n && value[pos] == ';') {
            pos = skip_cfws(value, pos + 1);
            const std::size_t key_start = pos;
            while (pos < n && value[pos] != '=' && value[pos] != ';' &&
                   value[pos] != '(' && !is_lws(value[pos])) {
                ++pos;
            }
            const std::string_view key = value.substr(key_start, pos - key_start);
            pos = skip_cfws(value, pos);

            if (!key.empty() && pos < n && value[pos] == '=') {
                pos = skip_cfws(value, pos + 1);
                std::string_view val;
                if (pos < n && value[pos] == '"') {
                    ++pos;
                    const std::size_t val_start = pos;
                    while (pos < n && value[pos] != '"') {
                        if (value[pos] == '\\' && pos + 1 < n) {
                            pos += 2;
                        } else {
                            ++pos;
                        }
                    }
                    val = value.substr(val_start, pos - val_start);
                    if (pos < n) {
                        ++pos;
                    }
                } else {
                    const std::size_t val_start = pos;
                    while (pos < n && value[pos] != ';' && value[pos] != '(' && !is_lws(value[pos])) {
                        ++pos;
                    }
                    val = value.substr(val_start, pos - val_start);
                }
                fn(key, val);
            }

            pos = skip_to_semicolon(value, pos);
        }
    }

    // Finds the first parameter matching name (ASCII case-insensitive).
    [[nodiscard]] static constexpr std::optional<std::string_view>
    find_param(std::string_view value, std::string_view name) noexcept {
        std::optional<std::string_view> result;
        for_each_param(value, [&](std::string_view k, std::string_view v) noexcept {
            if (!result && ascii_iequals(k, name)) {
                result = v;
            }
        });
        return result;
    }

    // --- Lightweight const-safe range views ---

    // Zero-allocation forward range over all header values matching a given name.
    class header_match_range {
    public:
        class iterator {
            const header_field* cur_ = nullptr;
            const header_field* end_ = nullptr;
            std::string_view name_;

            constexpr void advance() noexcept {
                while (cur_ != end_ && !ascii_iequals(cur_->name, name_)) {
                    ++cur_;
                }
            }

        public:
            using iterator_category = std::forward_iterator_tag;
            using value_type = std::string_view;
            using difference_type = std::ptrdiff_t;
            using pointer = const std::string_view*;
            using reference = const std::string_view&;

            constexpr iterator() noexcept = default;
            constexpr iterator(const header_field* cur, const header_field* end,
                               std::string_view name) noexcept
                : cur_(cur), end_(end), name_(name) {
                advance();
            }

            [[nodiscard]] constexpr reference operator*() const noexcept { return cur_->value; }
            [[nodiscard]] constexpr pointer operator->() const noexcept { return &cur_->value; }

            constexpr iterator& operator++() noexcept {
                ++cur_;
                advance();
                return *this;
            }

            constexpr iterator operator++(int) noexcept {
                iterator tmp = *this;
                ++(*this);
                return tmp;
            }

            [[nodiscard]] constexpr bool operator==(const iterator& other) const noexcept {
                return cur_ == other.cur_;
            }
        };

        constexpr header_match_range(std::span<const header_field> headers,
                                     std::string_view name) noexcept
            : headers_(headers), name_(name) {}

        [[nodiscard]] constexpr iterator begin() const noexcept {
            return iterator(headers_.data(), headers_.data() + headers_.size(), name_);
        }

        [[nodiscard]] constexpr iterator end() const noexcept {
            const auto* e = headers_.data() + headers_.size();
            return iterator(e, e, name_);
        }

        [[nodiscard]] constexpr bool empty() const noexcept {
            return begin() == end();
        }

    private:
        std::span<const header_field> headers_;
        std::string_view name_;
    };

    class child_range;

    // Lightweight 16-byte handle to a single parsed MIME node (pass by value).
    class node_view {
        const mimenodes* owner_ = nullptr;
        std::uint32_t index_ = npos;

        friend class mimenodes;
        friend class child_range;

        constexpr node_view(const mimenodes* owner, std::uint32_t index) noexcept
            : owner_(owner), index_(index) {}

        [[nodiscard]] const node_data& data() const noexcept {
            return owner_->nodes_[index_];
        }

    public:
        constexpr node_view() noexcept = default;

        [[nodiscard]] constexpr bool valid() const noexcept {
            return owner_ != nullptr && index_ != npos;
        }
        [[nodiscard]] constexpr explicit operator bool() const noexcept { return valid(); }
        [[nodiscard]] constexpr bool operator==(const node_view&) const noexcept = default;

        [[nodiscard]] constexpr std::uint32_t index() const noexcept { return index_; }
        [[nodiscard]] std::uint32_t depth() const noexcept { return valid() ? data().depth : 0; }
        [[nodiscard]] bool is_root() const noexcept { return valid() && data().parent == npos; }

        // Raw structural slices (all referencing the original source buffer).
        [[nodiscard]] std::string_view raw() const noexcept { return valid() ? data().raw : std::string_view{}; }
        [[nodiscard]] std::string_view raw_headers() const noexcept { return valid() ? data().raw_headers : std::string_view{}; }
        [[nodiscard]] std::string_view body() const noexcept { return valid() ? data().body : std::string_view{}; }
        [[nodiscard]] std::string_view preamble() const noexcept { return valid() ? data().preamble : std::string_view{}; }
        [[nodiscard]] std::string_view epilogue() const noexcept { return valid() ? data().epilogue : std::string_view{}; }

        // Header access (wire order preserved; lookups are ASCII case-insensitive).
        [[nodiscard]] std::span<const header_field> headers() const noexcept {
            if (!valid()) {
                return {};
            }
            const auto& d = data();
            if (d.header_count == 0) {
                return {};
            }
            return std::span<const header_field>(owner_->headers_.data() + d.header_begin, d.header_count);
        }

        [[nodiscard]] std::optional<std::string_view> header(std::string_view name) const noexcept {
            for (const auto& h : headers()) {
                if (ascii_iequals(h.name, name)) {
                    return h.value;
                }
            }
            return std::nullopt;
        }

        [[nodiscard]] std::string_view header_or(std::string_view name,
                                                 std::string_view fallback = {}) const noexcept {
            return header(name).value_or(fallback);
        }

        [[nodiscard]] bool has_header(std::string_view name) const noexcept {
            return header(name).has_value();
        }

        [[nodiscard]] header_match_range headers_of(std::string_view name) const noexcept {
            return header_match_range(headers(), name);
        }

        [[nodiscard]] std::optional<std::string_view> param(std::string_view header_name,
                                                            std::string_view param_name) const noexcept {
            if (auto hv = header(header_name)) {
                return find_param(*hv, param_name);
            }
            return std::nullopt;
        }

        // Common MIME header accessors (returns empty view if absent; no decoding).
        [[nodiscard]] std::string_view content_type() const noexcept {
            return header_main_value(header_or("Content-Type"));
        }

        [[nodiscard]] std::string_view type() const noexcept {
            const auto ct = content_type();
            const auto slash = ct.find('/');
            return (slash == std::string_view::npos) ? ct : trim_lws(ct.substr(0, slash));
        }

        [[nodiscard]] std::string_view subtype() const noexcept {
            const auto ct = content_type();
            const auto slash = ct.find('/');
            return (slash == std::string_view::npos) ? std::string_view{} : trim_lws(ct.substr(slash + 1));
        }

        [[nodiscard]] bool is_multipart() const noexcept { return ascii_iequals(type(), "multipart"); }
        [[nodiscard]] bool is_rfc822() const noexcept {
            return ascii_iequals(type(), "message") && ascii_iequals(subtype(), "rfc822");
        }

        [[nodiscard]] std::string_view boundary() const noexcept {
            return param("Content-Type", "boundary").value_or(std::string_view{});
        }

        [[nodiscard]] std::string_view charset() const noexcept {
            return param("Content-Type", "charset").value_or(std::string_view{});
        }

        [[nodiscard]] std::string_view content_disposition() const noexcept {
            return header_main_value(header_or("Content-Disposition"));
        }

        [[nodiscard]] bool is_attachment() const noexcept {
            return ascii_iequals(content_disposition(), "attachment");
        }

        [[nodiscard]] std::string_view content_transfer_encoding() const noexcept {
            return trim_lws(header_or("Content-Transfer-Encoding"));
        }

        [[nodiscard]] std::string_view content_id() const noexcept {
            return trim_lws(header_or("Content-ID"));
        }

        // Checks Content-Disposition "filename" first, then falls back to Content-Type "name".
        [[nodiscard]] std::string_view filename() const noexcept {
            if (auto fn = param("Content-Disposition", "filename")) {
                return *fn;
            }
            return param("Content-Type", "name").value_or(std::string_view{});
        }

        // Tree navigation.
        [[nodiscard]] node_view parent() const noexcept {
            return valid() ? node_view(owner_, data().parent) : node_view{};
        }

        [[nodiscard]] node_view first_child() const noexcept {
            return valid() ? node_view(owner_, data().first_child) : node_view{};
        }

        [[nodiscard]] node_view next_sibling() const noexcept {
            return valid() ? node_view(owner_, data().next_sibling) : node_view{};
        }

        [[nodiscard]] std::uint32_t child_count() const noexcept {
            return valid() ? data().child_count : 0;
        }

        [[nodiscard]] bool has_children() const noexcept { return child_count() > 0; }

        [[nodiscard]] node_view child_at(std::size_t pos) const noexcept {
            if (!valid() || pos >= data().child_count) {
                return {};
            }
            std::uint32_t idx = data().first_child;
            for (std::size_t i = 0; i < pos; ++i) {
                idx = owner_->nodes_[idx].next_sibling;
            }
            return node_view(owner_, idx);
        }

        [[nodiscard]] child_range children() const noexcept;
    };

    // Sized forward range over direct children of a node.
    class child_range {
    public:
        class iterator {
            const mimenodes* owner_ = nullptr;
            std::uint32_t idx_ = npos;

        public:
            using iterator_concept = std::forward_iterator_tag;
            using iterator_category = std::input_iterator_tag;
            using value_type = node_view;
            using difference_type = std::ptrdiff_t;

            constexpr iterator() noexcept = default;
            constexpr iterator(const mimenodes* owner, std::uint32_t idx) noexcept
                : owner_(owner), idx_(idx) {}

            [[nodiscard]] constexpr node_view operator*() const noexcept {
                return node_view(owner_, idx_);
            }

            iterator& operator++() noexcept {
                idx_ = owner_->nodes_[idx_].next_sibling;
                return *this;
            }

            iterator operator++(int) noexcept {
                iterator tmp = *this;
                ++(*this);
                return tmp;
            }

            [[nodiscard]] constexpr bool operator==(const iterator& other) const noexcept {
                return idx_ == other.idx_;
            }
        };

        constexpr child_range() noexcept = default;
        constexpr child_range(const mimenodes* owner, std::uint32_t first, std::uint32_t count) noexcept
            : owner_(owner), first_(first), count_(count) {}

        [[nodiscard]] constexpr iterator begin() const noexcept { return iterator(owner_, first_); }
        [[nodiscard]] constexpr iterator end() const noexcept { return iterator(owner_, npos); }
        [[nodiscard]] constexpr std::size_t size() const noexcept { return count_; }
        [[nodiscard]] constexpr bool empty() const noexcept { return count_ == 0; }

    private:
        const mimenodes* owner_ = nullptr;
        std::uint32_t first_ = npos;
        std::uint32_t count_ = 0;
    };

    // --- Construction & parsing ---

    mimenodes() noexcept = default;
    mimenodes(const mimenodes&) = default;
    mimenodes& operator=(const mimenodes&) = default;
    mimenodes(mimenodes&&) noexcept = default;
    mimenodes& operator=(mimenodes&&) noexcept = default;

    // Separate 1-arg overloads avoid C++ nested-struct default-member-initializer
    // completeness issues (DR 1397 on GCC 11/12) while keeping options an aggregate.
    [[nodiscard]] static mimenodes parse(std::string_view src, options opts);
    [[nodiscard]] static mimenodes parse(std::string_view src) {
        return parse(src, options{});
    }

    // Explicit overloads avoid ambiguity between string_view and deleted const std::string&&.
    [[nodiscard]] static mimenodes parse(const char* src, options opts) {
        return parse(src ? std::string_view(src) : std::string_view{}, opts);
    }
    [[nodiscard]] static mimenodes parse(const char* src) {
        return parse(src ? std::string_view(src) : std::string_view{}, options{});
    }

    // Disallow temporary std::string to prevent dangling string_view references.
    static mimenodes parse(const std::string&&) = delete;
    static mimenodes parse(const std::string&&, options) = delete;

    // --- Document-level queries ---

    [[nodiscard]] bool ok() const noexcept { return error_ == error_code::none; }
    [[nodiscard]] error_code error() const noexcept { return error_; }
    [[nodiscard]] bool empty() const noexcept { return nodes_.empty(); }
    [[nodiscard]] std::size_t node_count() const noexcept { return nodes_.size(); }

    [[nodiscard]] static constexpr std::string_view error_message(error_code ec) noexcept {
        switch (ec) {
            case error_code::none:                   return "ok";
            case error_code::max_depth_exceeded:     return "maximum MIME nesting depth exceeded";
            case error_code::max_nodes_exceeded:     return "maximum MIME node count exceeded";
            case error_code::missing_boundary:       return "multipart node missing boundary parameter";
            case error_code::unterminated_multipart: return "multipart closing boundary not found";
        }
        return "unknown error";
    }

    [[nodiscard]] node_view root() const noexcept {
        return nodes_.empty() ? node_view{} : node_view(this, 0);
    }

    [[nodiscard]] node_view node_at(std::size_t index) const noexcept {
        return index < nodes_.size()
                   ? node_view(this, static_cast<std::uint32_t>(index))
                   : node_view{};
    }

    // Flat pre-order traversal across all nodes without recursion.
    template <std::invocable<node_view> Fn>
    void for_each(Fn&& fn) const {
        for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(nodes_.size()); ++i) {
            fn(node_view(this, i));
        }
    }

    // Convenience forwarders to root().
    [[nodiscard]] std::span<const header_field> headers() const noexcept { return root().headers(); }
    [[nodiscard]] std::optional<std::string_view> header(std::string_view name) const noexcept { return root().header(name); }
    [[nodiscard]] std::string_view header_or(std::string_view name, std::string_view fallback = {}) const noexcept { return root().header_or(name, fallback); }
    [[nodiscard]] bool has_header(std::string_view name) const noexcept { return root().has_header(name); }
    [[nodiscard]] header_match_range headers_of(std::string_view name) const noexcept { return root().headers_of(name); }
    [[nodiscard]] std::string_view body() const noexcept { return root().body(); }
    [[nodiscard]] std::string_view content_type() const noexcept { return root().content_type(); }
    [[nodiscard]] bool is_multipart() const noexcept { return root().is_multipart(); }
    [[nodiscard]] child_range children() const noexcept { return root().children(); }
};

inline mimenodes::child_range mimenodes::node_view::children() const noexcept {
    if (!valid()) {
        return {};
    }
    const auto& d = data();
    return child_range(owner_, d.first_child, d.child_count);
}

} // namespace cppwheels
