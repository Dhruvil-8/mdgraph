// mdgraph — frontmatter.cpp
// Module 2b: Hand-rolled frontmatter parser for restricted YAML subset.
// Supports: `key: value` (scalar) and `key: [a, b, c]` (flow sequence).

#include "mdgraph/frontmatter.h"

#include <algorithm>
#include <cctype>

namespace mdgraph {
namespace {

// Trim leading and trailing whitespace from a string_view.
std::string_view trim(std::string_view sv) {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front())))
        sv.remove_prefix(1);
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back())))
        sv.remove_suffix(1);
    return sv;
}

// Remove surrounding quotes (single or double) if present.
std::string_view unquote(std::string_view sv) {
    if (sv.size() >= 2) {
        if ((sv.front() == '"'  && sv.back() == '"') ||
            (sv.front() == '\'' && sv.back() == '\'')) {
            sv.remove_prefix(1);
            sv.remove_suffix(1);
        }
    }
    return sv;
}

// Find the next line boundary, return (line, rest).
std::pair<std::string_view, std::string_view> next_line(std::string_view sv) {
    auto pos = sv.find('\n');
    if (pos == std::string_view::npos)
        return {sv, {}};
    return {sv.substr(0, pos), sv.substr(pos + 1)};
}

// Parse a flow sequence: [a, b, c] → vector of trimmed strings.
std::vector<std::string> parse_flow_sequence(std::string_view sv) {
    std::vector<std::string> result;

    sv = trim(sv);
    if (sv.empty() || sv.front() != '[' || sv.back() != ']')
        return result;

    sv.remove_prefix(1); // '['
    sv.remove_suffix(1); // ']'

    while (!sv.empty()) {
        auto comma = sv.find(',');
        std::string_view item;
        if (comma == std::string_view::npos) {
            item = sv;
            sv = {};
        } else {
            item = sv.substr(0, comma);
            sv = sv.substr(comma + 1);
        }
        item = trim(item);
        item = unquote(item);
        if (!item.empty()) {
            result.emplace_back(item);
        }
    }

    return result;
}

} // anonymous namespace

FrontmatterResult parse_frontmatter(std::string_view content) {
    FrontmatterResult result;

    // Must start with ---
    auto [first_line, rest] = next_line(content);
    first_line = trim(first_line);
    if (first_line != "---") {
        result.body_start = 0;
        return result;
    }

    std::string_view body = rest;
    bool found_close = false;

    while (!body.empty()) {
        auto [line, remaining] = next_line(body);
        std::string_view trimmed = trim(line);

        // Closing delimiter
        if (trimmed == "---" || trimmed == "...") {
            result.body_start = static_cast<size_t>(remaining.data() - content.data());
            found_close = true;
            break;
        }

        // Skip empty lines and comments
        if (trimmed.empty() || trimmed.front() == '#') {
            body = remaining;
            continue;
        }

        // Parse key: value
        auto colon = trimmed.find(':');
        if (colon != std::string_view::npos) {
            std::string_view key = trim(trimmed.substr(0, colon));
            std::string_view val = trim(trimmed.substr(colon + 1));

            if (!key.empty()) {
                std::string key_str(key);

                if (!val.empty() && val.front() == '[') {
                    // Flow sequence: key: [a, b, c]
                    result.data[key_str] = parse_flow_sequence(val);
                } else {
                    // Scalar: key: value
                    val = unquote(val);
                    if (!val.empty()) {
                        result.data[key_str].emplace_back(val);
                    }
                }
            }
        }

        body = remaining;
    }

    // If no closing delimiter found, treat as no frontmatter
    if (!found_close) {
        result.data.clear();
        result.body_start = 0;
    }

    return result;
}

} // namespace mdgraph
