//  Classes to manipulate configuration (.cfg/.conf/.ini/etc.) files.
//
//  Copyright (C) 2025, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

// Configuration file syntax
// =====================================
//
// Syntax description
// ---------------------------
// Configuration files are plain text files divided into sections, each
// containing zero or more options:
//
// # Comment ...
//
// name_in_empty_section = value 1
//
// [section 1]
//
// [section 2]
// name 1 = value 1   # Comment ...
// name 2 = value 2
// name 3 = Value_contains_#_character   # a comment is mandatory at the line
// name 4 =           # empty value
// name 5             # empty value
//       = Value_of_empty_key_name
//
// Ignored matter
// ---------------------------
// . Empty lines and lines starting with '#' in the first non-space column
//   are ignored.
// . Everything from the rightmost '#' to the end of the line is ignored.
//
// Sections
// ---------------------------
// A section starts with a section header. The header begins with '[', any
// spaces before it being ignored. All characters between the opening bracket
// and the first ']' on the line form the section name; any text after that
// ']' is ignored.
//
// Section names are case-sensitive. Empty names are permitted.
//
// An invalid section header (without ']') is treated as an empty-named
// section (equivalent to "[]").
//
// If the name contains '#', a comment must be added at the line.
//
// Reopening sections
// ---------------------------
// A section is implicitly closed when another header is encountered, but may
// be reopened by repeating its header; new options can be defined and
// existing ones redefined.
//
// Options
// ---------------------------
// An option is a mapping between a name and a value. Options before the
// first section belong to the empty-named section. Options in different
// sections are kept separate even when their names coincide.
//
// An option is defined as:
//
// name = value
//
// . The name cannot start with '[' or '#', which start a header or a comment;
// . The name cannot contain the separator '=' or the comment marker '#';
// . Like section names, an option name may contain spaces, but leading and
//   trailing spaces are removed;
// . If '=' is omitted, the value is an empty string;
// . Option names are case-sensitive and may be empty.
//
// The option value is all text from the separator to the end of the line or
// the rightmost '#'; leading and trailing spaces are removed, while spaces
// inside the value are preserved.
//
// If the value contains '#', a comment must be added at the line.
//-------------------------------------------------------------------------------------------

#pragma once

#include "strext.hpp"

namespace cppwheels {

using TCfgMap = std::map<std::string, TStrMap, std::less<>>;

class cfgfile {
public:
    using section_iterator = TCfgMap::const_iterator;
    using key_iterator     = TStrMap::const_iterator;
    using section_range    = std::ranges::subrange<section_iterator>;
    using key_range        = std::ranges::subrange<key_iterator>;

    // Xstructors. The destructor no longer saves implicitly; callers are
    // responsible for an explicit save().
    cfgfile() = default;
    ~cfgfile() = default;

    cfgfile(const cfgfile&)            = delete;
    cfgfile& operator=(const cfgfile&) = delete;
    cfgfile(cfgfile&&)                 = delete;
    cfgfile& operator=(cfgfile&&)      = delete;

    // File operations (may throw).
    void open(std::string path, bool readonly = true, char sep = '=');
    void save();

    // Read operations:
    [[nodiscard]]
    std::string getStr(std::string_view section, std::string_view key,
                       std::string_view def = {}) const
    {
        if (auto sec_it = cfg_.find(section); sec_it != cfg_.end())
            if (auto key_it = sec_it->second.find(key); key_it != sec_it->second.end())
                return key_it->second;

        return std::string(def);
    }

    template<std::integral T = int>
    [[nodiscard]]
    T getInt(std::string_view section, std::string_view key, T def = T{}) const
    {
        auto s = getStr(section, key);
        return s.empty()? def : str2int<T>(s).value_or(def);
    }

    [[nodiscard]]
    bool getBool(std::string_view section, std::string_view key, bool def = false) const
    {
        auto s = getStr(section, key);
        if (s.empty()) return def;
        const std::string lower = lcases(s);
        return lower == "yes" || lower == "true" || lower == "on";
    }

    [[nodiscard]]
    std::vector<std::string> getStrList(std::string_view section,
                                        std::string_view key,
                                        char delimiter = ',',
                                        split_option opt = split_option::trim) const
    {
        std::vector<std::string> result;
        auto s = getStr(section, key);
        if (!s.empty()) splits(result, s, delimiter, opt);
        return result;
    }

    template<std::integral T = int>
    [[nodiscard]]
    std::vector<T> getIntList(std::string_view section, std::string_view key,
                              T error_value = T{}, char delimiter = ',') const
    {
        std::vector<T> result;
        auto strlist = getStrList(section, key, delimiter);
        result.reserve(strlist.size());
        for (const auto& s : strlist)
            result.push_back(str2int<T>(s).value_or(error_value));
        return result;
    }

    // Modify operations (std::logic_error when read-only).
    void setKey(std::string_view section,
                std::string_view key,
                std::string_view value)
    {
        check_writable();
        cfg_[std::string(section)][std::string(key)] = std::string(value);
        modified_ = true;
    }

    void delSec(std::string_view section)
    {
        check_writable();

#if defined(__cpp_lib_associative_heterogeneous_erasure) && __cpp_lib_associative_heterogeneous_erasure >= 202110L
        // Since C++23: heterogeneous erase(K&&) (P2077R3).
        if (cfg_.erase(section) > 0) modified_ = true;
#else
        if (auto it = cfg_.find(section); it != cfg_.end()) {
            cfg_.erase(it);
            modified_ = true;
        }
#endif
    }

    void delKey(std::string_view section, std::string_view key)
    {
        check_writable();

        if (auto it = cfg_.find(section); it != cfg_.end()) {
#if defined(__cpp_lib_associative_heterogeneous_erasure) && __cpp_lib_associative_heterogeneous_erasure >= 202110L
            if (it->second.erase(key) > 0) modified_ = true;
#else
            if (auto kit = it->second.find(key); kit != it->second.end()) {
                it->second.erase(kit);
                modified_ = true;
            }
#endif
        }
    }

    // Queries:
    [[nodiscard]]
    bool SecExists(std::string_view section) const
    { return cfg_.find(section) != cfg_.end(); }

    [[nodiscard]]
    bool KeyExists(std::string_view section, std::string_view key) const
    {
        if (auto sec_it = cfg_.find(section); sec_it != cfg_.end())
            return sec_it->second.find(key) != sec_it->second.end();
        return false;
    }

    // Ranges (read-only):
    [[nodiscard]]
    section_range sections() const noexcept {
        return std::ranges::subrange(cfg_.cbegin(), cfg_.cend());
    }

    [[nodiscard]]
    key_range keys(std::string_view section) const noexcept {
        if (auto it = cfg_.find(section); it != cfg_.end()) {
            return std::ranges::subrange(it->second.cbegin(), it->second.cend());
        }
        static const TStrMap empty;
        return std::ranges::subrange(empty.cbegin(), empty.cend());
    }

private:
    static constexpr char mark_{'#'};

    TCfgMap     cfg_;
    std::string srcfile_;
    bool        readonly_  = true;
    bool        modified_  = false;
    char        separator_ = '=';

    void parse_stream(std::istream& is);
    void write_stream(std::ostream& os) const;

    void check_writable() const
    { if (readonly_) throw std::logic_error("cfgfile: instance is read-only"); }
};

} // namespace cppwheels
