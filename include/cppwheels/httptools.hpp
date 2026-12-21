//  Self-made tools for HTTP-related programming.
//
//  Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#pragma once

#include <string>
#include <string_view>

namespace cppwheels {

inline std::string urlencode(std::string_view src);
inline std::string urldecode(std::string_view src, bool plus_as_space = true);

} // namespace cppwheels

#include "strext.hpp"
#include "httpurl.hpp"
#include "htmlescape.hpp"

namespace cppwheels {

//------------------------------------------------------------------------
// Alternatives to urldecode/urlencode:
//
//    std::string raw_url = "https://example.com/search?q=C++ FastCGI";
//
// https://github.com/yhirose/cpp-httplib
// =========================================
//    // 1. URL encoding
//    std::string encoded = httplib::detail::encode_url(raw_url);
//    // e.g. https%3A%2F%2Fexample.com%2Fsearch%3Fq%3D%2C%2B%20FastCGI
//
//    // 2. URL decoding
//    // The second argument is normally true for standard URL encoding.
//    std::string decoded = httplib::detail::decode_url(encoded, true);
//
// libcurl:
// =========================================
//    // 1. URL encoding
//    std::string encoded;
//    char* output = curl_easy_escape(nullptr, raw_url.c_str(), 0);
//    if (output) {
//        encoded = output;
//        curl_free(output);
//    }
//
//    // 2. URL decoding
//    // Key pitfall: libcurl follows RFC 3986 and never converts '+' to a
//    // space. The application/x-www-form-urlencoded form does encode spaces
//    // as '+', so replace '+' manually before decoding with libcurl.
//    std::replace(encoded.begin(), encoded.end(), '+', ' ');
//
//    char* output = curl_easy_unescape(nullptr, encoded.c_str(), 0, nullptr);
//    if (output) {
//        decoded = output;
//        curl_free(output);
//    }
//------------------------------------------------------------------------

//------------------------------------------------------------------------
// urlencode: strict RFC 3986 encoding.
//
std::string urlencode(std::string_view src)
{
    std::string result;
    // Sufficient for UTF-8 encoded Unicode (worst case: three bytes per char).
    result.reserve(src.size() * 3);

    // Fast lookup table for hexadecimal digits.
    constexpr char hex_chars[] = "0123456789ABCDEF";

    for (char c : src) {
        const auto uc = static_cast<unsigned char>(c);

        // Unreserved characters per RFC 3986 need no encoding.
        if (std::isalnum(uc) || uc == '-' || uc == '_' || uc == '.' || uc == '~') {
            result.push_back(c);
        } else {
            // Encode every other character as %HH.
            result.push_back('%');
            result.push_back(hex_chars[(uc >> 4) & 0xF]);
            result.push_back(hex_chars[uc & 0xF]);
        }
    }
    return result;
}

//------------------------------------------------------------------------
// urldecode: high-performance URL decoding.
//
// plus_as_space == true:  for application/x-www-form-urlencoded
//                 false: for path segments
//
std::string urldecode(std::string_view src, bool plus_as_space)
{
    std::string result;
    // The decoded string can never be longer than the source.
    result.reserve(src.size());

    const char* p = src.data();
    const char* end = p + src.size();

    while (p < end) {
        if (*p == '%') {
            if (p + 2 < end) {
                unsigned int value{};
                auto [ptr, ec] = std::from_chars(p + 1, p + 3, value, 16);
                if (ec == std::errc{}) {
                    result.push_back(static_cast<char>(value));
                    p += 3;
                    continue;
                }
            }
            // A malformed % sequence is treated as a literal '%'.
            result.push_back(*p++);
        } else if (plus_as_space && *p == '+') {
            result.push_back(' ');
            ++p;
        } else {
            result.push_back(*p++);
        }
    }
    return result;
}

//------------------------------------------------------------------------

} // namespace cppwheels
