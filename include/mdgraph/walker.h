// mdgraph — Local-First Markdown Knowledge Graph Engine
// Copyright (c) 2026 mdgraph contributors — MIT License
//
// File walker: recursive discovery of Markdown files.

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace mdgraph {

/// Recursively walk `root` and return all .md file paths (relative to root).
/// Directories matching any pattern in `ignore_dirs` are skipped.
/// Default ignore list: .obsidian, .git, .trash, .mdgraph, node_modules
std::vector<std::filesystem::path> walk_vault(
    const std::filesystem::path& root,
    const std::vector<std::string>& ignore_dirs = {
        ".obsidian", ".git", ".trash", ".mdgraph", "node_modules"
    }
);

} // namespace mdgraph
