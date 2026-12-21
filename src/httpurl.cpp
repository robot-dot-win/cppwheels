//  Manipulate HTTP URL strings.
//
//  Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#include <limits>
#include <cppwheels/httpurl.hpp>

namespace cppwheels {

//------------------------------------------------------------------------
void THttpUrl::set(std::string_view url)
{
    // Reset every field.
    scheme = HttpSchm::NA;
    user.clear(); password.clear(); server.clear(); port = 0;
    basepath.clear(); docname.clear(); squery.clear(); frag.clear();

    if (url.empty()) return;

    // Extract and strip the fragment.
    std::tie(url, frag) = splitpairsv(url, '#', false);

    // Extract and strip the query.
    {
        std::string_view qr;
        std::tie(url, qr) = splitpairsv(url, '?', false);
        squery = std::string(qr);
    }

    // Extract the scheme and the authority.
    if (const std::size_t f = url.find("://"); f != std::string_view::npos) {
        const auto schm = lcases(url.substr(0, f));
        if (schm == "https") {
            scheme = HttpSchm::https;
            port = 443;        // default port; kept if no port is parsed
        } else {
            scheme = HttpSchm::http;
            port = 80;
        }
        url = url.substr(f + 3);   // skip "://"

        // Strip the authority.
        std::string_view auth;
        if (const std::size_t ff = url.find('/'); ff != std::string_view::npos) {
            auth = url.substr(0, ff);
            url  = url.substr(ff);
        } else {
            auth = url;
            url = "/";
        }

        // Parse the authority: [user[:password]@]server[:port].
        if (const std::size_t at_pos = auth.rfind('@'); at_pos != std::string_view::npos) {
            const std::string_view u_p = auth.substr(0, at_pos);
            const auto [u, p] = splitpairsv(u_p, ':', false);
            user = std::string(u);
            password = std::string(p);

            auth = auth.substr(at_pos + 1);
        }

        // Parse server[:port]; note that the server may be an IPv6 literal.
        const std::size_t colon_pos = auth.rfind(':');
        const std::size_t bracket_pos = auth.rfind(']');
        // ':' is a port separator only when it is present and located after ']'
        // (or when no ']' exists at all).
        if (colon_pos != std::string_view::npos &&
            (bracket_pos == std::string_view::npos || colon_pos > bracket_pos))
        {
            server = std::string(auth.substr(0, colon_pos));
            port = str2int<std::uint16_t>(
                auth.substr(colon_pos + 1),
                std::uint16_t{1},
                std::numeric_limits<std::uint16_t>::max()
            ).value_or(scheme == HttpSchm::http ? 80 : 443);
        } else {
            // No port; the whole authority is the server.
            server = std::string(auth);
        }

        // Strip the enclosing brackets of an IPv6 literal.
        if (server.size() >= 2 && server.front() == '[' && server.back() == ']') {
            server.pop_back();
            server.erase(0, 1);
        }

        // Lowercase the server name.
        lcaserf(server);
    }

    // Split the path into base path and document name.
    // For a valid absolute URL with an empty path, force the default "/".
    if (scheme != HttpSchm::NA && url.empty()) url = "/";

    if (const std::size_t slash_pos = url.rfind('/'); slash_pos != std::string_view::npos) {
        basepath = std::string(url.substr(0, slash_pos + 1));
        docname  = std::string(url.substr(slash_pos + 1));
    } else {
        // Relative URL; parsing starts at the document name.
        basepath = {};
        docname = std::string(url);
    }
}

//------------------------------------------------------------------------

} // namespace cppwheels
