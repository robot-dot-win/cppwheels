//  Manipulate HTTP URL strings.
//
//  Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#pragma once

#include "strext.hpp"
#include "httptools.hpp"

namespace cppwheels {

//------------------------------------------------------------------------
// Example:
// https://User:Pw@Example.COM:8443/a%20b/%E6%96%87%E4%BB%B6/page.php?name=%E4%BD%A0%E5%A5%BD&flag&r=%2F#frag
// {scheme}://{user}:{password}@{server}[:{port}]{basepath}{docname}?{query}#{frag}
//
enum class HttpSchm { NA, http, https };    // NA: no "://", parsing starts at the path

class THttpUrl {
public:
    HttpSchm scheme{HttpSchm::NA};
    std::string user;
    std::string password;
    std::string server;     // for IPv6, the enclosing '[' and ']' are stripped
    std::uint16_t port{0};
    std::string basepath;
    std::string docname;
    std::string squery;
    std::string frag;

    void set(std::string_view url);     // without "://", parsing starts at the path

    THttpUrl(std::string_view url) { set(url); }

    THttpUrl& operator=(std::string_view url) { this->set(url); return *this; }

    THttpUrl(const THttpUrl&) = default;
    THttpUrl& operator=(const THttpUrl&) = default;
    THttpUrl(THttpUrl&&) noexcept = default;
    THttpUrl& operator=(THttpUrl&&) noexcept = default;

    //-------------------------------------------------------------------
    // Everything before the document name.
    std::string baseurl() const
    {
        if (scheme == HttpSchm::NA) return basepath;

        // Check whether the default port should be hidden.
        const bool is_def_port =
            (scheme == HttpSchm::http && port == 80) ||
            (scheme == HttpSchm::https && port == 443) ||
            (port == 0);

        const std::string_view schm_sv =
            (scheme == HttpSchm::https) ? std::string_view{"https"} : std::string_view{"http"};
        const std::string t_server =
            (server.find(':') == std::string::npos) ?
                server : (std::string{"["} + server + "]");

#ifdef __cpp_lib_format
        std::string auth = user;
        if (!password.empty()) auth += ":" + password;
        if (!auth.empty()) auth += "@";

        const std::string port_str {is_def_port? "" : std::format(":{}", port)};
        return std::format("{}://{}{}{}{}", schm_sv, auth, t_server, port_str, basepath);
#else
        std::string res;
        res.reserve(32 + user.length() + password.length() +
                    t_server.length() + basepath.length());

        res.append(schm_sv).append("://");
        if (!user.empty() || !password.empty()) {
            res.append(user);
            if (!password.empty()) {
                res.push_back(':');
                res.append(password);
            }
            res.push_back('@');
        }
        res.append(t_server);

        if (!is_def_port) {
            char buf[16];
            const int n = std::snprintf(buf, sizeof(buf), ":%u", port);
            if (n > 0) res.append(buf, static_cast<std::size_t>(n));
        }
        res.append(basepath);

        return res;
#endif
    }

    //-------------------------------------------------------------------
    std::string fullurl() const
    {
        std::string res = baseurl();

#ifdef __cpp_lib_format
        const std::string qs = squery.empty() ? "" : std::format("?{}", squery);
        const std::string fs = frag.empty() ? "" : std::format("#{}", frag);
        return std::format("{}{}{}{}", res, docname, qs, fs);
#else
        res.reserve(res.length() + docname.length() +
                    squery.length() + frag.length() + 2);

        res.append(docname);
        if (!squery.empty()) {
            res.push_back('?');
            res.append(squery);
        }
        if (!frag.empty()) {
            res.push_back('#');
            res.append(frag);
        }
        return res;
#endif
    }

    //-------------------------------------------------------------------
    // Duplicate keys are permitted by the standard but rejected here.
    TStrMap query(bool decode) const
    {
        TStrMap res;
        for (const auto& kv : splitsv(squery, '&', split_option::noempty)) {
            auto [k, v] = splitpairsv(kv, '=', false);
            if (decode) res[urldecode(k)]   = urldecode(v);
            else        res[std::string(k)] = std::string(v);
        }

        return res;
    }
};

//------------------------------------------------------------------------

} // namespace cppwheels
