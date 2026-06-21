// mdgraph — Local-First Markdown Knowledge Graph Engine
// Copyright (c) 2026 mdgraph contributors — MIT License
//
// LMDB persistence: save and load the graph to/from disk.

#pragma once

#include "mdgraph/graph.h"

#include <filesystem>
#include <memory>

namespace mdgraph {

// ---------------------------------------------------------------------------
// Storage — LMDB-backed persistence layer
// ---------------------------------------------------------------------------

class Storage {
public:
    /// Open (or create) the LMDB environment at the given directory.
    /// The directory will be created if it does not exist.
    explicit Storage(const std::filesystem::path& db_dir);
    ~Storage();

    // Non-copyable, movable.
    Storage(const Storage&) = delete;
    Storage& operator=(const Storage&) = delete;
    Storage(Storage&&) noexcept;
    Storage& operator=(Storage&&) noexcept;

    /// Persist the entire graph to disk.
    void persist(const CsrGraph& graph);

    /// Load the graph from disk.
    /// Returns an empty graph if the database is empty.
    CsrGraph load();

    /// Check if a note's content hash matches what's stored.
    /// Used to skip re-parsing unchanged files.
    [[nodiscard]] bool is_unchanged(const std::string& path, uint64_t content_hash) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace mdgraph
