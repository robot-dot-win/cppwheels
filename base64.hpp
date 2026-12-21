//  RFC 4648 Base64 encoding/decoding with optional RFC 5322 line folding.
//
//  Header-only, platform-independent (C++20).
//
//  Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
//  This program is free software: you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published by
//  the Free Software Foundation, either version 3 of the License, or
//  any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program. If not, see <https://www.gnu.org/licenses/>.
//------------------------------------------------------------------------

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace base64 {

namespace detail {

inline constexpr char kEncodeTable[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

inline constexpr std::array<std::int8_t, 256> make_decode_table() noexcept {
    std::array<std::int8_t, 256> tbl{};
    for (auto& v : tbl) v = -1;
    for (std::size_t i = 0; i < 64; ++i) {
        tbl[static_cast<unsigned char>(kEncodeTable[i])] = static_cast<std::int8_t>(i);
    }
    tbl[static_cast<unsigned char>('=')] = -2; // padding
    return tbl;
}

inline constexpr auto kDecodeTable = make_decode_table();

inline constexpr bool is_ascii_ws(unsigned char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

} // namespace detail

//------------------------------------------------------------------------
// Encode raw bytes to standard Base64 (RFC 4648, with '=' padding).
//
// If line_len > 0, inserts line_sep every line_len encoded characters
// (e.g. line_len = 76, line_sep = "\r\n" for MIME attachment bodies, or
// line_len = 76, line_sep = "\r\n " for RFC 5322 folded header fields).
//------------------------------------------------------------------------
[[nodiscard]] inline std::string encode(
    std::span<const std::uint8_t> data,
    std::size_t line_len = 0,
    std::string_view line_sep = "\r\n")
{
    if (data.empty()) return {};

    const std::size_t raw_out_len = ((data.size() + 2) / 3) * 4;
    std::size_t reserve_len = raw_out_len;
    if (line_len > 0 && raw_out_len > line_len) {
        reserve_len += ((raw_out_len - 1) / line_len) * line_sep.size();
    }

    std::string out;
    out.reserve(reserve_len);

    std::size_t col = 0;
    auto push_char = [&](char c) {
        if (line_len > 0 && col == line_len) {
            out.append(line_sep);
            col = 0;
        }
        out.push_back(c);
        ++col;
    };

    const std::size_t n = data.size();
    std::size_t i = 0;
    while (i + 3 <= n) {
        const std::uint32_t triple =
            (static_cast<std::uint32_t>(data[i]) << 16) |
            (static_cast<std::uint32_t>(data[i + 1]) << 8) |
            static_cast<std::uint32_t>(data[i + 2]);
        push_char(detail::kEncodeTable[(triple >> 18) & 0x3Fu]);
        push_char(detail::kEncodeTable[(triple >> 12) & 0x3Fu]);
        push_char(detail::kEncodeTable[(triple >> 6) & 0x3Fu]);
        push_char(detail::kEncodeTable[triple & 0x3Fu]);
        i += 3;
    }

    const std::size_t rem = n - i;
    if (rem == 1) {
        const std::uint32_t v = static_cast<std::uint32_t>(data[i]) << 16;
        push_char(detail::kEncodeTable[(v >> 18) & 0x3Fu]);
        push_char(detail::kEncodeTable[(v >> 12) & 0x3Fu]);
        push_char('=');
        push_char('=');
    } else if (rem == 2) {
        const std::uint32_t v =
            (static_cast<std::uint32_t>(data[i]) << 16) |
            (static_cast<std::uint32_t>(data[i + 1]) << 8);
        push_char(detail::kEncodeTable[(v >> 18) & 0x3Fu]);
        push_char(detail::kEncodeTable[(v >> 12) & 0x3Fu]);
        push_char(detail::kEncodeTable[(v >> 6) & 0x3Fu]);
        push_char('=');
    }

    return out;
}

[[nodiscard]] inline std::string encode(
    std::string_view text,
    std::size_t line_len = 0,
    std::string_view line_sep = "\r\n")
{
    return encode(
        std::span<const std::uint8_t>(
            reinterpret_cast<const std::uint8_t*>(text.data()), text.size()),
        line_len,
        line_sep);
}

//------------------------------------------------------------------------
// Decode standard Base64 (RFC 4648) into a std::string byte buffer.
//
// ignore_whitespace: when true, skips ASCII ' ', '\t', '\r', '\n' (suitable
//   for MIME bodies and folded RFC 5322 headers).
// Returns std::nullopt on invalid characters, misplaced padding, or invalid
// trailing length (mod 4 == 1).
//------------------------------------------------------------------------
[[nodiscard]] inline std::optional<std::string> decode(
    std::string_view encoded,
    bool ignore_whitespace = true)
{
    std::string out;
    out.reserve((encoded.size() / 4) * 3);

    std::uint8_t buf[4]{};
    int count = 0;
    int pad_count = 0;

    for (char ch : encoded) {
        const auto uc = static_cast<unsigned char>(ch);
        if (ignore_whitespace && detail::is_ascii_ws(uc)) {
            continue;
        }

        const std::int8_t val = detail::kDecodeTable[uc];
        if (val == -1) {
            return std::nullopt; // invalid character
        }

        if (val == -2) { // '='
            if (count < 2) return std::nullopt;
            ++pad_count;
            buf[count++] = 0;
            if (count == 4) {
                if (pad_count == 1) {
                    out.push_back(static_cast<char>((buf[0] << 2) | (buf[1] >> 4)));
                    out.push_back(static_cast<char>(((buf[1] & 0x0Fu) << 4) | (buf[2] >> 2)));
                } else if (pad_count == 2) {
                    out.push_back(static_cast<char>((buf[0] << 2) | (buf[1] >> 4)));
                } else {
                    return std::nullopt;
                }
                count = 0;
            }
            continue;
        }

        if (pad_count > 0) {
            return std::nullopt; // data after padding
        }

        buf[count++] = static_cast<std::uint8_t>(val);
        if (count == 4) {
            out.push_back(static_cast<char>((buf[0] << 2) | (buf[1] >> 4)));
            out.push_back(static_cast<char>(((buf[1] & 0x0Fu) << 4) | (buf[2] >> 2)));
            out.push_back(static_cast<char>(((buf[2] & 0x03u) << 6) | buf[3]));
            count = 0;
        }
    }

    if (pad_count > 0) {
        // Padding must finish on a 4-char quantum.
        if (count != 0) return std::nullopt;
        return out;
    }

    if (count == 1) {
        return std::nullopt; // impossible unpadded remainder
    }
    if (count == 2) {
        out.push_back(static_cast<char>((buf[0] << 2) | (buf[1] >> 4)));
    } else if (count == 3) {
        out.push_back(static_cast<char>((buf[0] << 2) | (buf[1] >> 4)));
        out.push_back(static_cast<char>(((buf[1] & 0x0Fu) << 4) | (buf[2] >> 2)));
    }

    return out;
}

} // namespace base64
