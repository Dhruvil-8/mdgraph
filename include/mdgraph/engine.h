// mdgraph — Local-First Markdown Knowledge Graph Engine
// Copyright (c) 2026 mdgraph contributors — MIT License
//
// Engine: top-level orchestrator tying all modules together.

#pragma once

#include "mdgraph/graph.h"
#include "mdgraph/query.h"
#include "mdgraph/storage.h"
#include "mdgraph/watcher.h"

#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>

namespace mdgraph {

// ---------------------------------------------------------------------------
// Engine — the public entry point for the library
// ---------------------------------------------------------------------------

class Engine {
public:
    /// Construct an engine for the given vault root.
    /// @param vault_root   The directory containing Markdown files.
    /// @param db_dir       Where to store LMDB data (default: vault_root/.mdgraph).
    explicit Engine(const std::filesystem::path& vault_root,
                    const std::filesystem::path& db_dir = {});
    ~Engine();

    // Non-copyable.
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    /// Full index: walk, parse, build graph, persist to LMDB.
    void index();

    /// Start watching for file changes and incrementally updating the graph.
    /// Blocks the calling thread.  Call stop_watching() from another thread.
    void watch();

    /// Stop the watcher (safe from any thread).
    void stop_watching();

    /// Create a query against the current graph snapshot (thread-safe, lock-free read).
    [[nodiscard]] Query query() const;

    /// Get a read-only snapshot of the current graph.
    [[nodiscard]] std::shared_ptr<const CsrGraph> graph_snapshot() const;

    /// Get vault statistics.
    struct Stats {
        size_t total_notes    = 0;
        size_t real_notes     = 0;
        size_t phantom_notes  = 0;
        size_t total_links    = 0;
        size_t unique_tags    = 0;
    };
    [[nodiscard]] Stats stats() const;

private:
    std::filesystem::path                vault_root_;
    std::unique_ptr<Storage>             storage_;
    std::shared_ptr<const CsrGraph>      graph_;       // RCU: atomically swapped
    mutable std::mutex                   swap_mutex_;   // only for writers
    std::unique_ptr<IFileWatcher>        watcher_;
    std::atomic<bool>                    watching_{false};

    void rebuild_graph(std::vector<ParsedNote> notes);
};

} // namespace mdgraph
