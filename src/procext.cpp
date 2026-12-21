//  Process library extensions.
//
//  Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <cerrno>
#include <istream>
#include <string>
#include <cppwheels/procext.hpp>

#if !defined(_WIN32) && !defined(_WIN64) && !defined(WIN32) && !defined(WIN64)
#  include <sys/wait.h>   // required for WIFEXITED/WEXITSTATUS macros
#endif

// GNU libstdc++ extension: stdio_filebuf.
#if defined(__GNUC__) && !defined(_MSC_VER)
#  include <ext/stdio_filebuf.h>
#endif

namespace cppwheels::detail {

//------------------------------------------------------------------------
// Low-level unified entry point. All platform-specific popen/pclose
// handling and file stream extensions are isolated here.
int execute_cmd(const std::string& cmd, void* ctx,
                void(*cb)(void*, std::string_view), std::string& errmsg)
{
    errmsg.clear();
    if (cmd.empty()) return 0;

    int raw_status = 0;
    auto closer = [&raw_status](FILE* f) {
        if (f) {
#if defined(_WIN32) || defined(_WIN64) || defined(WIN32) || defined(WIN64)
            raw_status = _pclose(f);
#else
            raw_status = pclose(f);
#endif
        }
    };

#if defined(_WIN32) || defined(_WIN64) || defined(WIN32) || defined(WIN64)
    std::unique_ptr<FILE, decltype(closer)> pipe(_popen(cmd.c_str(), "r"), closer);
#else
    std::unique_ptr<FILE, decltype(closer)> pipe(popen(cmd.c_str(), "r"), closer);
#endif

    if (!pipe) {
#if defined(_WIN32) || defined(_WIN64) || defined(WIN32) || defined(WIN64)
        char errbuf[256];
        strerror_s(errbuf, sizeof(errbuf), errno);
        errmsg = "popen failed: " + std::string(errbuf);
#else
        errmsg = "popen failed: " + std::string(std::strerror(errno));
#endif
        return -1;
    }

#if defined(__GNUC__) && !defined(_MSC_VER)
    __gnu_cxx::stdio_filebuf<char> filebuf(pipe.get(), std::ios::in);
    std::istream is(&filebuf);
    std::string line;
    while (std::getline(is, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
            line.pop_back();
        if (!line.empty() && cb) cb(ctx, std::string_view(line));
    }
#else
    // Portable fallback without non-standard filebuf: read chunks with
    // fgets and split on CR/LF manually.
    std::array<char, 256> buffer;
    std::string current_line;
    current_line.reserve(256);

    while (std::fgets(buffer.data(), static_cast<int>(buffer.size()), pipe.get()) != nullptr) {
        std::string_view chunk(buffer.data());
        current_line += chunk;

        auto end_pos = current_line.find_first_of("\r\n");
        while (end_pos != std::string::npos) {
            std::string_view line(current_line.data(), end_pos);
            if (!line.empty() && cb) cb(ctx, line);

            auto next_start = current_line.find_first_not_of("\r\n", end_pos);
            if (next_start == std::string::npos) {
                current_line.clear();
                break;
            }
            current_line.erase(0, next_start);
            end_pos = current_line.find_first_of("\r\n");
        }
    }

    if (!current_line.empty()) {
        while (!current_line.empty() && (current_line.back() == '\r' || current_line.back() == '\n'))
            current_line.pop_back();
        if (!current_line.empty() && cb) cb(ctx, std::string_view(current_line));
    }
#endif

    // Release the pipe explicitly so the close status is collected here.
    pipe.reset();

    int exit_code = -1;
#if defined(_WIN32) || defined(_WIN64) || defined(WIN32) || defined(WIN64)
    exit_code = raw_status;
#else
    if (raw_status != -1 && WIFEXITED(raw_status))
        exit_code = WEXITSTATUS(raw_status);
#endif

    if (exit_code == -1) {
        if (raw_status == -1) {
            errmsg = "pclose failed";
        } else {
#if !defined(_WIN32) && !defined(_WIN64) && !defined(WIN32) && !defined(WIN64)
            if (WIFSIGNALED(raw_status))
                errmsg = "killed by signal " + std::to_string(WTERMSIG(raw_status));
            else
#endif
                errmsg = "unknown error getting exit status";
        }
    } else if (exit_code != 0) {
        errmsg = "command exited with code " + std::to_string(exit_code);
    }

    return exit_code;
}
//------------------------------------------------------------------------

} // namespace cppwheels::detail

namespace cppwheels {

//------------------------------------------------------------------------
void cmdoutput::setcmd(const std::string& cmd)
{
    exitcode = 0;
    errmsg.clear();
    lines.clear();

    if (cmd.empty()) return;

    // Inject every output line produced by the unified entry point into
    // this instance's line container.
    auto thunk = [](void* ctx, std::string_view line) {
        static_cast<cmdoutput*>(ctx)->lines.emplace_back(line);
    };

    exitcode = detail::execute_cmd(cmd, this, thunk, errmsg);
}
//------------------------------------------------------------------------

} // namespace cppwheels
