//  Manipulate UTF-8 Unicode strings.
//
//  Header-only file.
//
//  Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#pragma once

#include <concepts>
#include <type_traits>
#include <string>
#include <string_view>
#include <cstddef>
#include <cstdint>
#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <cassert>
    #include <climits>
    #include <cwchar>
    #include <windows.h>
#endif

namespace cppwheels {

inline std::u16string utf8_to_16(std::string_view u8_str);
inline std::u32string utf8_to_32(std::string_view u8_str);
inline std::string    utf16_to_8(std::u16string_view u16_str);
inline std::string    utf32_to_8(std::u32string_view u32_str);

#if defined(_WIN32)
//------------------------------------------------------------------------
// Safely convert a UTF-16 string to the LPCWSTR required by Win32 APIs;
// zero-copy, zero-overhead.
inline LPCWSTR as_lpcwstr(const std::u16string& str) noexcept
{
    return reinterpret_cast<LPCWSTR>(str.c_str());  // guaranteed to be null-terminated
}
//------------------------------------------------------------------------
// Convert a Win32 wide string to u16string_view, zero-copy, for later
// conversion to UTF-8.
inline std::u16string_view as_u16sv(const wchar_t* ptr, std::size_t len) noexcept
{
    return { reinterpret_cast<const char16_t*>(ptr), len };
}
inline std::u16string_view as_u16sv(LPCWSTR zstr) noexcept
{
    return { reinterpret_cast<const char16_t*>(zstr), std::wcslen(zstr) };
}
#endif

//------------------------------------------------------------------------
// Unicode character view over a UTF-8 string.
class utf8_sv {
private:
    std::string_view sv_;
    std::size_t length_;

    // Return the byte position of the next "character unit" starting at pos.
    // A valid UTF-8 sequence is treated as one unit; on invalid input the
    // current byte alone is treated as one unit.
    static constexpr std::size_t next_unit(std::string_view sv, std::size_t pos) noexcept
    {
        const std::size_t sz = sv.size();
        const std::size_t remaining = sz - pos;
        const unsigned char c0 = static_cast<unsigned char>(sv[pos]);

        // ASCII
        if (c0 <= 0x7F)  return pos + 1;

        // 2-byte
        if ((c0 & 0xE0) == 0xC0)
            return pos + ((remaining >= 2 && is_continuation(sv[pos + 1]) && c0 >= 0xC2)? 2 : 1);

        // 3-byte
        if ((c0 & 0xF0) == 0xE0) {
            if (remaining >= 3 && is_continuation(sv[pos + 1]) && is_continuation(sv[pos + 2])) {
                const unsigned char c1 = static_cast<unsigned char>(sv[pos + 1]);
                // overlong encoding or surrogate
                if (!(c0 == 0xE0 && c1 < 0xA0) && !(c0 == 0xED && c1 >= 0xA0)) return pos + 3;
            }
            return pos + 1;
        }

        // 4-byte
        if ((c0 & 0xF8) == 0xF0) {
            if (remaining >= 4 && is_continuation(sv[pos + 1]) && is_continuation(sv[pos + 2]) && is_continuation(sv[pos + 3])) {
                const unsigned char c1 = static_cast<unsigned char>(sv[pos + 1]);
                // overlong encoding or code point above U+10FFFF
                if (!(c0 == 0xF0 && c1 < 0x90) && !(c0 > 0xF4) && !(c0 == 0xF4 && c1 > 0x8F)) return pos + 4;
            }
            return pos + 1;
        }

        // Illegal leading byte, or isolated continuation byte.
        return pos + 1;
    }

    // Count the character units.
    static constexpr std::size_t count_units(std::string_view sv) noexcept
    {
        std::size_t count {};
        std::size_t pos {};
        const std::size_t sz {sv.size()};
        while (pos < sz) {
            pos = next_unit(sv, pos);
            ++count;
        }
        return count;
    }

