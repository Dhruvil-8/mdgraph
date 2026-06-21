// mdgraph — graph.cpp
// Module 3: CSR graph construction and indexing.

#include "mdgraph/graph.h"

#include <algorithm>
#include <cctype>
#include <numeric>

namespace mdgraph {
namespace {

// Case-insensitive string for path matching.
std::string to_lower(std::string_view sv) {
    std::string s(sv);
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return s;
}

// Extract stem from a path (filename without extension), lowercased.
std::string lower_stem(const std::string& path) {
    auto pos = path.rfind('/');
    std::string filename = (pos != std::string::npos) ? path.substr(pos + 1) : path;
    auto dot = filename.rfind('.');
    if (dot != std::string::npos) filename = filename.substr(0, dot);
    return to_lower(filename);
}

} // anonymous namespace

// ---------------------------------------------------------------------------
// CsrGraph accessors
// ---------------------------------------------------------------------------

size_t CsrGraph::real_note_count() const {
    size_t count = 0;
    for (const auto& n : notes) {
        if (!n.is_phantom) ++count;
    }
    return count;
}

const NoteId* CsrGraph::out_begin(NoteId id) const {
    if (id >= notes.size() || offsets_out.empty()) return nullptr;
    return edges_out.data() + offsets_out[id];
}

const NoteId* CsrGraph::out_end(NoteId id) const {
    if (id >= notes.size() || offsets_out.empty()) return nullptr;
    return edges_out.data() + offsets_out[id + 1];
}

const NoteId* CsrGraph::in_begin(NoteId id) const {
    if (id >= notes.size() || offsets_in.empty()) return nullptr;
    return edges_in.data() + offsets_in[id];
}

const NoteId* CsrGraph::in_end(NoteId id) const {
    if (id >= notes.size() || offsets_in.empty()) return nullptr;
    return edges_in.data() + offsets_in[id + 1];
}

NoteId CsrGraph::resolve(const std::string& target) const {
    // Try exact path match first
    auto it = path_index.find(to_lower(target));
    if (it != path_index.end()) return it->second;

    // Try with .md extension
    auto with_md = to_lower(target) + ".md";
    it = path_index.find(with_md);
    if (it != path_index.end()) return it->second;

    return INVALID_NOTE_ID;
}

// ---------------------------------------------------------------------------
// rebuild_indexes
// ---------------------------------------------------------------------------

void rebuild_indexes(CsrGraph& g) {
    g.path_index.clear();
    g.tag_index.clear();

    for (size_t i = 0; i < g.notes.size(); ++i) {
        const auto& note = g.notes[i];
        NoteId id = static_cast<NoteId>(i);

        // Index by full lowercase path
        if (!note.path.empty()) {
            g.path_index[to_lower(note.path)] = id;
        }

        // Also index by stem (filename without extension)
        if (!note.path.empty()) {
            std::string stem = lower_stem(note.path);
            // Only add stem index if it doesn't conflict (shortest path wins)
            auto it = g.path_index.find(stem);
            if (it == g.path_index.end()) {
                g.path_index[stem] = id;
            } else {
                // Shortest path wins
                if (note.path.size() < g.notes[it->second].path.size()) {
                    it->second = id;
                }
            }
        }

        // Also index by lowercase title
        if (!note.title.empty()) {
            std::string lt = to_lower(note.title);
            auto it = g.path_index.find(lt);
            if (it == g.path_index.end()) {
                g.path_index[lt] = id;
            }
        }

        // Tag index
        for (const auto& tag : note.tags) {
            g.tag_index[to_lower(tag)].push_back(id);
        }
    }

    // Sort tag index vectors for fast intersection
    for (auto& [_, ids] : g.tag_index) {
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    }
}

// ---------------------------------------------------------------------------
// build_graph
// ---------------------------------------------------------------------------

CsrGraph build_graph(const std::vector<ParsedNote>& parsed_notes) {
    CsrGraph g;

    // 1. Create real notes
    g.notes.reserve(parsed_notes.size());
    for (size_t i = 0; i < parsed_notes.size(); ++i) {
        Note note;
        note.id           = static_cast<NoteId>(i);
        note.path         = parsed_notes[i].path;
        note.title        = parsed_notes[i].title;
        note.tags         = parsed_notes[i].tags;
        note.modified_at  = parsed_notes[i].modified_at;
        note.content_hash = parsed_notes[i].content_hash;
        note.is_phantom   = false;
        g.notes.push_back(std::move(note));
    }

    // 2. Build indexes for resolution
    rebuild_indexes(g);

    // 3. Resolve links and create phantom nodes as needed
    // Collect all edges as (from, to) pairs
    std::vector<std::pair<NoteId, NoteId>> edge_pairs;
    edge_pairs.reserve(parsed_notes.size() * 5); // rough estimate

    for (size_t i = 0; i < parsed_notes.size(); ++i) {
        NoteId from_id = static_cast<NoteId>(i);

        for (const auto& target : parsed_notes[i].outbound_links) {
            NoteId to_id = g.resolve(target);

            if (to_id == INVALID_NOTE_ID) {
                // Create phantom node
                Note phantom;
                phantom.id = static_cast<NoteId>(g.notes.size());
                phantom.title = target;
                phantom.is_phantom = true;
                to_id = phantom.id;

                // Index the phantom by its title
                std::string lt = to_lower(target);
                g.path_index[lt] = to_id;

                g.notes.push_back(std::move(phantom));
            }

            edge_pairs.emplace_back(from_id, to_id);
        }
    }

    // Remove duplicate edges
    std::sort(edge_pairs.begin(), edge_pairs.end());
    edge_pairs.erase(std::unique(edge_pairs.begin(), edge_pairs.end()),
                     edge_pairs.end());

    const size_t n = g.notes.size();
    const size_t m = edge_pairs.size();

    // 4. Build forward CSR (outgoing edges)
    g.offsets_out.assign(n + 1, 0);
    g.edges_out.resize(m);

    // Count out-degree
    for (const auto& [from, to] : edge_pairs) {
        g.offsets_out[from + 1]++;
    }

    // Prefix sum
    for (size_t i = 1; i <= n; ++i) {
        g.offsets_out[i] += g.offsets_out[i - 1];
    }

    // Place edges (using a temporary copy of offsets for placement tracking)
    std::vector<uint32_t> pos = g.offsets_out;
    for (const auto& [from, to] : edge_pairs) {
        g.edges_out[pos[from]++] = to;
    }

    // 5. Build backward CSR (incoming edges / backlinks)
    g.offsets_in.assign(n + 1, 0);
    g.edges_in.resize(m);

    // Count in-degree
    for (const auto& [from, to] : edge_pairs) {
        g.offsets_in[to + 1]++;
    }

    // Prefix sum
    for (size_t i = 1; i <= n; ++i) {
        g.offsets_in[i] += g.offsets_in[i - 1];
    }

    // Place edges
    pos = g.offsets_in;
    for (const auto& [from, to] : edge_pairs) {
        g.edges_in[pos[to]++] = from;
    }

    // 6. Rebuild tag indexes (phantoms may have been added)
    // path_index is already up to date from step 3
    // Only need to rebuild tag_index
    g.tag_index.clear();
    for (size_t i = 0; i < g.notes.size(); ++i) {
        for (const auto& tag : g.notes[i].tags) {
            g.tag_index[to_lower(tag)].push_back(static_cast<NoteId>(i));
        }
    }
    for (auto& [_, ids] : g.tag_index) {
        std::sort(ids.begin(), ids.end());
    }

    return g;
}

} // namespace mdgraph
