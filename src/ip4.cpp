//  Classes related to IPv4.
//
//  Copyright (C) 2024, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#include <charconv>
#include <string_view>
#include <cppwheels/ip4.hpp>

namespace cppwheels {

//-------------------------------------------------------------------------------------------
ip4::ip4(std::string_view sv) {
    std::size_t start{};
    int idx{};

    for (; idx < 4; ++idx) {
        std::size_t end = sv.find('.', start);

        if (idx == 3)
            end = sv.size();
        else if (end == std::string_view::npos)
            throw std::invalid_argument("Bad IPv4 format");

        const auto part = sv.substr(start, end - start);
        std::uint32_t byte;
        auto [ptr, ec] = std::from_chars(part.data(), part.data() + part.size(), byte);

        if (ec != std::errc{} || ptr != part.data() + part.size() || byte > 255)
            throw std::invalid_argument("Invalid IPv4 component");

        (*this)[idx] = static_cast<std::uint8_t>(byte);
        start = end + 1;
    }
    if (idx != 4 || start - 1 != sv.size())
        throw std::invalid_argument("Extra characters in IPv4");
}

//-------------------------------------------------------------------------------------------
ip4net::ip4net(std::string_view ipsv) {
    const std::size_t slash = ipsv.find('/');
    address_ = ip4(ipsv.substr(0, slash));  // may throw

    if (slash == std::string_view::npos) {
        mask_ = 32;
        return;
    }

    const std::string_view mask_sv {ipsv.substr(slash + 1)};
    if (mask_sv.find('.') != std::string_view::npos) {
        const ip4 mask(mask_sv);  // may throw
        // The mask bits must be continuous '1' bits from the left.
        const auto continuous = std::countl_one(mask.get_aa());
        if (continuous != std::popcount(mask.get_aa()))
            throw std::invalid_argument("Invalid IPv4 mask pattern");
        mask_ = static_cast<std::uint8_t>(continuous);
    } else {
        std::uint32_t bits;
        auto [ptr, ec] = std::from_chars(mask_sv.data(), mask_sv.data() + mask_sv.size(), bits);
        if (ec != std::errc{} || bits > 32)
            throw std::invalid_argument("Invalid IPv4 mask bits");
        mask_ = static_cast<std::uint8_t>(bits);
    }
}
//-------------------------------------------------------------------------------------------

} // namespace cppwheels
