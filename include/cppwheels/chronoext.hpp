//  Chrono library extensions.
//
//  Header-only file.
//
//  Copyright (C) 2025, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#pragma once

#include <concepts>
#include <chrono>
#include <map>
#include <string>
#include <stdexcept>

#if defined(__cpp_lib_chrono) && (__cpp_lib_chrono >= 201907L)
    #include <format>
#else
    #include <iomanip>
    #include <ctime>
    #include <sstream>
#endif

namespace cppwheels {

using StdClkTP  = std::chrono::time_point<std::chrono::steady_clock>;
using StdClkDur = std::chrono::steady_clock::duration;

using SysClkTP  = std::chrono::time_point<std::chrono::system_clock>;
using SysClkDur = std::chrono::system_clock::duration;

enum class TimeUnit { Nano, Micro, Milli, Second, Minute, Hour, Day, Week, Month, Year };

inline StdClkDur time_dura(std::time_t value, TimeUnit unit)
{
    switch (unit) {
    case TimeUnit::Nano:   return std::chrono::nanoseconds(value);
    case TimeUnit::Micro:  return std::chrono::microseconds(value);
    case TimeUnit::Milli:  return std::chrono::milliseconds(value);
    case TimeUnit::Second: return std::chrono::seconds(value);
    case TimeUnit::Minute: return std::chrono::minutes(value);
    case TimeUnit::Hour:   return std::chrono::hours(value);
    case TimeUnit::Day:    return std::chrono::days(value);      // since C++20
    case TimeUnit::Week:   return std::chrono::weeks(value);     // since C++20
    case TimeUnit::Month:  return std::chrono::months(value);    // since C++20
    case TimeUnit::Year:   return std::chrono::years(value);     // since C++20
    default:
        throw std::invalid_argument("Unsupported time unit");
    }
}

template <typename T> inline StdClkDur time_dura(std::time_t value) noexcept { return T(value); }

inline auto stdnow() noexcept { return std::chrono::steady_clock::now(); }
inline auto sysnow() noexcept { return std::chrono::system_clock::now(); }
#if defined(__cpp_lib_chrono) && (__cpp_lib_chrono >= 201907L)
inline auto locnow() {
    return std::chrono::zoned_time{std::chrono::current_zone(), sysnow()};
}
#else
inline auto locnow() { return std::chrono::system_clock::to_time_t(sysnow()); }
#endif

//------------------------------------------------------------------------------------------------
namespace detail {

// Convert time_t to local calendar time using std::localtime (not thread-safe).
// A later revision may switch to a re-entrant alternative with a newer standard.
// Returns a zero-initialized std::tm on failure.
inline std::tm safe_localtime(std::time_t tt) noexcept
{
    std::tm tm{};
    if (const std::tm* p = std::localtime(&tt))
        tm = *p;
    return tm;
}

// Build a chrono/strftime format string into a caller-provided buffer.
// A separator of '\0' means "no separator".
// Returns the number of characters written (excluding the terminating NUL).
// The buffer must be large enough (32 bytes is ample).
constexpr std::size_t make_datetime_fmt(char* buf, const char date_deli,
                                         const char dt_deli, const char time_deli) noexcept
{
    char* p = buf;
    *p++ = '{'; *p++ = ':';               // chrono format prefix (ignored by strftime)
    *p++ = '%'; *p++ = 'Y';
    if (date_deli != '\0') *p++ = date_deli;
    *p++ = '%'; *p++ = 'm';
    if (date_deli != '\0') *p++ = date_deli;
    *p++ = '%'; *p++ = 'd';
    if (dt_deli   != '\0') *p++ = dt_deli;
    *p++ = '%'; *p++ = 'H';
    if (time_deli != '\0') *p++ = time_deli;
    *p++ = '%'; *p++ = 'M';
    if (time_deli != '\0') *p++ = time_deli;
    *p++ = '%'; *p++ = 'S';
    *p++ = '}';
    *p   = '\0';
    return static_cast<std::size_t>(p - buf);
}

constexpr std::size_t make_date_fmt(char* buf, const char deli) noexcept
{
    char* p = buf;
    *p++ = '{'; *p++ = ':';
    *p++ = '%'; *p++ = 'Y';
    if (deli != '\0') *p++ = deli;
    *p++ = '%'; *p++ = 'm';
    if (deli != '\0') *p++ = deli;
    *p++ = '%'; *p++ = 'd';
    *p++ = '}';
    *p   = '\0';
    return static_cast<std::size_t>(p - buf);
}

constexpr std::size_t make_time_fmt(char* buf, const char deli) noexcept
{
    char* p = buf;
    *p++ = '{'; *p++ = ':';
    *p++ = '%'; *p++ = 'H';
    if (deli != '\0') *p++ = deli;
    *p++ = '%'; *p++ = 'M';
    if (deli != '\0') *p++ = deli;
    *p++ = '%'; *p++ = 'S';
    *p++ = '}';
    *p   = '\0';
    return static_cast<std::size_t>(p - buf);
}

// Convert the chrono-style format "{:...}" to a classic strftime format by
// skipping the leading "{:" and replacing the trailing '}' with NUL.
// The buffer is modified in place; the returned pointer is valid for the
// lifetime of the buffer.
inline const char* to_strftime(char* chrono_fmt) noexcept
{
    char* p = chrono_fmt;
    while (*p && *p != '}') ++p;
    *p = '\0';                 // drop the trailing '}'
    return chrono_fmt + 2;     // skip "{:"
}

} // namespace detail

//------------------------------------------------------------------------------------------------
// Format a time_point as "YYYY-MM-DD HH:MM:SS" (or with custom separators).
// A delimiter of '\0' means the corresponding separator is omitted.
template <typename Clock, typename Duration>
inline std::string str_datetime(
    const std::chrono::time_point<Clock, Duration>& tp,
    const char date_deli = '-',
    const char dt_deli   = ' ',
    const char time_deli = ':')
{
    char fmt[32];
    detail::make_datetime_fmt(fmt, date_deli, dt_deli, time_deli);

#if defined(__cpp_lib_chrono) && (__cpp_lib_chrono >= 201907L)
    const auto local = std::chrono::zoned_time{
        std::chrono::current_zone(),
        std::chrono::floor<std::chrono::seconds>(
            std::chrono::clock_cast<std::chrono::system_clock>(tp))
    }.get_local_time();
    return std::vformat(fmt, std::make_format_args(local));
#else
    static_assert(std::is_same_v<Clock, std::chrono::system_clock>,
                  "Only system_clock::time_point is supported when zoned_time is unavailable");
    const auto tt = Clock::to_time_t(tp);
    const auto tm = detail::safe_localtime(tt);
    std::ostringstream oss;
    oss << std::put_time(&tm, detail::to_strftime(fmt));
    return oss.str();
#endif
}
//------------------------------------------------------------------------------------------------
// Format a time_point as "YYYY-MM-DD" (or with a custom separator).
// A delimiter of '\0' means no separator (e.g. "20251026").
template <typename Clock, typename Duration>
inline std::string str_date(
    const std::chrono::time_point<Clock, Duration>& tp,
    const char deli = '-')
{
    char fmt[16];
    detail::make_date_fmt(fmt, deli);

#if defined(__cpp_lib_chrono) && (__cpp_lib_chrono >= 201907L)
    const auto local = std::chrono::zoned_time{
        std::chrono::current_zone(),
        std::chrono::floor<std::chrono::days>(
            std::chrono::clock_cast<std::chrono::system_clock>(tp))
    }.get_local_time();
    return std::vformat(fmt, std::make_format_args(local));
#else
    static_assert(std::is_same_v<Clock, std::chrono::system_clock>,
                  "Only system_clock::time_point is supported when zoned_time is unavailable");
    const auto tt = Clock::to_time_t(tp);
    const auto tm = detail::safe_localtime(tt);
    std::ostringstream oss;
    oss << std::put_time(&tm, detail::to_strftime(fmt));
    return oss.str();
#endif
}
//------------------------------------------------------------------------------------------------
// Format a time_point as "HH:MM:SS" (or with a custom separator).
// A delimiter of '\0' means no separator (e.g. "143052").
template <typename Clock, typename Duration>
inline std::string str_time(
    const std::chrono::time_point<Clock, Duration>& tp,
    const char deli = ':')
{
    char fmt[16];
    detail::make_time_fmt(fmt, deli);

#if defined(__cpp_lib_chrono) && (__cpp_lib_chrono >= 201907L)
    const auto local = std::chrono::zoned_time{
        std::chrono::current_zone(),
        std::chrono::floor<std::chrono::seconds>(
            std::chrono::clock_cast<std::chrono::system_clock>(tp))
    }.get_local_time();
    return std::vformat(fmt, std::make_format_args(local));
#else
    static_assert(std::is_same_v<Clock, std::chrono::system_clock>,
                  "Only system_clock::time_point is supported when zoned_time is unavailable");
    const auto tt = Clock::to_time_t(tp);
    const auto tm = detail::safe_localtime(tt);
    std::ostringstream oss;
    oss << std::put_time(&tm, detail::to_strftime(fmt));
    return oss.str();
#endif
}

//------------------------------------------------------------------------------------------------
// One-shot timeout guard. The first call to expires() is guaranteed to return
// true because the embedded time point is initialized as now - duration.
class TTimeout {
private:
    StdClkDur dur_{};  // must be declared before tp_ for correct initialization order
    StdClkTP  tp_{};

public:
    TTimeout(StdClkDur dur)
        : dur_(dur), tp_(stdnow()-dur_) {}

    TTimeout(std::time_t d, TimeUnit unit)
        : dur_(time_dura(d, unit)), tp_(stdnow()-dur_) {}

    template <typename T> TTimeout(std::time_t d)
        : dur_(time_dura<T>(d)), tp_(stdnow()-dur_) {}

    TTimeout& operator=(StdClkDur dur) {
        dur_ = dur;
        tp_  = stdnow();
        return *this;
    }

    bool expires() noexcept { return stdnow()-tp_ >= dur_; }
    void reset()   noexcept { tp_ = stdnow(); }

    TTimeout(const TTimeout&) = default;
    TTimeout& operator=(const TTimeout&) = default;
    TTimeout() = default;
    ~TTimeout() = default;
};

using TimeoutManager = std::map<std::string, TTimeout>;
//------------------------------------------------------------------------------------------------

} // namespace cppwheels
