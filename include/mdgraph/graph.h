// mdgraph — Local-First Markdown Knowledge Graph Engine
// Copyright (c) 2026 mdgraph contributors — MIT License
//
// In-memory graph: CSR (Compressed Sparse Row) layout for cache-friendly traversal.

#pragma once

#include "mdgraph/types.h"

#include <ankerl/unordered_dense.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace mdgraph {

// ---------------------------------------------------------------------------
// CsrGraph — the core in-memory data structure
// ---------------------------------------------------------------------------

struct CsrGraph {
    // Dense note storage, indexed directly by NoteId.
    std::vector<Note> notes;

    // Forward edges (outgoing links), compressed sparse row format:
    //   edges_out[ offsets_out[id] .. offsets_out[id+1] )  are the NoteIds
    //   that note `id` links TO.
    std::vector<uint32_t> offsets_out;  // size = notes.size() + 1
    std::vector<NoteId>   edges_out;   // size = total edge count

    // Backward edges (incoming links / backlinks), same CSR shape.
    std::vector<uint32_t> offsets_in;
    std::vector<NoteId>   edges_in;

    // path -> NoteId lookup (case-insensitive keys, using stem and full path).
    ankerl::unordered_dense::map<std::string, NoteId> path_index;

    // tag -> sorted list of NoteIds.
    ankerl::unordered_dense::map<std::string, std::vector<NoteId>> tag_index;

    // --- Convenience accessors ---

    /// Number of real (non-phantom) notes.
    [[nodiscard]] size_t real_note_count() const;

    /// Total notes (including phantoms).
    [[nodiscard]] size_t total_note_count() const { return notes.size(); }

    /// Get outgoing neighbor NoteIds for a given note.
    [[nodiscard]] const NoteId* out_begin(NoteId id) const;
    [[nodiscard]] const NoteId* out_end(NoteId id)   const;

    /// Get incoming neighbor NoteIds (backlinks) for a given note.
    [[nodiscard]] const NoteId* in_begin(NoteId id) const;
    [[nodiscard]] const NoteId* in_end(NoteId id)   const;

    /// Resolve a path/title to a NoteId.  Returns INVALID_NOTE_ID if not found.
    [[nodiscard]] NoteId resolve(const std::string& target) const;
};

// ---------------------------------------------------------------------------
// Graph builder
// ---------------------------------------------------------------------------

/// Build a complete CsrGraph from a batch of parsed notes.
/// Handles wikilink resolution, phantom node creation, and CSR construction.
CsrGraph build_graph(const std::vector<ParsedNote>& parsed_notes);

/// Rebuild just the secondary indexes (path_index, tag_index) on an existing graph.
void rebuild_indexes(CsrGraph& g);

} // namespace mdgraph
