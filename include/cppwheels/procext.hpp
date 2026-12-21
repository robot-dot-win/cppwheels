//  Process library extensions.
//
//  Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#pragma once

#include <string>
#include <string_view>
#include <concepts>
#include <type_traits>
#include "strext.hpp"

namespace cppwheels {

//------------------------------------------------------------------------
// Unified result of a process execution.
struct cmd_status {
    int exitcode{0};
    std::string errmsg;

    // Convenience check.
    [[nodiscard]] bool ok() const noexcept {
        return exitcode == 0 && errmsg.empty();
    }
};
//------------------------------------------------------------------------
namespace detail {
    // Low-level unified entry point; type erasure isolates all OS macros and
    // file stream extensions.
    int execute_cmd(const std::string& cmd, void* ctx,
                    void(*cb)(void*, std::string_view), std::string& errmsg);
}
//------------------------------------------------------------------------
class cmdoutput {
public:
    int exitcode{};             // command exit code
    std::string errmsg{};       // non-empty on error or a non-zero exit code
    TStrVec lines;

    cmdoutput() = default;
    explicit cmdoutput(const std::string& cmd) { setcmd(cmd); }

    // Move construction/assignment.
    cmdoutput(cmdoutput&&) noexcept = default;
    cmdoutput& operator=(cmdoutput&&) noexcept = default;

    // Copy construction/assignment.
    cmdoutput(const cmdoutput&) = default;
    cmdoutput& operator=(const cmdoutput&) = default;

    void setcmd(const std::string& cmd);
};

//------------------------------------------------------------------------
// Process every output line with func and return the execution status.
// C++20 std::invocable enforces a strict generic constraint.
template <std::invocable<std::string_view> F>
[[nodiscard]] cmd_status cmdoutputline(const std::string& cmd, F&& func) {
    auto thunk = [](void* ctx, std::string_view line) {
        (*static_cast<std::remove_reference_t<F>*>(ctx))(line);
    };

    cmd_status status;
    status.exitcode = detail::execute_cmd(cmd, &func, thunk, status.errmsg);
    return status;
}
//------------------------------------------------------------------------

} // namespace cppwheels
