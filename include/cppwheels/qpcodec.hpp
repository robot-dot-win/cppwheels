//  Stateless, locale-independent Quoted-Printable codec (RFC 2045 Section 6.7)
//  and MIME header Q-encoding payload codec (RFC 2047 Section 4.2).
//  Operates strictly on raw bytes; performs no character set conversion.
//
//  Header-only, platform-independent.
//
//  Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace cppwheels {

struct qp_encode_options {
    // Maximum characters per encoded line excluding EOL (RFC 2045 limit is 76).
    // Set to 0 to disable soft line wrapping. Values in [1, 3] are clamped to 4.
    std::size_t max_line_len = 76;

    // Line ending emitted for hard and soft line breaks (RFC 2045 uses CRLF).
    std::string_view eol = "\r\n";

    // If true, CR (0x0D) and LF (0x0A) are encoded as =0D and =0A instead of
    // being emitted as literal hard line breaks (preserves exact binary bytes).
    bool binary = false;
};

struct qp_decode_options {
    // If true (RFC 2045 Section 6.7 Rule 3), strips trailing SP and HTAB at the
    // end of each encoded line before decoding. This also permits transport-
    // padding whitespace between '=' and EOL in soft line breaks.
    bool strip_trailing_ws = true;
};

namespace detail {

// Note: functions returning std::string use `inline` (not `constexpr`) for
// GCC 11 / libstdc++ compatibility under C++20.

inline constexpr char kHexDigits[] = "0123456789ABCDEF";

inline constexpr std::array<std::int8_t, 256> make_hex_table() noexcept {
    std::array<std::int8_t, 256> tbl{};
    for (auto& v : tbl) {
        v = -1;
    }
    for (unsigned c = '0'; c <= '9'; ++c) {
        tbl[c] = static_cast<std::int8_t>(c - '0');
    }
    for (unsigned c = 'A'; c <= 'F'; ++c) {
        tbl[c] = static_cast<std::int8_t>(c - 'A' + 10);
    }
    for (unsigned c = 'a'; c <= 'f'; ++c) {
        tbl[c] = static_cast<std::int8_t>(c - 'a' + 10);
    }
    return tbl;
}

inline constexpr auto kHexTable = make_hex_table();

inline constexpr int hex_value(char c) noexcept {
    return static_cast<int>(kHexTable[static_cast<unsigned char>(c)]);
}

inline constexpr bool is_body_literal(unsigned char c) noexcept {
    // Printable US-ASCII 33..60 ('!'..'<') and 62..126 ('>'..'~'); '=' (61) excluded.
    return (c >= 33 && c <= 60) || (c >= 62 && c <= 126);
}

inline constexpr bool is_q_literal(unsigned char c) noexcept {
    // Conservative RFC 2047 Section 4.2 / 5(3) safe set valid in phrase,
    // comment, and unstructured header contexts (excludes '=', '?', '_', SP).
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') ||
           c == '!' || c == '*' || c == '+' || c == '-' || c == '/';
}

inline void append_hex(std::string& out, unsigned char c) {
    const char buf[3] = {
        '=',
        kHexDigits[(c >> 4) & 0x0Fu],
        kHexDigits[c & 0x0Fu]
    };
    out.append(buf, 3);
}

inline bool decode_body_impl(std::string_view src, bool strict,
                             bool strip_trailing_ws, std::string& out) {
    out.clear();
    if (src.empty()) {
        return true;
    }
    // Decoded output is never longer than encoded input.
    out.reserve(src.size());

    const std::size_t n = src.size();
    std::size_t pos = 0;

    while (pos < n) {
        const std::size_t line_start = pos;
        const std::size_t nl = src.find('\n', pos);
        std::size_t line_end = 0;
        std::string_view eol;

        if (nl == std::string_view::npos) {
            line_end = n;
            pos = n;
        } else if (nl > line_start && src[nl - 1] == '\r') {
            line_end = nl - 1;
            eol = "\r\n";
            pos = nl + 1;
        } else {
            line_end = nl;
            eol = "\n";
            pos = nl + 1;
        }

        if (strip_trailing_ws) {
            while (line_end > line_start &&
                   (src[line_end - 1] == ' ' || src[line_end - 1] == '\t')) {
                --line_end;
            }
        }

        bool soft_break = false;
        std::size_t i = line_start;
        while (i < line_end) {
            const char ch = src[i];
            if (ch != '=') {
                out.push_back(ch);
                ++i;
                continue;
            }

            if (i + 1 == line_end && !eol.empty()) {
                // Soft line break: '=' at end of line followed by EOL.
                soft_break = true;
                break;
            }

            if (i + 2 < line_end) {
                const int hi = hex_value(src[i + 1]);
                const int lo = hex_value(src[i + 2]);
                if (hi >= 0 && lo >= 0) {
                    out.push_back(static_cast<char>((hi << 4) | lo));
                    i += 3;
                    continue;
                }
            }

            // Malformed or truncated '=' sequence (e.g. "=ZZ", "=A", or dangling '=' at EOF).
            if (strict) {
                return false;
            }
            out.push_back('=');
            ++i;
        }

        if (!soft_break && !eol.empty()) {
            out.append(eol);
        }
    }

    return true;
}

inline bool decode_q_impl(std::string_view src, bool strict, std::string& out) {
    out.clear();
    if (src.empty()) {
        return true;
    }
    out.reserve(src.size());

    const std::size_t n = src.size();
    std::size_t i = 0;

    while (i < n) {
        const char ch = src[i];
        if (ch == '_') {
            // RFC 2047 Section 4.2(2): '_' always decodes to ASCII space (0x20).
            out.push_back(' ');
            ++i;
        } else if (ch == '=') {
            if (i + 2 < n) {
                const int hi = hex_value(src[i + 1]);
                const int lo = hex_value(src[i + 2]);
                if (hi >= 0 && lo >= 0) {
                    out.push_back(static_cast<char>((hi << 4) | lo));
                    i += 3;
                    continue;
                }
            }
            if (strict) {
                return false;
            }
            out.push_back('=');
            ++i;
        } else {
            out.push_back(ch);
            ++i;
        }
    }

    return true;
}

} // namespace detail

