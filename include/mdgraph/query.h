// mdgraph — Local-First Markdown Knowledge Graph Engine
// Copyright (c) 2026 mdgraph contributors — MIT License
//
// Query engine: composable, chainable filters over the in-memory graph.

#pragma once

#include "mdgraph/graph.h"

#include <chrono>
#include <functional>
#include <string>
#include <vector>

namespace mdgraph {

// ---------------------------------------------------------------------------
// Query — fluent builder for graph queries
// ---------------------------------------------------------------------------

class Query {
public:
    explicit Query(const CsrGraph& graph);

    /// Filter to notes that are linked FROM the given note (forward neighbors).
    Query& linked_from(const std::string& note_path);

    /// Filter to notes that link TO the given note (backlinks).
    Query& linked_to(const std::string& note_path);

    /// Filter to notes with the given tag.
    Query& with_tag(const std::string& tag);

    /// Filter to notes WITHOUT the given tag.
    Query& without_tag(const std::string& tag);

    /// Filter to notes modified within the given time window (from now).
    Query& modified_within(std::chrono::seconds window);

    /// Filter to notes modified before the given timestamp.
    Query& modified_before(Timestamp ts);

    /// Filter to notes whose title contains the given substring (case-insensitive).
    Query& title_contains(const std::string& substr);

    /// Filter to only phantom (unresolved link) nodes.
    Query& only_phantoms();

    /// Filter to only real (non-phantom) nodes.
    Query& only_real();

    /// Execute the query. Returns NoteIds matching ALL applied filters (AND-combination).
    [[nodiscard]] std::vector<NoteId> execute() const;

    /// Execute and return pointers to matching Note structs (convenience).
    [[nodiscard]] std::vector<const Note*> execute_notes() const;

private:
    const CsrGraph& graph_;
    std::vector<std::function<bool(const Note&, NoteId)>> filters_;
    std::vector<NoteId> seed_set_;  // if non-empty, query starts from this set
    bool has_seed_ = false;
};

} // namespace mdgraph
