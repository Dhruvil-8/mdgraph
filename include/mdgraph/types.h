// mdgraph — Local-First Markdown Knowledge Graph Engine
// Copyright (c) 2026 mdgraph contributors — MIT License
//
// Core type definitions shared across all modules.

#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <chrono>
#include <filesystem>

namespace mdgraph {

// ---------------------------------------------------------------------------
// Fundamental types
// ---------------------------------------------------------------------------

/// Dense index into the graph's note array. NOT a hash — this is a position.
using NoteId   = uint32_t;

/// Unix epoch seconds (file modification time).
using Timestamp = int64_t;

/// Sentinel value for an invalid / unassigned note ID.
inline constexpr NoteId INVALID_NOTE_ID = static_cast<NoteId>(-1);

// ---------------------------------------------------------------------------
// Note — a single Markdown file in the vault
// ---------------------------------------------------------------------------

struct Note {
    NoteId                   id          = INVALID_NOTE_ID;
    std::string              path;          // relative to vault root, canonical key
    std::string              title;         // from first H1, or filename stem if absent
    std::vector<std::string> tags;          // merged from frontmatter + inline #tags
    Timestamp                modified_at = 0;
    uint64_t                 content_hash = 0;  // XXH3_64bits of raw file bytes
    bool                     is_phantom  = false; // true if this note doesn't exist on disk
};

// ---------------------------------------------------------------------------
// Link — a directed edge from one note to another
// ---------------------------------------------------------------------------

struct Link {
    NoteId      from        = INVALID_NOTE_ID;
    NoteId      to          = INVALID_NOTE_ID;
    std::string raw_target;     // original [[text]] before resolution
};

// ---------------------------------------------------------------------------
// ParsedNote — intermediate output from the parser (before graph insertion)
// ---------------------------------------------------------------------------

struct ParsedNote {
    std::string              path;          // relative to vault root
    std::string              title;         // from first H1, or filename stem
    std::vector<std::string> tags;          // merged from frontmatter + inline
    Timestamp                modified_at = 0;
    uint64_t                 content_hash = 0;

    /// Raw wikilink targets extracted from the file body (un-resolved).
    /// For [[Target|Alias]], only "Target" is stored here.
    std::vector<std::string> outbound_links;
};

// ---------------------------------------------------------------------------
// FsEvent — filesystem change notification from the watcher
// ---------------------------------------------------------------------------

struct FsEvent {
    enum class Type : uint8_t {
        Created,
        Modified,
        Deleted,
        Renamed,
    };

    Type                    type = Type::Modified;
    std::filesystem::path   path;
    std::filesystem::path   old_path;   // only meaningful for Type::Renamed
};

} // namespace mdgraph