//------------------------------------------------------------------------
// Encodes raw bytes using RFC 2045 Section 6.7 Quoted-Printable (body
// encoding). Emits uppercase hex digits. In text mode (binary == false),
// CRLF and LF are emitted as opts.eol; bare CR (not followed by LF) is
// encoded as =0D. Trailing SP/HTAB before a hard line break or EOF are
// always encoded.
//------------------------------------------------------------------------
[[nodiscard]] inline std::string qp_encode(std::string_view src,
                                           const qp_encode_options& opts = {}) {
    std::string out;
    if (src.empty()) {
        return out;
    }

    const std::size_t max_len =
        (opts.max_line_len > 0 && opts.max_line_len < 4) ? 4 : opts.max_line_len;

    // Heuristic reservation minimizing reallocations for typical mostly-ASCII text.
    out.reserve(src.size() + src.size() / 4 + 16);

    const std::size_t n = src.size();
    std::size_t line_len = 0;
    std::size_t i = 0;

    while (i < n) {
        const unsigned char c = static_cast<unsigned char>(src[i]);

        // Handle hard line breaks in text mode.
        if (!opts.binary) {
            if (c == '\r' && i + 1 < n && src[i + 1] == '\n') {
                out.append(opts.eol);
                line_len = 0;
                i += 2;
                continue;
            }
            if (c == '\n') {
                out.append(opts.eol);
                line_len = 0;
                i += 1;
                continue;
            }
        }

        // Check whether this byte is the final token before EOF or a hard line break.
        const bool next_is_eof = (i + 1 == n);
        const bool next_is_hard_eol =
            !opts.binary && !next_is_eof &&
            (src[i + 1] == '\n' ||
             (src[i + 1] == '\r' && i + 2 < n && src[i + 2] == '\n'));
        const bool is_last_on_line = next_is_eof || next_is_hard_eol;

        bool encode = false;
        if (detail::is_body_literal(c)) {
            encode = false;
        } else if (c == ' ' || c == '\t') {
            encode = is_last_on_line;
        } else {
            encode = true;
        }

        const std::size_t token_len = encode ? 3 : 1;

        if (max_len > 0) {
            // Reserve 1 column for a trailing '=' if more content remains on this line.
            const std::size_t limit = is_last_on_line ? max_len : (max_len - 1);
            if (line_len + token_len > limit) {
                out.push_back('=');
                out.append(opts.eol);
                line_len = 0;
            }
        }

        if (encode) {
            detail::append_hex(out, c);
        } else {
            out.push_back(static_cast<char>(c));
        }

        line_len += token_len;
        ++i;
    }

    return out;
}

//------------------------------------------------------------------------
// Decodes RFC 2045 Section 6.7 Quoted-Printable data (body decoding).
// Lenient: accepts uppercase and lowercase hex; malformed '=' sequences are
// passed through literally. Preserves CRLF and LF hard line breaks verbatim.
//------------------------------------------------------------------------
[[nodiscard]] inline std::string qp_decode(std::string_view src,
                                           const qp_decode_options& opts = {}) {
    std::string out;
    (void)detail::decode_body_impl(src, false, opts.strip_trailing_ws, out);
    return out;
}

// Strict variant of qp_decode. Returns std::nullopt if any malformed/truncated
// '=' sequence or dangling '=' at EOF is encountered. Lowercase hex is accepted.
[[nodiscard]] inline std::optional<std::string>
qp_try_decode(std::string_view src, const qp_decode_options& opts = {}) {
    std::string out;
    if (!detail::decode_body_impl(src, true, opts.strip_trailing_ws, out)) {
        return std::nullopt;
    }
    return out;
}

//------------------------------------------------------------------------
// Encodes raw bytes as an RFC 2047 Section 4.2 Header Q-encoding payload.
// Maps SP (0x20) to '_'; emits uppercase hex for non-safe bytes.
// Does NOT add "=?charset?Q?...?=" framing or perform 75-char word splitting.
//------------------------------------------------------------------------
[[nodiscard]] inline std::string qp_encode_q(std::string_view src) {
    std::string out;
    if (src.empty()) {
        return out;
    }
    out.reserve(src.size() + src.size() / 2);

    for (char ch : src) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (c == ' ') {
            out.push_back('_');
        } else if (detail::is_q_literal(c)) {
            out.push_back(ch);
        } else {
            detail::append_hex(out, c);
        }
    }

    return out;
}

//------------------------------------------------------------------------
// Decodes an RFC 2047 Section 4.2 Header Q-encoding payload.
// Maps '_' to SP (0x20); does NOT strip soft line breaks or trailing whitespace.
// Lenient: malformed '=' sequences are passed through literally.
//------------------------------------------------------------------------
[[nodiscard]] inline std::string qp_decode_q(std::string_view src) {
    std::string out;
    (void)detail::decode_q_impl(src, false, out);
    return out;
}

// Strict variant of qp_decode_q. Returns std::nullopt on malformed/truncated '='.
[[nodiscard]] inline std::optional<std::string> qp_try_decode_q(std::string_view src) {
    std::string out;
    if (!detail::decode_q_impl(src, true, out)) {
        return std::nullopt;
    }
    return out;
}

} // namespace cppwheels
