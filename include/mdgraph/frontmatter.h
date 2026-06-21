// mdgraph — Local-First Markdown Knowledge Graph Engine
// Copyright (c) 2026 mdgraph contributors — MIT License
//
// Frontmatter parser: extracts YAML-like metadata from the top of a Markdown file.

#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace mdgraph {

/// Result of frontmatter parsing.
/// Keys map to one or more string values.
/// For `key: value` → single-element vector.
/// For `key: [a, b, c]` → multi-element vector.
using Frontmatter = std::unordered_map<std::string, std::vector<std::string>>;

/// Parse the frontmatter block from Markdown content.
/// Expects `---` delimiters at the very start of the content.
/// Returns the parsed key-value pairs and the byte offset where the body begins
/// (i.e., after the closing `---` line).
///
/// If no valid frontmatter is found, returns an empty map and body_start = 0.
struct FrontmatterResult {
    Frontmatter data;
    size_t      body_start = 0;  // byte offset into `content` where body begins
};

FrontmatterResult parse_frontmatter(std::string_view content);

} // namespace mdgraph
