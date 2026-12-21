//  Lightweight UUID generator.
//  Only UUID v4 conforming to RFC 4122 is supported.
//
//  Copyright (C) 2025, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <random>
#include <thread>
#include <stdexcept>
#include <charconv>
#include <version>

#ifdef __cpp_lib_format
#include <format>
#else
#include <ostream>
#endif

namespace cppwheels::ltuuid {

namespace detail {
// Thread-local random engine.
inline auto& random_engine() noexcept {
    thread_local std::mt19937_64 eng{std::random_device{}()};
    return eng;
}
} // namespace detail

//------------------------------------------------------------------------
struct uuid {
    std::uint64_t ab;
    std::uint64_t cd;

    auto operator<=>(const uuid&) const = default;

    std::string str() const;

#ifdef __cpp_lib_format
    template<typename FormatContext>
    auto format(FormatContext& ctx) const {
        return std::format_to(ctx.out(), "{}", str());
    }
#else
    friend std::ostream& operator<<(std::ostream& os, const uuid& u) {
        return os << u.str();
    }
#endif
};

//------------------------------------------------------------------------
// Default zero UUID.
inline uuid uuid0() noexcept { return {0, 0}; }

// UUID v4.
inline uuid uuid4() noexcept {
    static thread_local std::uniform_int_distribution<std::uint64_t> dist;
    return {
        (dist(detail::random_engine()) & 0xFFFFFFFFFFFF0FFFULL) | 0x0000000000004000ULL,
        (dist(detail::random_engine()) & 0x3FFFFFFFFFFFFFFFULL) | 0x8000000000000000ULL
    };
}

// Rebuild a UUID from a pair of 64-bit integers.
inline uuid rebuild(std::uint64_t ab, std::uint64_t cd) noexcept { return {ab, cd}; }

// Rebuild a UUID from a string.
uuid rebuild(std::string_view uustr);

// Rebuild a UUID from a string without throwing; returns the zero UUID on error.
inline uuid rebuild_ne(std::string_view uustr) noexcept
{
    try { return rebuild(uustr); } catch(...) { return {0, 0}; }
}

} // namespace cppwheels::ltuuid

//------------------------------------------------------------------------
// Formatter specialization for cppwheels::ltuuid::uuid.
//------------------------------------------------------------------------
#ifdef __cpp_lib_format
template <>
struct std::formatter<cppwheels::ltuuid::uuid> : std::formatter<std::string> {
    template <typename FormatContext>
    auto format(const cppwheels::ltuuid::uuid& u, FormatContext& ctx) const {
        return std::formatter<std::string>::format(u.str(), ctx);
    }
};
#endif
