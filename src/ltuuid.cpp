//  Lightweight UUID generator.
//  Only UUID v4 conforming to RFC 4122 is supported.
//
//  Copyright (C) 2025, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#include <cppwheels/ltuuid.hpp>

#include <string>

namespace cppwheels::ltuuid {

//------------------------------------------------------------------------
// String conversion.
std::string uuid::str() const
{
    constexpr auto hex = "0123456789abcdef";
    std::array<char, 36> buf{};

    auto fill = [&](std::uint64_t val, std::size_t start, std::size_t len) {
        for (std::size_t i = 0; i < len; ++i)
            buf[start + i] = hex[(val >> (4 * (len - 1 - i))) & 0xF];
    };

    fill(ab >> 32, 0, 8);            buf[8]  = '-';
    fill((ab >> 16) & 0xFFFF, 9, 4); buf[13] = '-';
    fill(ab & 0xFFFF, 14, 4);        buf[18] = '-';
    fill(cd >> 48, 19, 4);           buf[23] = '-';
    fill(cd & 0xFFFFFFFFFFFF, 24, 12);

    return std::string(buf.data(), buf.size());
}
//------------------------------------------------------------------------
// Rebuild from a string.
uuid rebuild(std::string_view uustr)
{
    if (uustr.size() != 36)
        throw std::runtime_error("Invalid UUID string length");

    if (uustr[8] != '-' || uustr[13] != '-' || uustr[18] != '-' || uustr[23] != '-')
        throw std::runtime_error("Invalid UUID string format");

    std::uint64_t five_parts[5] {};
    const std::size_t len[] { 8, 4, 4, 4, 12 };

    const char *p = uustr.data();
    for (int i = 0; i < 5; ++i, ++p) {
        if (auto [ptr, ec] = std::from_chars(p, p + len[i], five_parts[i], 16);
            ec != std::errc{} || ptr != p + len[i])
            throw std::runtime_error("Invalid hexadecimal characters in UUID string (part " +
                                     std::to_string(i + 1) + ")");
        p += len[i];
    }

    return { (five_parts[0] << 32) | (five_parts[1] << 16) | five_parts[2],
             (five_parts[3] << 48) | five_parts[4] };
}
//------------------------------------------------------------------------

} // namespace cppwheels::ltuuid
