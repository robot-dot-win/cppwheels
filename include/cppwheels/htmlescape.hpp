//  HTML escaping tools.
//
//  Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#pragma once

#include <variant>
#include <ostream>
#include "strext.hpp"

namespace cppwheels {

//========================================================================
// Important security notes:
// 1. htmljsesc() is only valid inside string literals. Do not use it to
//    escape the full content of a <script> tag or JavaScript code
//    structure. For <script> tag content, use htmlesc() and replace "</"
//    with "<\/".
// 2. CSS escaping cannot defend against every injection. If an attacker can
//    control the full CSS property name or selector, the escaped value is
//    ineffective. This function is only valid inside property values (e.g.
//    color: {{user_input}}).
// 3. Never use one escaping function across multiple contexts. Nested
//    scenarios (such as JavaScript inside an HTML attribute) require
//    inside-out escaping: first htmljsesc(), then htmlattesc().
//========================================================================

//------------------------------------------------------------------------
// Smart return type for HTML escaping: selects zero-copy (view) or
// owned storage (string) depending on whether escaping was needed.
//
class HtmlEscapedStr {
private:
    std::variant<std::string_view, std::string> data_;

public:
    explicit HtmlEscapedStr(std::string_view sv) : data_(sv) {}
    explicit HtmlEscapedStr(std::string&& s) : data_(std::move(s)) {}

    // Only lvalues (with persistent storage) may convert to std::string_view.
    operator std::string_view() const & noexcept {
        if (const auto* sv = std::get_if<std::string_view>(&data_)) return *sv;
        if (const auto* s = std::get_if<std::string>(&data_)) return *s;
        return {};
    }

    // Reject rvalue (temporary) conversions, blocking use-after-free at
    // compile time.
    operator std::string_view() const && = delete;

    [[nodiscard]] std::string to_string() const {
        return std::string(static_cast<std::string_view>(*this));
    }

