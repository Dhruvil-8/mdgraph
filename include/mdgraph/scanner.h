// mdgraph — Local-First Markdown Knowledge Graph Engine
// Copyright (c) 2026 mdgraph contributors — MIT License
//
// Scanner: hand-written lexical scanner for [[wikilinks]] and #tags.

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace mdgraph {

/// Result of scanning a Markdown body for wikilinks and tags.
struct ScanResult {
    /// Raw wikilink targets. For [[Target|Alias]], only "Target" is stored.
    std::vector<std::string> links;

    /// Tag names without the leading '#'. Includes nested/tags.
    std::vector<std::string> tags;
};

/// Scan `body` for [[wikilinks]] and #tags.
/// - Wikilinks inside code blocks (``` or ````) and inline code (`) are ignored.
/// - Tags inside code blocks and inline code are ignored.
/// - For aliased links [[Target|Display]], only "Target" is extracted.
/// - Tags must start after whitespace or at start of line (not inside words).
///
/// @param body  The Markdown body text (after frontmatter has been stripped).
ScanResult scan_links_and_tags(std::string_view body);

} // namespace mdgraph
