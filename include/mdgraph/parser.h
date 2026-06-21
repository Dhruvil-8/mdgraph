// mdgraph — Local-First Markdown Knowledge Graph Engine
// Copyright (c) 2026 mdgraph contributors — MIT License
//
// Markdown parser: orchestrates MD4C, frontmatter, and scanner to produce a ParsedNote.

#pragma once

#include "mdgraph/types.h"

#include <filesystem>
#include <string_view>

namespace mdgraph {

/// Parse a single Markdown file and extract all structured metadata.
///
/// @param path     Relative path from vault root (stored in the ParsedNote).
/// @param content  Raw file bytes.
/// @param mtime    File modification time (unix seconds).
/// @return         A ParsedNote with title, tags, links, and content hash.
ParsedNote parse_note(const std::filesystem::path& path,
                      std::string_view content,
                      Timestamp mtime);

} // namespace mdgraph
