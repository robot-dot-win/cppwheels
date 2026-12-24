//  Zero-copy structural MIME parser (RFC 5322 / RFC 2045 / RFC 2046).
//
//  Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
//  SPDX-License-Identifier: MIT
//------------------------------------------------------------------------

#include <cppwheels/mimenodes.hpp>

namespace cppwheels {

namespace {

// Trims horizontal whitespace (SP/HTAB) from one edge of a line slice.
constexpr std::string_view trim_trailing_hws(std::string_view sv) noexcept {
    std::size_t end = sv.size();
    while (end > 0 && (sv[end - 1] == ' ' || sv[end - 1] == '\t')) {
        --end;
    }
    return sv.substr(0, end);
}

constexpr std::string_view trim_leading_hws(std::string_view sv) noexcept {
    std::size_t begin = 0;
    while (begin < sv.size() && (sv[begin] == ' ' || sv[begin] == '\t')) {
        ++begin;
    }
    return sv.substr(begin);
}

} // namespace

//------------------------------------------------------------------------
mimenodes mimenodes::parse(std::string_view src, options opts) {
    mimenodes doc;
    // Heuristic reserve to eliminate initial reallocations for typical messages.
    doc.nodes_.reserve(4);
    doc.headers_.reserve(16);
    doc.parse_node(src, npos, 0, opts);
    return doc;
}

//------------------------------------------------------------------------
std::uint32_t mimenodes::parse_node(std::string_view src, std::uint32_t parent_idx,
                                    std::uint32_t depth, const options& opts) {
    if (nodes_.size() >= opts.max_nodes) {
        set_error(error_code::max_nodes_exceeded);
        return npos;
    }

    const auto node_idx = static_cast<std::uint32_t>(nodes_.size());
    nodes_.push_back(node_data{});
    nodes_[node_idx].raw = src;
    nodes_[node_idx].parent = parent_idx;
    nodes_[node_idx].depth = depth;

    if (parent_idx != npos) {
        auto& parent = nodes_[parent_idx];
        if (parent.first_child == npos) {
            parent.first_child = node_idx;
        } else {
            nodes_[parent.last_child].next_sibling = node_idx;
        }
        parent.last_child = node_idx;
        ++parent.child_count;
    }

    parse_headers(node_idx, src);

    const node_view view(this, node_idx);
    if (view.is_multipart()) {
        if (depth >= opts.max_depth) {
            set_error(error_code::max_depth_exceeded);
        } else {
            parse_multipart(node_idx, depth, opts);
        }
    } else if (opts.parse_rfc822 && view.is_rfc822()) {
        if (depth >= opts.max_depth) {
            set_error(error_code::max_depth_exceeded);
        } else {
            const std::string_view embedded = nodes_[node_idx].body;
            parse_node(embedded, node_idx, depth + 1, opts);
        }
    }

    return node_idx;
}

//------------------------------------------------------------------------
void mimenodes::parse_headers(std::uint32_t node_idx, std::string_view src) {
    const auto header_begin = static_cast<std::uint32_t>(headers_.size());
    std::uint32_t header_count = 0;

    const std::size_t n = src.size();
    std::size_t pos = 0;
    std::size_t raw_headers_end = n;
    std::size_t body_start = n;

    while (pos < n) {
        const std::size_t lf = src.find('\n', pos);
        const std::size_t line_end = (lf == std::string_view::npos) ? n : lf;
        const std::size_t next_pos = (lf == std::string_view::npos) ? n : lf + 1;

        std::size_t content_end = line_end;
        if (content_end > pos && src[content_end - 1] == '\r') {
            --content_end;
        }

        const std::string_view line = src.substr(pos, content_end - pos);

        // Blank line terminates the header block.
        if (line.empty()) {
            raw_headers_end = pos;
            body_start = next_pos;
            break;
        }

        // Folded continuation line (starts with SP or HTAB).
        if (is_hws(line[0])) {
            if (header_count > 0) {
                if (const std::string_view trimmed = trim_trailing_hws(trim_leading_hws(line));
                    !trimmed.empty()) {
                    auto& prev = headers_.back();
                    if (prev.value.empty()) {
                        prev.value = trimmed;
                    } else {
                        // Both slices point into the same source buffer and the
                        // continuation lies after the previous value, so extending
                        // the view to the continuation's physical end keeps the
                        // intervening CRLF and indentation verbatim.
                        prev.value = std::string_view(
                            prev.value.data(),
                            static_cast<std::size_t>(trimmed.data() + trimmed.size() -
                                                     prev.value.data()));
                    }
                }
            }
            // Orphan continuation lines before the first header are ignored.
        } else if (const std::size_t colon = line.find(':'); colon != std::string_view::npos) {
            const std::string_view name = trim_trailing_hws(line.substr(0, colon));
            const std::string_view value = trim_trailing_hws(trim_leading_hws(line.substr(colon + 1)));
            if (!name.empty()) {
                headers_.push_back(header_field{name, value});
                ++header_count;
            }
        }
        // Malformed lines without ':' are silently skipped for tolerance.

        pos = next_pos;
    }

    auto& node = nodes_[node_idx];
    node.raw_headers = src.substr(0, raw_headers_end);
    node.body = src.substr(body_start);
    node.header_begin = header_begin;
    node.header_count = header_count;
}

//------------------------------------------------------------------------
void mimenodes::parse_multipart(std::uint32_t node_idx, std::uint32_t depth, const options& opts) {
    // Copy string_views locally; never hold references into nodes_ across recursive parse_node calls.
    const std::string_view body = nodes_[node_idx].body;
    const std::string_view ct_raw = node_view(this, node_idx).header_or("Content-Type");
    const auto boundary_opt = find_param(ct_raw, "boundary");

    if (!boundary_opt || boundary_opt->empty()) {
        set_error(error_code::missing_boundary);
        return;
    }

    const std::string_view boundary = *boundary_opt;
    const std::size_t n = body.size();
    std::size_t search_pos = 0;
    std::size_t part_start = 0;
    bool found_first = false;
    bool found_close = false;

    while (search_pos < n) {
        const std::size_t bpos = body.find(boundary, search_pos);
        if (bpos == std::string_view::npos) {
            break;
        }

        // Must be preceded by "--".
        if (bpos < 2 || body[bpos - 1] != '-' || body[bpos - 2] != '-') {
            search_pos = bpos + 1;
            continue;
        }

        const std::size_t dash_pos = bpos - 2;

        // Must sit at start of body or immediately after a newline (RFC 2046 section 5.1.1).
        if (dash_pos > 0 && body[dash_pos - 1] != '\n') {
            search_pos = bpos + 1;
            continue;
        }

        std::size_t after = bpos + boundary.size();
        bool is_close = false;
        if (after + 1 < n && body[after] == '-' && body[after + 1] == '-') {
            is_close = true;
            after += 2;
        }

        // Skip optional transport-padding whitespace.
        while (after < n && is_hws(body[after])) {
            ++after;
        }

        std::size_t next_line = after;
        if (after == n) {
            next_line = n;
        } else if (body[after] == '\n') {
            next_line = after + 1;
        } else if (body[after] == '\r' && after + 1 < n && body[after + 1] == '\n') {
            next_line = after + 2;
        } else {
            // Trailing non-whitespace (e.g. "--boundary2"): not a valid delimiter.
            search_pos = bpos + 1;
            continue;
        }

        // Per RFC 2046, the single CRLF (or LF) preceding "--boundary" belongs to the delimiter.
        std::size_t content_end = dash_pos;
        if (content_end > part_start && body[content_end - 1] == '\n') {
            --content_end;
            if (content_end > part_start && body[content_end - 1] == '\r') {
                --content_end;
            }
        }

        if (!found_first) {
            nodes_[node_idx].preamble = body.substr(0, content_end);
            found_first = true;
        } else {
            parse_node(body.substr(part_start, content_end - part_start), node_idx, depth + 1, opts);
        }

        if (is_close) {
            nodes_[node_idx].epilogue = body.substr(next_line);
            found_close = true;
            break;
        }

        part_start = next_line;
        search_pos = next_line;
    }

    if (!found_first) {
        nodes_[node_idx].preamble = body;
        set_error(error_code::unterminated_multipart);
    } else if (!found_close) {
        set_error(error_code::unterminated_multipart);
        if (part_start < n) {
            parse_node(body.substr(part_start), node_idx, depth + 1, opts);
        }
    }
}

} // namespace cppwheels