    // Advance n character units from pos and return the byte position.
    // If fewer than n units remain, return sv_.size().
    constexpr std::size_t advance(std::size_t pos, std::size_t n) const noexcept
    {
        const std::size_t sz {sv_.size()};
        while (pos < sz && n != 0) {
            pos = next_unit(sv_, pos);
            --n;
        }
        return pos;
    }

public:
    static constexpr std::size_t npos = std::string_view::npos;
    static constexpr bool is_continuation(char c) noexcept {
        return (static_cast<unsigned char>(c) & 0xC0) == 0x80;
    }

    constexpr utf8_sv() noexcept : sv_(), length_(0) {}

    // Prevent dangling references from temporary std::strings.
    utf8_sv(std::string&&) = delete;

    template <typename T>
    requires std::convertible_to<T, std::string_view>
    constexpr utf8_sv(const T& str) noexcept(std::is_nothrow_constructible_v<std::string_view, const T&>)
        : sv_(str), length_(count_units(sv_)) {}

    constexpr operator std::string_view() const noexcept { return sv_; }
    constexpr std::string_view base() const noexcept { return sv_; }

    [[nodiscard]] constexpr bool empty() const noexcept { return sv_.empty(); }
    [[nodiscard]] constexpr std::size_t length() const noexcept { return length_; }

    [[nodiscard]] constexpr std::string_view left(std::size_t n = npos) const noexcept
    {
        if (n == 0) return {};
        if (n == npos || n >= length_) return sv_;
        return sv_.substr(0, advance(0, n));
    }

    [[nodiscard]] constexpr std::string_view right(std::size_t n = npos) const noexcept
    {
        if (n == 0) return {};
        if (n == npos || n >= length_) return sv_;
        return sv_.substr(advance(0, length_ - n));
    }