    // Dedicated overload for output streams to avoid extra implicit conversions.
    friend std::ostream& operator<<(std::ostream& os, const HtmlEscapedStr& str) {
        if (const auto* sv = std::get_if<std::string_view>(&str.data_)) {
            os << *sv;
        } else if (const auto* s = std::get_if<std::string>(&str.data_)) {
            os << *s;
        }
        return os;
    }
};

//------------------------------------------------------------------------
// High-performance HTML escaping.
//
// Usage 1: direct output (implicit operator std::string_view conversion)
//        std::cout << htmlesc(textsv);
// Usage 2: force an std::string
//        std::string final_str = htmlesc(textsv).to_string();
//
inline HtmlEscapedStr htmlesc(std::string_view src,
                              std::string_view special_chars = "&<>\"'")
{
    if (src.empty()) return HtmlEscapedStr(src);

    // Phase 1: fast scan. If no special character is found, return the
    // original view with zero allocation and zero copy.
    const std::size_t first_pos = src.find_first_of(special_chars);
    if (first_pos == std::string_view::npos) return HtmlEscapedStr(src);

    // Phase 2: escaping is unavoidable; switch to owned storage.
    std::string result;
    // Heuristic reserve: assume only a few characters need escaping.
    result.reserve(src.size() + (src.size() / 8));

    // Append the first run of safe characters.
    result.append(src.data(), first_pos);

    std::size_t pos = first_pos;
    while (pos < src.size()) {
        const char c = src[pos];
        switch (c) {
        case '&':  result += "&amp;";  break;
        case '<':  result += "&lt;";   break;
        case '>':  result += "&gt;";   break;
        case '"':  result += "&quot;"; break;
        case '\'': result += "&#39;";  break;
        default:
            result += "&#x";
            detail::fmt_char(result, detail::hex_width::two, c);
            result += ';';
        }

        ++pos;

        // Locate the next run of safe text.
        const std::size_t next_pos = src.find_first_of(special_chars, pos);
        if (next_pos == std::string_view::npos) {
            result.append(src.data() + pos, src.size() - pos);
            break;
        }
        result.append(src.data() + pos, next_pos - pos);
        pos = next_pos;
    }

    return HtmlEscapedStr(std::move(result));
}

// ================================================================
// Attribute-context escaping (HTML attribute context).
// Use: <div title="..."> <a href="..."> <input value="...">
// Must encode: & " ' < > ` (the backtick can act as an attribute
// delimiter in some older browsers).
// Always wrap attribute values in double quotes.
// ================================================================
inline HtmlEscapedStr htmlattesc(std::string_view src)
{
    constexpr std::string_view special = "&\"'<>`";
    if (src.find_first_of(special) == std::string_view::npos)
        return HtmlEscapedStr{src};

    std::string result;
    result.reserve(src.size() + src.size() / 4);
    for (char c : src) {
        switch (c) {
        case '&':  result += "&amp;";  break;
        case '"':  result += "&quot;"; break;
        case '\'': result += "&#x27;"; break;  // &apos; is absent from HTML 4
        case '<':  result += "&lt;";   break;
        case '>':  result += "&gt;";   break;
        case '`':  result += "&#x60;"; break;
        default:
            if (static_cast<unsigned char>(c) < 0x20 &&
                c != '\t' && c != '\n' && c != '\r') {
                result += "&#x";
                detail::fmt_char(result, detail::hex_width::two, c);
                result += ';';
            } else
                result.push_back(c);
        }
    }
    return HtmlEscapedStr{std::move(result)};
}

// ================================================================
// JavaScript-context escaping (inline script / event handler).
// Use: <script>var x = "...";</script>  onclick="..."
// Strategy: convert every non-ASCII-alphanumeric character to
// \uXXXX / \xXX, blocking HTML parser injection such as </script>,
// <!-- and -->.
// Note: only valid inside string literals, not JavaScript code
// structure.
// ================================================================
inline HtmlEscapedStr htmljsesc(std::string_view src)
{
    // Fast path: no escaping needed when only safe characters are present.
    auto is_js_safe = [](unsigned char c) noexcept {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
               (c >= '0' && c <= '9') || c == '_' || c == '.' || c == ',';
    };

    bool needs_escape = false;
    for (unsigned char c : src)
        if (!is_js_safe(c)) { needs_escape = true; break; }

    if (!needs_escape) return HtmlEscapedStr{src};

    std::string result;
    result.reserve(src.size() * 6); // worst case: six bytes per character (\uXXXX)
    for (unsigned char c : src)
        if (is_js_safe(c))
            result.push_back(static_cast<char>(c));
        else if (c < 0x80) {  // ASCII control characters and symbols -> \xHH
            result += "\\x";
            detail::fmt_char(result, detail::hex_width::two, static_cast<char>(c));
        } else {  // Non-ASCII bytes -> \u00HH (byte-wise, so UTF-8 is not misparsed);
                  // decode to code points first if Unicode semantics are required.
            result += "\\u";
            detail::fmt_char(result, detail::hex_width::four, static_cast<char>(c));
        }

    return HtmlEscapedStr{std::move(result)};
}

// ================================================================
// CSS-context escaping (inline style / style attribute).
// Use: <div style="color: ..."> <style>body { content: "..." }</style>
// Strategy: CSS escape syntax is \HHHHHH (1-6 hex digits plus an
// optional space); every non-safe character is escaped to prevent
// expression()/url()/behavior() injection.
// Reference: CSS Syntax Module Level 3, section 4.3.
// ================================================================
inline HtmlEscapedStr htmlcssesc(std::string_view src)
{
    auto is_css_safe = [](unsigned char c) noexcept {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
               (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
    };

    bool needs_escape = false;
    for (unsigned char c : src) {
        if (!is_css_safe(c)) { needs_escape = true; break; }
    }
    if (!needs_escape) return HtmlEscapedStr{src};

    std::string result;
    result.reserve(src.size() * 7); // worst case: seven bytes (\HHHHHH + space)
    for (unsigned char c : src)
        if (is_css_safe(c))
            result.push_back(static_cast<char>(c));
        else {  // CSS escape: \XX plus a space (the space terminates the escape).
            result += '\\';
            detail::fmt_char(result, detail::hex_width::two, static_cast<char>(c));
            result += ' ';
        }

    // Drop the trailing space when the last character is safe and needs no
    // terminator.
    if (!result.empty() && result.back() == ' ')
        result.pop_back();

    return HtmlEscapedStr{std::move(result)};
}
//------------------------------------------------------------------------

} // namespace cppwheels
