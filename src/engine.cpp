// mdgraph — engine.cpp
// Module 7: Top-level orchestrator tying all modules together.

#include "mdgraph/engine.h"
#include "mdgraph/parser.h"
#include "mdgraph/walker.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>

namespace mdgraph {

Engine::Engine(const std::filesystem::path& vault_root,
               const std::filesystem::path& db_dir)
    : vault_root_(std::filesystem::canonical(vault_root))
{
    auto actual_db = db_dir.empty() ? vault_root_ / ".mdgraph" : db_dir;
    storage_ = std::make_unique<Storage>(actual_db);
    try {
        graph_ = std::make_shared<const CsrGraph>(storage_->load());
    } catch (...) {
        graph_ = std::make_shared<const CsrGraph>();
    }
}

Engine::~Engine() {
    stop_watching();
}

void Engine::index() {
    namespace fs = std::filesystem;

    // 1. Walk vault
    auto paths = walk_vault(vault_root_);

    // 2. Parse each file
    auto current = std::atomic_load(&graph_);
    std::vector<ParsedNote> notes;
    notes.reserve(paths.size());

    size_t reused_count = 0;
    size_t parsed_count = 0;

    for (const auto& rel_path : paths) {
        fs::path full = vault_root_ / rel_path;
        if (!fs::exists(full)) continue;

        // Get modification time
        std::error_code ec;
        auto mtime_fs = fs::last_write_time(full, ec);
        if (ec) continue;

        auto sctp = std::chrono::clock_cast<std::chrono::system_clock>(mtime_fs);
        auto epoch = std::chrono::duration_cast<std::chrono::seconds>(
                         sctp.time_since_epoch()).count();
        Timestamp mtime = static_cast<Timestamp>(epoch);

        // Check if unchanged in current graph
        std::string path_str = rel_path.generic_string();
        auto it = current->path_index.find(path_str);
        if (it != current->path_index.end()) {
            NoteId id = it->second;
            if (id < current->notes.size()) {
                const auto& existing = current->notes[id];
                if (!existing.is_phantom && existing.modified_at == mtime) {
                    // Reuse existing note
                    ParsedNote pn;
                    pn.path         = existing.path;
                    pn.title        = existing.title;
                    pn.tags         = existing.tags;
                    pn.modified_at  = existing.modified_at;
                    pn.content_hash = existing.content_hash;

                    const NoteId* edge_it = current->out_begin(id);
                    const NoteId* edge_end = current->out_end(id);
                    if (edge_it && edge_end) {
                        for (const NoteId* pit = edge_it; pit != edge_end; ++pit) {
                            if (*pit < current->notes.size()) {
                                const auto& target = current->notes[*pit];
                                pn.outbound_links.push_back(
                                    target.path.empty() ? target.title : target.path);
                            }
                        }
                    }
                    notes.push_back(std::move(pn));
                    reused_count++;
                    continue;
                }
            }
        }

        // Read file content
        std::ifstream ifs(full, std::ios::binary);
        if (!ifs.is_open()) continue;

        std::ostringstream oss;
        oss << ifs.rdbuf();
        std::string content = oss.str();

        notes.push_back(parse_note(rel_path, content, mtime));
        parsed_count++;
    }

    bool changed = (parsed_count > 0) || (reused_count != current->real_note_count());

    std::cout << "[Engine] Reused " << reused_count << " notes, parsed " << parsed_count << " notes.\n";

    if (changed) {
        // 3. Build graph
        rebuild_graph(std::move(notes));

        // 4. Persist
        auto snapshot = std::atomic_load(&graph_);
        storage_->persist(*snapshot);
        std::cout << "[Engine] Graph updated and persisted.\n";
    } else {
        std::cout << "[Engine] Graph unchanged. Skipping database write.\n";
    }
}

void Engine::watch() {
    if (watching_.load()) return;

    watcher_ = create_file_watcher();
    watching_.store(true);

    watcher_->watch(vault_root_, [this](std::vector<FsEvent> events) {
        namespace fs = std::filesystem;

        // Get current graph snapshot
        auto current = std::atomic_load(&graph_);
        std::vector<ParsedNote> all_notes;

        // Copy existing real notes
        for (const auto& note : current->notes) {
            if (note.is_phantom) continue;

            bool was_deleted = false;
            for (const auto& ev : events) {
                if (ev.type == FsEvent::Type::Deleted &&
                    note.path == ev.path.generic_string()) {
                    was_deleted = true;
                    break;
                }
            }
            if (was_deleted) continue;

            // Re-parse if modified, otherwise keep existing
            bool was_modified = false;
            for (const auto& ev : events) {
                if ((ev.type == FsEvent::Type::Modified ||
                     ev.type == FsEvent::Type::Renamed) &&
                    note.path == ev.path.generic_string()) {
                    was_modified = true;
                    break;
                }
            }

            if (was_modified) {
                fs::path full = vault_root_ / note.path;
                if (fs::exists(full)) {
                    std::ifstream ifs(full, std::ios::binary);
                    if (ifs.is_open()) {
                        std::ostringstream oss;
                        oss << ifs.rdbuf();
                        std::string content = oss.str();
                        auto mtime_fs = fs::last_write_time(full);
                        auto sctp = std::chrono::clock_cast<std::chrono::system_clock>(mtime_fs);
                        auto epoch = std::chrono::duration_cast<std::chrono::seconds>(
                                         sctp.time_since_epoch()).count();
                        all_notes.push_back(parse_note(
                            fs::path(note.path), content,
                            static_cast<Timestamp>(epoch)));
                    }
                }
            } else {
                ParsedNote pn;
                pn.path         = note.path;
                pn.title        = note.title;
                pn.tags         = note.tags;
                pn.modified_at  = note.modified_at;
                pn.content_hash = note.content_hash;
                // We need to reconstruct outbound_links from edges
                const NoteId* begin = current->out_begin(note.id);
                const NoteId* end   = current->out_end(note.id);
                if (begin && end) {
                    for (const NoteId* it = begin; it != end; ++it) {
                        if (*it < current->notes.size()) {
                            const auto& target = current->notes[*it];
                            pn.outbound_links.push_back(
                                target.path.empty() ? target.title : target.path);
                        }
                    }
                }
                all_notes.push_back(std::move(pn));
            }
        }

        // Add newly created files
        for (const auto& ev : events) {
            if (ev.type == FsEvent::Type::Created) {
                fs::path full = vault_root_ / ev.path;
                if (fs::exists(full) && fs::is_regular_file(full)) {
                    std::ifstream ifs(full, std::ios::binary);
                    if (ifs.is_open()) {
                        std::ostringstream oss;
                        oss << ifs.rdbuf();
                        std::string content = oss.str();
                        auto mtime_fs = fs::last_write_time(full);
                        auto sctp = std::chrono::clock_cast<std::chrono::system_clock>(mtime_fs);
                        auto epoch = std::chrono::duration_cast<std::chrono::seconds>(
                                         sctp.time_since_epoch()).count();
                        all_notes.push_back(parse_note(
                            ev.path, content, static_cast<Timestamp>(epoch)));
                    }
                }
            }
        }

        // Rebuild
        rebuild_graph(std::move(all_notes));

        // Persist
        auto snapshot = std::atomic_load(&graph_);
        storage_->persist(*snapshot);
    });
}

void Engine::stop_watching() {
    watching_.store(false);
    if (watcher_) {
        watcher_->stop();
    }
}

Query Engine::query() const {
    auto snapshot = std::atomic_load(&graph_);
    return Query(*snapshot);
}

std::shared_ptr<const CsrGraph> Engine::graph_snapshot() const {
    return std::atomic_load(&graph_);
}

Engine::Stats Engine::stats() const {
    auto snapshot = std::atomic_load(&graph_);
    Stats s;
    s.total_notes   = snapshot->total_note_count();
    s.real_notes    = snapshot->real_note_count();
    s.phantom_notes = s.total_notes - s.real_notes;
    s.total_links   = snapshot->edges_out.size();
    s.unique_tags   = snapshot->tag_index.size();
    return s;
}

void Engine::rebuild_graph(std::vector<ParsedNote> notes) {
    auto new_graph = std::make_shared<const CsrGraph>(build_graph(notes));
    std::lock_guard lock(swap_mutex_);
    std::atomic_store(&graph_, new_graph);
}

} // namespace mdgraph
