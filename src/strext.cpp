//  String library extensions.
//
//  Copyright (C) 2024, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#include <random>
#include <cstddef>
#include <iterator>
#include <cppwheels/strext.hpp>

namespace cppwheels {

//----------------------------------------------------------------------------------------------------
// Find and replace every non-overlapping occurrence using a Boyer-Moore searcher.
//----------------------------------------------------------------------------------------------------
std::string replall(std::string_view src, std::string_view sfind, std::string_view swith)
{
    // Return the source unchanged when a match is impossible; also avoids an infinite loop.
    if (src.empty() || sfind.empty() || sfind.length() > src.length())
        return std::string{src};

    // Phase 1: collect the positions of all non-overlapping matches.
    const auto searcher = std::boyer_moore_searcher(sfind.begin(), sfind.end());
    std::vector<std::size_t> matches{};
    auto it = src.begin();
    const auto end = src.end();

    while (it != end) {
        const auto match = std::search(it, end, searcher);
        if (match == end) break;
        matches.emplace_back(static_cast<std::size_t>(std::distance(src.begin(), match)));
        it = match + sfind.length();
    }

    if (matches.empty()) return std::string{src};

    // Phase 2: build the result string.
    std::string result{};

    // Reserve only when the string grows. Use a signed difference to prevent
    // integer underflow when the replacement is shorter.
    const std::ptrdiff_t diff =
        static_cast<std::ptrdiff_t>(swith.length()) -
        static_cast<std::ptrdiff_t>(sfind.length());
    if (diff > 0) {
        const std::size_t new_capacity =
            src.length() + matches.size() * static_cast<std::size_t>(diff);
        result.reserve(new_capacity);
    }

    std::size_t last_pos{};
    const std::size_t find_len = sfind.length();
    for (const auto& pos : matches) {
        result.append(src.data() + last_pos, pos - last_pos);
        result.append(swith);
        last_pos = pos + find_len;
    }
    result.append(src.data() + last_pos, src.length() - last_pos);

    return result;
}
//----------------------------------------------------------------------------------------
std::string genPassword(PasswordSecurityLevel level, std::size_t length) noexcept
{
    const std::string lowercase  { "abcdefghijklmnopqrstuvwxyz" };
    const std::string uppercase  { "ABCDEFGHIJKLMNOPQRSTUVWXYZ" };
    const std::string digits     { "0123456789" };
    const std::string specials   { "!@#$%^&*()_+-=[]{}|;':\",./<>?" };

    std::string full_charset;
    bool req_lower{}, req_upper{}, req_digit{}, req_special{};

    switch (level) {
        case PasswordSecurityLevel::LOW:
            full_charset = lowercase + digits;
            req_lower = req_digit = true;
            break;
        case PasswordSecurityLevel::MEDIUM:
            full_charset = lowercase + uppercase + digits;
            req_lower = req_upper = req_digit = true;
            break;
        case PasswordSecurityLevel::HIGH:
        default:
            full_charset = lowercase + uppercase + digits + specials;
            req_lower = req_upper = req_digit = req_special = true;
            break;
    }

    // Ensure the length can hold every required character class.
    const std::size_t min_length =
        (req_lower ? 1 : 0) + (req_upper ? 1 : 0) +
        (req_digit ? 1 : 0) + (req_special ? 1 : 0);
    length = std::max(min_length, length);

    // std::random_device is generally a CSPRNG on modern platforms (urandom/BCrypt);
    // std::mt19937 is deliberately avoided to prevent state-cloning attacks.
    thread_local std::random_device crypto_gen;
    std::uniform_int_distribution<std::size_t> dis(0, full_charset.size() - 1);

    // Rejection sampling: draw freely and retry until all constraints hold,
    // preserving perfectly uniform entropy without swap biases.
    while (true) {
        std::string password;
        password.reserve(length);

        bool has_l{}, has_u{}, has_d{}, has_s{};

        for (std::size_t i = 0; i < length; ++i) {
            char c = full_charset[dis(crypto_gen)];
            password += c;

            if (req_lower && lowercase.find(c) != std::string::npos) has_l = true;
            else if (req_upper && uppercase.find(c) != std::string::npos) has_u = true;
            else if (req_digit && digits.find(c) != std::string::npos) has_d = true;
            else if (req_special && specials.find(c) != std::string::npos) has_s = true;
        }

        if ((!req_lower || has_l) && (!req_upper || has_u) &&
            (!req_digit || has_d) && (!req_special || has_s))
            return password;
    }
}
//----------------------------------------------------------------------------------------
bool chkPassword(std::string_view password, PasswordSecurityLevel level, std::size_t min_length) noexcept
{
    constexpr std::string_view special_chars {"!@#$%^&*()_+-=[]{}|;':\",./<>?"};

    enum CharFlags : std::uint8_t {
        LOWER   = 1 << 0,
        UPPER   = 1 << 1,
        DIGIT   = 1 << 2,
        SPECIAL = 1 << 3
    };

    if (password.length() < min_length) return false;

    std::uint8_t flags{};

    const auto check_complete = [level, &flags] {
        switch (level) {
            case PasswordSecurityLevel::LOW:
                return (flags & LOWER) && (flags & DIGIT);
            case PasswordSecurityLevel::MEDIUM:
                return (flags & LOWER) && (flags & UPPER) && (flags & DIGIT);
            case PasswordSecurityLevel::HIGH:
                return (flags & LOWER) && (flags & UPPER) &&
                       (flags & DIGIT) && (flags & SPECIAL);
        }
        return false;
    };

    for (const char c : password) {
        if      (std::islower(static_cast<unsigned char>(c))) flags |= LOWER;
        else if (std::isupper(static_cast<unsigned char>(c))) flags |= UPPER;
        else if (std::isdigit(static_cast<unsigned char>(c))) flags |= DIGIT;
        else if (special_chars.find(c) != std::string_view::npos) flags |= SPECIAL;

        if (check_complete()) return true;
    }
    return check_complete();
}
//----------------------------------------------------------------------------------------

} // namespace cppwheels
