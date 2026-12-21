//  Classes related to IPv4.
//
//  Copyright (C) 2024, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#pragma once

#include <string>
#include <stdexcept>
#include <cstdint>
#include <algorithm>
#include <compare>  // since C++20
#include <bit>      // since C++20

namespace cppwheels {

// Portable endian-aware byte index for the host-order uint32_t representation
// of an IPv4 address (a.b.c.d <=> (a<<24)|(b<<16)|(c<<8)|d).
// Uses C++20 std::endian; works on little-endian and big-endian hosts.
// Mixed-endian platforms are not supported.
constexpr std::size_t ip4_byte_index(std::size_t n) noexcept {
    if constexpr (std::endian::native == std::endian::little) {
        return 3 - n;
    } else {
        return n;   // big-endian (or any non-little)
    }
}

//-------------------------------------------------------------------------------------------
class ip4 {
protected:
    union {
        std::uint32_t aa;
        std::uint8_t  ba_[4];
    };
public:
    ip4(std::uint32_t _aa = 0): aa(_aa) {}
    ip4(std::uint8_t b0, std::uint8_t b1, std::uint8_t b2, std::uint8_t b3): ba_{b0, b1, b2, b3} {
        if constexpr (ip4_byte_index(0) != 0) std::reverse(ba_, ba_ + 4);
    }

    ip4(std::string_view sv);
    ip4(const char* pa): ip4(pa ? std::string_view{pa} : throw std::invalid_argument("Null IPv4 string")) {}

          std::uint8_t& operator[](std::size_t n)       { return ba_[ip4_byte_index(n)]; }
    const std::uint8_t& operator[](std::size_t n) const { return ba_[ip4_byte_index(n)]; }

    [[nodiscard]] std::uint32_t get_aa() const noexcept { return aa; }

    // High-performance dotted-decimal conversion.
    [[nodiscard]] std::string sa() const {
        char buf[16];
        char* p = buf;
        auto write_octet_safe = [&p](std::uint8_t val) noexcept {
            if (val >= 100) {
                *p++ = static_cast<char>('0' + val / 100);
                *p++ = static_cast<char>('0' + (val % 100) / 10);
                *p++ = static_cast<char>('0' + val % 10);
            } else if (val >= 10) {
                *p++ = static_cast<char>('0' + val / 10);
                *p++ = static_cast<char>('0' + val % 10);
            } else {
                *p++ = static_cast<char>('0' + val);
            }
        };

        write_octet_safe(ba_[ip4_byte_index(0)]); *p++ = '.';
        write_octet_safe(ba_[ip4_byte_index(1)]); *p++ = '.';
        write_octet_safe(ba_[ip4_byte_index(2)]); *p++ = '.';
        write_octet_safe(ba_[ip4_byte_index(3)]);

        return std::string(buf, p - buf);
    }

    auto operator<=>(const ip4& other) const noexcept { return aa <=> other.aa; }

    operator std::uint32_t() const noexcept { return aa; }

    ip4& operator ++()    noexcept { ++aa; return *this; }
    ip4& operator --()    noexcept { --aa; return *this; }
    ip4  operator ++(int) noexcept { return aa++; }
    ip4  operator --(int) noexcept { return aa--; }

    ip4& operator +=(int n) noexcept { aa += n; return *this; }
    ip4& operator -=(int n) noexcept { aa -= n; return *this; }

    ip4 operator +(int n) const noexcept { return ip4(aa + n); }
    ip4 operator -(int n) const noexcept { return ip4(aa - n); }

    ip4  operator >>(std::uint8_t nbit) const noexcept { return ip4(static_cast<std::uint32_t>(static_cast<std::uint64_t>(aa) >> nbit)); }
    ip4  operator <<(std::uint8_t nbit) const noexcept { return ip4(static_cast<std::uint32_t>(static_cast<std::uint64_t>(aa) << nbit)); }

    ip4& operator >>=(std::uint8_t nbit) noexcept { aa = static_cast<std::uint32_t>(static_cast<std::uint64_t>(aa) >> nbit); return *this; }
    ip4& operator <<=(std::uint8_t nbit) noexcept { aa = static_cast<std::uint32_t>(static_cast<std::uint64_t>(aa) << nbit); return *this; }

    // Validate and assign an IPv4 value, swallowing exceptions.
    [[nodiscard]] bool vali(std::string_view sv) noexcept {
        try { *this = ip4(sv); } catch(...) { return false; }
        return true;
    }
    [[nodiscard]] bool vali(const char* pa) noexcept {
        try { *this = ip4(pa); } catch(...) { return false; }
        return true;
    }
};

//-------------------------------------------------------------------------------------------
class ip4net {
protected:
    ip4 address_;
    std::uint8_t mask_;
public:
    ip4net(ip4 addr = {}, std::uint8_t mask = 32)
        : address_(addr), mask_(mask > 32 ? throw std::out_of_range("Invalid mask") : mask) {}

    // ips: "ip[/mask]", e.g. "192.168.0.6", "192.168.0.8/26",
    //      "192.168.0.8/255.255.255.192".
    // When "/bits" is omitted, the mask defaults to 32.
    explicit ip4net(std::string_view ipsv);
    explicit ip4net(const char* ipc) {
        if (ipc) *this = ip4net(std::string_view{ipc});
        else throw std::invalid_argument("Null IPv4 net string.");
    }

    [[nodiscard]] std::uint8_t nmask() const { return mask_; }
    [[nodiscard]] ip4 addr() const { return address_; }
    [[nodiscard]] ip4 imask() const {
        // The shift count must never reach the width.
        return ip4(static_cast<std::uint32_t>(static_cast<std::uint64_t>(UINT32_MAX) << (32 - mask_)));
    }
    [[nodiscard]] ip4 subnet() const {
        return ip4(static_cast<std::uint32_t>(
            static_cast<std::uint64_t>(address_.get_aa()) &
            (static_cast<std::uint64_t>(UINT32_MAX) << (32 - mask_))));
    }
    [[nodiscard]] ip4 brdcast() const {
        return ip4(static_cast<std::uint32_t>(
            static_cast<std::uint64_t>(address_.get_aa()) |
            (static_cast<std::uint64_t>(UINT32_MAX) >> mask_)));
    }

    // Validate and assign an ip4net value, swallowing exceptions.
    [[nodiscard]] bool vali(ip4 ip, std::uint8_t msk) noexcept {
        try { *this = ip4net(ip, msk); } catch(...) { return false; }
        return true;
    }
    [[nodiscard]] bool vali(std::string_view ips) noexcept {
        try { *this = ip4net(ips); } catch(...) { return false; }
        return true;
    }
};
//-------------------------------------------------------------------------------------------

} // namespace cppwheels
