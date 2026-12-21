//  Classes to manipulate configuration (.cfg/.conf/.ini/etc.) files.
//
//  Copyright (C) 2025, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#include <iostream>
#include <fstream>
#include <istream>
#include <filesystem>
#include <cppwheels/cfgfile.hpp>

namespace cppwheels {

//---------------------------------------------------------------------------------------
void cfgfile::open(std::string path, bool readonly, char sep)
{
    if (path.empty()) throw std::invalid_argument("cfgfile::open: path empty");

    if (!srcfile_.empty()) {    // reuse the instance
        if (modified_ && !readonly_) save();   // may throw
        cfg_.clear();
        modified_ = false;
    }

    srcfile_   = std::move(path);
    separator_ = sep;
    readonly_  = readonly;

    std::error_code ec;
    const bool exists = std::filesystem::exists(srcfile_, ec);
    if (ec) throw std::filesystem::filesystem_error(
        "cfgfile::open: cannot stat file", srcfile_, ec);

    if (exists) {
        std::ifstream ifs(srcfile_);
        if (!ifs.is_open()) throw std::runtime_error(
            "cfgfile::open: cannot open file: " + srcfile_);
        parse_stream(ifs);
    } else {
        if (readonly) throw std::filesystem::filesystem_error(
            "cfgfile::open: file not found", srcfile_,
            std::make_error_code(std::errc::no_such_file_or_directory));

        // Writable mode: try to create the file.
        std::ofstream ofs(srcfile_);
        if (!ofs.is_open()) throw std::runtime_error(
            "cfgfile::open: cannot create file: " + srcfile_);
    }
}

//---------------------------------------------------------------------------------------
void cfgfile::save()
{
    check_writable();

    std::ofstream ofs(srcfile_, std::ios::trunc);
    if (!ofs.is_open()) throw std::runtime_error(
        "cfgfile::save: cannot open file: " + srcfile_);

    ofs.exceptions(std::ofstream::failbit | std::ofstream::badbit);

    try {
        write_stream(ofs);
        ofs.close();
    } catch (const std::ios_base::failure& e) {
        throw std::runtime_error(std::string("cfgfile::save: I/O error: ") + e.what());
    }

    modified_ = false;
}

//---------------------------------------------------------------------------------------
void cfgfile::parse_stream(std::istream& is)
{
    cfg_.clear();
    std::string line;
    std::string current_section{};

    while (std::getline(is, line)) {
        const std::string_view linesv = rmcommsv(line, mark_);
        if (linesv.empty()) continue;
        if (linesv[0] == '[') {
            current_section = std::string(lrmarksv(linesv, '[', ']'));   // may be empty if ']' is missing
            continue;
        }
        const auto& [key, value] = splitpairsv(linesv, separator_);   // key and/or value may be empty
        cfg_[current_section][std::string(key)] = std::string(value);
    }
}

//---------------------------------------------------------------------------------------
void cfgfile::write_stream(std::ostream& os) const
{
    // When a section name or key/value contains '#', append a comment at
    // the end automatically.
    auto add_comment = [&](){ os << "  " << mark_ << " must have a comment at tail"; };

    for (const auto& [sec_name, kvs] : cfg_) {
        os << '[' << sec_name << ']';
        if (sec_name.find(mark_) != std::string::npos) add_comment();
        os << '\n';
        for (const auto& [k, v] : kvs) {
            os << k << separator_ << v;
            if (k.find(mark_) != std::string::npos || v.find(mark_) != std::string::npos)
                add_comment();
            os << '\n';
        }
        os << '\n';
    }
}

//---------------------------------------------------------------------------------------

} // namespace cppwheels