    // pos/count are in character units; an out-of-range pos returns empty,
    // and an excessive count is clipped to the end.
    [[nodiscard]] constexpr std::string_view substr(std::size_t pos = 0, std::size_t count = npos) const noexcept
    {
        if (pos == 0 && count == npos) return sv_;
        if (count == 0 || pos >= length_) return {};

        const std::size_t start = advance(0, pos);
        if (start == sv_.size()) return {};

        if (count == npos || count >= length_ - pos)
            return sv_.substr(start);

        const std::size_t end = advance(start, count);
        return sv_.substr(start, end - start);
    }
};

//------------------------------------------------------------------------
// UTF-8 to UTF-32.
// Error policy: every invalid byte emits one U+FFFD and advances one byte;
// the recovery granularity is a single byte, so multiple U+FFFD may result.
// A leading BOM is not stripped; U+FEFF is kept as an ordinary code point.
// Performance note: for hot paths a lookup table or SIMD can speed up the
// continuation-byte checks; the current implementation suffices for
// ordinary business code.
std::u32string utf8_to_32(std::string_view u8)
{
    constexpr char32_t REPLACEMENT = U'\uFFFD';

    std::u32string result;
    result.reserve(u8.size());

    // The data() of an empty string_view may be nullptr; when u8.empty() and
    // data()==nullptr, nullptr + 0 is well-defined. Per [expr.add]/4:
    // "If P evaluates to a null pointer value and J evaluates to 0, the
    // result is a null pointer value." Hence no explicit empty check is needed.
    const unsigned char* p   = reinterpret_cast<const unsigned char*>(u8.data());
    const unsigned char* end = p + u8.size();

    while (p < end) {
        const unsigned char c0 = *p;
        const std::size_t remaining = static_cast<std::size_t>(end - p);

        // 1-byte (ASCII)
        if (c0 <= 0x7F) {
            result.push_back(static_cast<char32_t>(c0));
            ++p;
            continue;
        }

        // 2-byte
        if ((c0 & 0xE0) == 0xC0) {
            if (remaining < 2 || !utf8_sv::is_continuation(p[1]) || c0 < 0xC2) {
                result.push_back(REPLACEMENT);
                ++p;
                continue;
            }
            const char32_t cp = (static_cast<char32_t>(c0 & 0x1F) << 6) |  static_cast<char32_t>(p[1] & 0x3F);
            result.push_back(cp);
            p += 2;
            continue;
        }

        // 3-byte
        if ((c0 & 0xF0) == 0xE0) {
            if (remaining < 3 || !utf8_sv::is_continuation(p[1]) || !utf8_sv::is_continuation(p[2])) {
                result.push_back(REPLACEMENT);
                ++p;
                continue;
            }
            // Reject overlong encodings and the surrogate range.
            if ((c0 == 0xE0 && p[1] < 0xA0) || (c0 == 0xED && p[1] >= 0xA0)) {
                result.push_back(REPLACEMENT);
                ++p;
                continue;
            }
            const char32_t cp = (static_cast<char32_t>(c0 & 0x0F) << 12)
                              | (static_cast<char32_t>(p[1] & 0x3F) <<  6)
                              |  static_cast<char32_t>(p[2] & 0x3F);
            result.push_back(cp);
            p += 3;
            continue;
        }

        // 4-byte
        if ((c0 & 0xF8) == 0xF0) {
            if (remaining < 4
                || !utf8_sv::is_continuation(p[1])
                || !utf8_sv::is_continuation(p[2])
                || !utf8_sv::is_continuation(p[3]))
            {
                result.push_back(REPLACEMENT);
                ++p;
                continue;
            }
            // Reject overlong encodings and code points above the Unicode range.
            if ((c0 == 0xF0 && p[1] < 0x90)
                || c0 > 0xF4
                || (c0 == 0xF4 && p[1] > 0x8F))
            {
                result.push_back(REPLACEMENT);
                ++p;
                continue;
            }
            const char32_t cp = (static_cast<char32_t>(c0 & 0x07) << 18)
                              | (static_cast<char32_t>(p[1] & 0x3F) << 12)
                              | (static_cast<char32_t>(p[2] & 0x3F) <<  6)
                              |  static_cast<char32_t>(p[3] & 0x3F);
            result.push_back(cp);
            p += 4;
            continue;
        }

        // Illegal leading byte (0x80-0xBF, 0xF8-0xFF).
        result.push_back(REPLACEMENT);
        ++p;
    }

    return result;
}
//------------------------------------------------------------------------
// UTF-32 to UTF-8.
// Error policy: illegal code points (surrogates, out of range) are replaced
// with U+FFFD.
std::string utf32_to_8(std::u32string_view u32)
{
    constexpr char32_t MAX_CODEPOINT = 0x10FFFF;

    std::string result;
    result.reserve(u32.size() * 3);

    for (char32_t cp : u32) {
        if (cp <= 0x7F) {
            result.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            result.push_back(static_cast<char>(0xC0 |  (cp >> 6)));
            result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            if (cp >= 0xD800 && cp <= 0xDFFF)   // surrogate, not a valid Unicode scalar value
                result.append("\xEF\xBF\xBD", 3);
            else {
                result.push_back(static_cast<char>(0xE0 |  (cp >> 12)));
                result.push_back(static_cast<char>(0x80 | ((cp >>  6) & 0x3F)));
                result.push_back(static_cast<char>(0x80 |  (cp        & 0x3F)));
            }
        } else if (cp <= MAX_CODEPOINT) {
            result.push_back(static_cast<char>(0xF0 |  (cp >> 18)));
            result.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | ((cp >>  6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 |  (cp        & 0x3F)));
        } else  // code point outside the Unicode range
            result.append("\xEF\xBF\xBD", 3);
    }

    return result;
}

//------------------------------------------------------------------------
// UTF-8 to UTF-16.
// Error policy: invalid bytes are replaced with U+FFFD.
// The Windows version relies on system APIs, with one U+FFFD per invalid
// sequence; the non-Windows version is a self-contained implementation,
// with one U+FFFD per invalid byte. Both produce valid UTF-16; the number
// of replacement characters may differ only on extreme malformed input.
//------------------------------------------------------------------------

#if defined(_WIN32)    // Windows native implementation

std::u16string utf8_to_16(std::string_view u8)
{
    if (u8.empty()) return {};

    assert(u8.size() <= static_cast<std::size_t>(INT_MAX) && "Input too large for Win32 API");

    // First pass: compute the required buffer length.
    int len = ::MultiByteToWideChar(
        CP_UTF8,
        0,                              // invalid characters are replaced with U+FFFD
        u8.data(),
        static_cast<int>(u8.size()),
        nullptr,
        0);

    // Guard against extreme parameter errors; unreachable for normal input.
    if (len <= 0) return {u'\uFFFD'};

    std::u16string result(static_cast<std::size_t>(len), u'\0');
    ::MultiByteToWideChar(
        CP_UTF8,
        0,
        u8.data(),
        static_cast<int>(u8.size()),
        reinterpret_cast<LPWSTR>(result.data()),
        len);
    return result;
}

//------------------------------------------------------------------------
#else  // Non-Windows self-contained implementation

std::u16string utf8_to_16(std::string_view u8)
{
    constexpr char16_t REPLACEMENT = u'\uFFFD';
    std::u16string result;
    result.reserve(u8.size());

    const auto* p   = reinterpret_cast<const unsigned char*>(u8.data());
    const auto* end = p + u8.size();

    while (p < end) {
        const unsigned char c0 = *p;
        const std::size_t remaining = static_cast<std::size_t>(end - p);

        // 1-byte ASCII
        if (c0 <= 0x7F) {
            result.push_back(static_cast<char16_t>(c0));
            ++p;
            continue;
        }

        // 2-byte sequence
        if ((c0 & 0xE0) == 0xC0) {
            if (remaining < 2 || !utf8_sv::is_continuation(static_cast<char>(p[1])) || c0 < 0xC2) {
                result.push_back(REPLACEMENT);
                ++p;
                continue;
            }
            const char32_t cp = (static_cast<char32_t>(c0 & 0x1F) << 6) |  static_cast<char32_t>(p[1] & 0x3F);
            result.push_back(static_cast<char16_t>(cp));
            p += 2;
            continue;
        }

        // 3-byte sequence
        if ((c0 & 0xF0) == 0xE0) {
            if (remaining < 3
                || !utf8_sv::is_continuation(static_cast<char>(p[1]))
                || !utf8_sv::is_continuation(static_cast<char>(p[2])))
            {
                result.push_back(REPLACEMENT);
                ++p;
                continue;
            }
            // Reject overlong encodings and the surrogate range.
            if ((c0 == 0xE0 && p[1] < 0xA0) || (c0 == 0xED && p[1] >= 0xA0)) {
                result.push_back(REPLACEMENT);
                ++p;
                continue;
            }
            const char32_t cp = (static_cast<char32_t>(c0 & 0x0F) << 12)
                              | (static_cast<char32_t>(p[1] & 0x3F) <<  6)
                              |  static_cast<char32_t>(p[2] & 0x3F);
            result.push_back(static_cast<char16_t>(cp));
            p += 3;
            continue;
        }

        // 4-byte sequence (converted to a UTF-16 surrogate pair).
        if ((c0 & 0xF8) == 0xF0) {
            if (remaining < 4
                || !utf8_sv::is_continuation(static_cast<char>(p[1]))
                || !utf8_sv::is_continuation(static_cast<char>(p[2]))
                || !utf8_sv::is_continuation(static_cast<char>(p[3])))
            {
                result.push_back(REPLACEMENT);
                ++p;
                continue;
            }
            // Reject overlong encodings and code points above the Unicode range.
            if ((c0 == 0xF0 && p[1] < 0x90) || c0 > 0xF4 || (c0 == 0xF4 && p[1] > 0x8F)) {
                result.push_back(REPLACEMENT);
                ++p;
                continue;
            }
            char32_t cp = (static_cast<char32_t>(c0 & 0x07) << 18)
                        | (static_cast<char32_t>(p[1] & 0x3F) << 12)
                        | (static_cast<char32_t>(p[2] & 0x3F) <<  6)
                        |  static_cast<char32_t>(p[3] & 0x3F);

            // Convert into a UTF-16 surrogate pair.
            cp -= 0x10000;
            result.push_back(static_cast<char16_t>(0xD800 | (cp >> 10)));
            result.push_back(static_cast<char16_t>(0xDC00 | (cp & 0x3FF)));
            p += 4;
            continue;
        }

        // Illegal leading byte (isolated continuation, 0xF8-0xFF).
        result.push_back(REPLACEMENT);
        ++p;
    }
    return result;
}
#endif // defined(_WIN32)

//------------------------------------------------------------------------
// UTF-16 to UTF-8.
// Error policy: invalid surrogate pairs are replaced with U+FFFD.
// The Windows version relies on system APIs; the non-Windows version is a
// self-contained implementation with essentially equivalent behavior.
//------------------------------------------------------------------------

#if defined(_WIN32)

std::string utf16_to_8(std::u16string_view u16)
{
    if (u16.empty()) return {};

    assert(u16.size() <= static_cast<std::size_t>(INT_MAX) && "Input too large for Win32 API");

    // First pass: compute the required buffer length.
    int len = ::WideCharToMultiByte(
        CP_UTF8,
        0,                              // invalid surrogates are replaced with U+FFFD
        reinterpret_cast<LPCWCH>(u16.data()),
        static_cast<int>(u16.size()),
        nullptr,
        0,
        nullptr,
        nullptr);

    // Guard against extreme parameter errors.
    if (len <= 0) return {"\xEF\xBF\xBD", 3};

    std::string result(static_cast<std::size_t>(len), '\0');
    ::WideCharToMultiByte(
        CP_UTF8,
        0,
        reinterpret_cast<LPCWCH>(u16.data()),
        static_cast<int>(u16.size()),
        result.data(),
        len,
        nullptr,
        nullptr);
    return result;
}

//------------------------------------------------------------------------
#else  // Non-Windows self-contained implementation

std::string utf16_to_8(std::u16string_view u16)
{
    constexpr const char* REPLACEMENT = "\xEF\xBF\xBD";
    constexpr std::size_t REPLACEMENT_LEN = 3;

    std::string result;
    result.reserve(u16.size() * 3);

    const char16_t* p   = u16.data();
    const char16_t* end = p + u16.size();

    while (p < end) {
        const char16_t c1 = *p;

        // High surrogate.
        if (c1 >= 0xD800 && c1 <= 0xDBFF) {
            if (p + 1 < end) {
                const char16_t c2 = *(p + 1);
                if (c2 >= 0xDC00 && c2 <= 0xDFFF) {
                    // Valid surrogate pair: compute the code point and convert to 4 UTF-8 bytes.
                    const char32_t cp = 0x10000u + (((static_cast<char32_t>(c1) & 0x3FFu) << 10) | (static_cast<char32_t>(c2) & 0x3FFu));
                    result.push_back(static_cast<char>(0xF0 |  (cp >> 18)));
                    result.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
                    result.push_back(static_cast<char>(0x80 | ((cp >>  6) & 0x3F)));
                    result.push_back(static_cast<char>(0x80 |  (cp        & 0x3F)));
                    p += 2;
                    continue;
                }
            }
            // Isolated high surrogate or truncated input.
            result.append(REPLACEMENT, REPLACEMENT_LEN);
            ++p;
            continue;
        }

        // Isolated low surrogate.
        if (c1 >= 0xDC00 && c1 <= 0xDFFF) {
            result.append(REPLACEMENT, REPLACEMENT_LEN);
            ++p;
            continue;
        }

        // Ordinary BMP code point.
        const char32_t cp = c1;
        if (cp <= 0x7F) {
            result.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            result.push_back(static_cast<char>(0xC0 |  (cp >> 6)));
            result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            result.push_back(static_cast<char>(0xE0 |  (cp >> 12)));
            result.push_back(static_cast<char>(0x80 | ((cp >>  6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 |  (cp        & 0x3F)));
        }
        ++p;
    }
    return result;
}
#endif // defined(_WIN32)

//------------------------------------------------------------------------
// Strip leading UTF-8 BOM (EF BB BF) if present; zero-copy, portable.
//------------------------------------------------------------------------
[[nodiscard]] inline constexpr std::string_view strip_utf8_bom(std::string_view sv) noexcept
{
    if (sv.size() >= 3 &&
        static_cast<unsigned char>(sv[0]) == 0xEF &&
        static_cast<unsigned char>(sv[1]) == 0xBB &&
        static_cast<unsigned char>(sv[2]) == 0xBF)
    {
        return sv.substr(3);
    }
    return sv;
}

//------------------------------------------------------------------------
// Strict RFC 3629 UTF-8 validation (rejects overlong encodings, UTF-16
// surrogates, code points above U+10FFFF, and truncated/lone continuation
// bytes). Portable.
//------------------------------------------------------------------------
[[nodiscard]] inline constexpr bool is_valid_utf8(std::string_view sv) noexcept
{
    const std::size_t n = sv.size();
    std::size_t i = 0;
    while (i < n) {
        const auto c0 = static_cast<unsigned char>(sv[i]);
        if (c0 <= 0x7F) {
            ++i;
            continue;
        }
        if (c0 >= 0xC2 && c0 <= 0xDF) {
            if (i + 1 >= n || !utf8_sv::is_continuation(sv[i + 1])) return false;
            i += 2;
            continue;
        }
        if (c0 >= 0xE0 && c0 <= 0xEF) {
            if (i + 2 >= n || !utf8_sv::is_continuation(sv[i + 1]) || !utf8_sv::is_continuation(sv[i + 2]))
                return false;
            const auto c1 = static_cast<unsigned char>(sv[i + 1]);
            if ((c0 == 0xE0 && c1 < 0xA0) || (c0 == 0xED && c1 >= 0xA0)) return false;
            i += 3;
            continue;
        }
        if (c0 >= 0xF0 && c0 <= 0xF4) {
            if (i + 3 >= n ||
                !utf8_sv::is_continuation(sv[i + 1]) ||
                !utf8_sv::is_continuation(sv[i + 2]) ||
                !utf8_sv::is_continuation(sv[i + 3]))
                return false;
            const auto c1 = static_cast<unsigned char>(sv[i + 1]);
            if ((c0 == 0xF0 && c1 < 0x90) || (c0 == 0xF4 && c1 > 0x8F)) return false;
            i += 4;
            continue;
        }
        return false;
    }
    return true;
}

#if defined(_WIN32)
//------------------------------------------------------------------------
// Windows-only UTF-8 / UTF-16 (std::wstring) / ANSI (CP_ACP) helpers.
// Guarded by _WIN32 so non-Windows builds remain unaffected.
//------------------------------------------------------------------------
namespace detail {

[[nodiscard]] inline std::wstring mb_to_wide(unsigned int codepage, std::string_view src)
{
    if (src.empty()) return {};
    assert(src.size() <= static_cast<std::size_t>(INT_MAX));
    const int len = ::MultiByteToWideChar(
        codepage, 0, src.data(), static_cast<int>(src.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<std::size_t>(len), L'\0');
    ::MultiByteToWideChar(
        codepage, 0, src.data(), static_cast<int>(src.size()), out.data(), len);
    return out;
}

[[nodiscard]] inline std::string wide_to_mb(unsigned int codepage, std::wstring_view src)
{
    if (src.empty()) return {};
    assert(src.size() <= static_cast<std::size_t>(INT_MAX));
    const int len = ::WideCharToMultiByte(
        codepage, 0, src.data(), static_cast<int>(src.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<std::size_t>(len), '\0');
    ::WideCharToMultiByte(
        codepage, 0, src.data(), static_cast<int>(src.size()), out.data(), len, nullptr, nullptr);
    return out;
}

} // namespace detail

[[nodiscard]] inline std::wstring utf8_to_wide(std::string_view u8) { return detail::mb_to_wide(CP_UTF8, u8); }
[[nodiscard]] inline std::string  wide_to_utf8(std::wstring_view ws) { return detail::wide_to_mb(CP_UTF8, ws); }
[[nodiscard]] inline std::wstring acp_to_wide (std::string_view acp) { return detail::mb_to_wide(CP_ACP, acp); }
[[nodiscard]] inline std::string  wide_to_acp (std::wstring_view ws) { return detail::wide_to_mb(CP_ACP, ws); }
[[nodiscard]] inline std::string  acp_to_utf8 (std::string_view acp) { return wide_to_utf8(acp_to_wide(acp)); }
[[nodiscard]] inline std::string  utf8_to_acp (std::string_view u8)  { return wide_to_acp(utf8_to_wide(u8)); }

#endif // defined(_WIN32)

} // namespace cppwheels
