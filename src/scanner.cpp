// mdgraph — scanner.cpp
// Module 2c: Hand-written lexical scanner for [[wikilinks]] and #tags.
// Uses a state machine to skip code blocks and inline code.

#include "mdgraph/scanner.h"

#include <algorithm>
#include <cctype>

namespace mdgraph {
namespace {

// Check if character is valid in a tag name: alphanumeric, -, _, /
bool is_tag_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) ||
           c == '-' || c == '_' || c == '/';
}

// Check if character can precede a tag (whitespace or start-of-line sentinel)
bool is_tag_boundary(char c) {
    return std::isspace(static_cast<unsigned char>(c)) ||
           c == '(' || c == '[' || c == '{' || c == ',';
}

} // anonymous namespace

ScanResult scan_links_and_tags(std::string_view body) {
    ScanResult result;

    const size_t len = body.size();
    size_t i = 0;

    // State for code block tracking
    bool in_fenced_block = false;
    int  fence_tick_count = 0;       // number of backticks/tildes in the fence
    char fence_char = 0;             // '`' or '~'

    while (i < len) {
        // ----- Check for fenced code block delimiters -----
        if ((body[i] == '`' || body[i] == '~') &&
            (i == 0 || body[i - 1] == '\n'))
        {
            char fc = body[i];
            size_t tick_start = i;
            size_t tick_count = 0;
            while (i < len && body[i] == fc) { ++tick_count; ++i; }

            if (tick_count >= 3) {
                if (!in_fenced_block) {
                    // Opening fence
                    in_fenced_block = true;
                    fence_char = fc;
                    fence_tick_count = static_cast<int>(tick_count);
                    // Skip to end of line (fence info string)
                    while (i < len && body[i] != '\n') ++i;
                    if (i < len) ++i;
                    continue;
                } else if (fc == fence_char &&
                           static_cast<int>(tick_count) >= fence_tick_count) {
                    // Closing fence
                    in_fenced_block = false;
                    // Skip to end of line
                    while (i < len && body[i] != '\n') ++i;
                    if (i < len) ++i;
                    continue;
                }
            }
            // Not a fence, backtrack to process characters normally
            i = tick_start;
        }

        // If inside a fenced code block, skip everything
        if (in_fenced_block) {
            while (i < len && body[i] != '\n') ++i;
            if (i < len) ++i;
            continue;
        }

        // ----- Inline code (backtick) -----
        if (body[i] == '`') {
            // Count opening backticks
            size_t open_count = 0;
            while (i < len && body[i] == '`') { ++open_count; ++i; }
            // Skip until matching closing backticks
            while (i < len) {
                if (body[i] == '`') {
                    size_t close_count = 0;
                    while (i < len && body[i] == '`') { ++close_count; ++i; }
                    if (close_count == open_count) break;
                } else {
                    ++i;
                }
            }
            continue;
        }

        // ----- Wikilinks: [[ -----
        if (i + 1 < len && body[i] == '[' && body[i + 1] == '[') {
            i += 2;
            size_t link_start = i;
            bool found_close = false;

            while (i + 1 < len) {
                if (body[i] == ']' && body[i + 1] == ']') {
                    found_close = true;
                    break;
                }
                if (body[i] == '\n') break; // wikilinks don't span lines
                ++i;
            }

            if (found_close) {
                std::string_view link_content = body.substr(link_start, i - link_start);

                // Handle aliases: [[Target|Alias]] → extract "Target"
                auto pipe = link_content.find('|');
                if (pipe != std::string_view::npos) {
                    link_content = link_content.substr(0, pipe);
                }

                // Handle headings: [[Target#heading]] → extract "Target"
                auto hash = link_content.find('#');
                if (hash != std::string_view::npos) {
                    link_content = link_content.substr(0, hash);
                }

                // Trim whitespace
                while (!link_content.empty() &&
                       std::isspace(static_cast<unsigned char>(link_content.front())))
                    link_content.remove_prefix(1);
                while (!link_content.empty() &&
                       std::isspace(static_cast<unsigned char>(link_content.back())))
                    link_content.remove_suffix(1);

                if (!link_content.empty()) {
                    result.links.emplace_back(link_content);
                }

                i += 2; // skip ]]
                continue;
            } else {
                // Malformed, skip
                i = link_start;
            }
        }

        // ----- Tags: # -----
        if (body[i] == '#') {
            // Tag must be at start of text or after a boundary character
            bool at_boundary = (i == 0) || is_tag_boundary(body[i - 1]);

            if (at_boundary) {
                size_t tag_start = i + 1;
                size_t j = tag_start;

                // Tag must start with a letter
                if (j < len && std::isalpha(static_cast<unsigned char>(body[j]))) {
                    while (j < len && is_tag_char(body[j])) ++j;

                    // Tag must be at least 1 char after #
                    if (j > tag_start) {
                        // Don't end with / or -
                        size_t tag_end = j;
                        while (tag_end > tag_start &&
                               (body[tag_end - 1] == '/' || body[tag_end - 1] == '-')) {
                            --tag_end;
                        }

                        if (tag_end > tag_start) {
                            std::string tag(body.substr(tag_start, tag_end - tag_start));
                            result.tags.push_back(std::move(tag));
                        }
                        i = j;
                        continue;
                    }
                }
            }
        }

        ++i;
    }

    // Deduplicate
    std::sort(result.links.begin(), result.links.end());
    result.links.erase(std::unique(result.links.begin(), result.links.end()),
                       result.links.end());

    std::sort(result.tags.begin(), result.tags.end());
    result.tags.erase(std::unique(result.tags.begin(), result.tags.end()),
                      result.tags.end());

    return result;
}

} // namespace mdgraph
