// mdgraph — main.cpp
// CLI entry point using CLI11.

#include "mdgraph/engine.h"
#include "mdgraph/types.h"
#include "mdgraph/server.h"

#include <CLI/CLI.hpp>

#include <chrono>
#include <csignal>
#include <iostream>
#include <string>

// Global engine pointer for signal handling
static mdgraph::Engine* g_engine = nullptr;

void signal_handler(int /*sig*/) {
    if (g_engine) {
        g_engine->stop_watching();
    }
}

// Parse duration strings like "2d", "12h", "30m", "3600s"
std::chrono::seconds parse_duration(const std::string& s) {
    if (s.empty()) throw std::runtime_error("Empty duration string");

    size_t num_end = 0;
    long long value = std::stoll(s, &num_end);

    if (num_end >= s.size()) {
        // No suffix, assume seconds
        return std::chrono::seconds(value);
    }

    char unit = s[num_end];
    switch (unit) {
        case 's': return std::chrono::seconds(value);
        case 'm': return std::chrono::minutes(value);
        case 'h': return std::chrono::hours(value);
        case 'd': return std::chrono::hours(value * 24);
        case 'w': return std::chrono::hours(value * 24 * 7);
        default:
            throw std::runtime_error("Unknown duration unit: " + std::string(1, unit));
    }
}

void print_results_table(const std::vector<const mdgraph::Note*>& notes) {
    if (notes.empty()) {
        std::cout << "No results.\n";
        return;
    }

    // Calculate column widths
    size_t max_title = 5, max_path = 4, max_tags = 4;
    for (const auto* n : notes) {
        max_title = std::max(max_title, n->title.size());
        max_path  = std::max(max_path,  n->path.size());
        std::string tags_str;
        for (size_t i = 0; i < n->tags.size(); ++i) {
            if (i > 0) tags_str += ", ";
            tags_str += "#" + n->tags[i];
        }
        max_tags = std::max(max_tags, tags_str.size());
    }
    max_title = std::min(max_title, size_t(40));
    max_path  = std::min(max_path,  size_t(50));
    max_tags  = std::min(max_tags,  size_t(40));

    // Header
    std::cout << std::left;
    std::cout.width(static_cast<std::streamsize>(max_title + 2));
    std::cout << "TITLE";
    std::cout.width(static_cast<std::streamsize>(max_path + 2));
    std::cout << "PATH";
    std::cout << "TAGS" << "\n";

    std::cout << std::string(max_title + max_path + max_tags + 6, '-') << "\n";

    // Rows
    for (const auto* n : notes) {
        std::string title = n->title;
        if (title.size() > max_title) title = title.substr(0, max_title - 3) + "...";

        std::string path = n->path;
        if (path.size() > max_path) path = path.substr(0, max_path - 3) + "...";

        std::string tags_str;
        for (size_t i = 0; i < n->tags.size(); ++i) {
            if (i > 0) tags_str += ", ";
            tags_str += "#" + n->tags[i];
        }

        std::string phantom_marker = n->is_phantom ? " [phantom]" : "";

        std::cout.width(static_cast<std::streamsize>(max_title + 2));
        std::cout << title;
        std::cout.width(static_cast<std::streamsize>(max_path + 2));
        std::cout << (path.empty() ? "(none)" : path);
        std::cout << tags_str << phantom_marker << "\n";
    }

    std::cout << "\n" << notes.size() << " result(s)\n";
}

void print_results_json(const std::vector<const mdgraph::Note*>& notes) {
    std::cout << "[\n";
    for (size_t i = 0; i < notes.size(); ++i) {
        const auto* n = notes[i];
        std::cout << "  {";
        std::cout << "\"path\": \"" << n->path << "\", ";
        std::cout << "\"title\": \"" << n->title << "\", ";
        std::cout << "\"tags\": [";
        for (size_t j = 0; j < n->tags.size(); ++j) {
            if (j > 0) std::cout << ", ";
            std::cout << "\"" << n->tags[j] << "\"";
        }
        std::cout << "], ";
        std::cout << "\"modified_at\": " << n->modified_at << ", ";
        std::cout << "\"is_phantom\": " << (n->is_phantom ? "true" : "false");
        std::cout << "}";
        if (i + 1 < notes.size()) std::cout << ",";
        std::cout << "\n";
    }
    std::cout << "]\n";
}

void print_results_paths(const std::vector<const mdgraph::Note*>& notes) {
    for (const auto* n : notes) {
        if (!n->path.empty()) {
            std::cout << n->path << "\n";
        } else {
            std::cout << "[phantom] " << n->title << "\n";
        }
    }
}

int main(int argc, char** argv) {
    CLI::App app{"mdgraph — Local-first Markdown knowledge graph engine"};
    app.require_subcommand(1);

    // --- index subcommand ---
    std::string index_vault;
    auto* cmd_index = app.add_subcommand("index", "Index a vault (one-time full parse)");
    cmd_index->add_option("vault", index_vault, "Path to vault directory")->required();

    // --- watch subcommand ---
    std::string watch_vault;
    auto* cmd_watch = app.add_subcommand("watch", "Watch a vault for live changes");
    cmd_watch->add_option("vault", watch_vault, "Path to vault directory")->required();

    // --- query subcommand ---
    std::string query_vault;
    std::string q_linked_to, q_linked_from, q_tag, q_modified_within, q_title;
    std::string q_format = "table";
    bool q_phantom = false;

    auto* cmd_query = app.add_subcommand("query", "Query the vault graph");
    cmd_query->add_option("vault", query_vault, "Path to vault directory")->required();
    cmd_query->add_option("--linked-to", q_linked_to, "Backlinks to this note");
    cmd_query->add_option("--linked-from", q_linked_from, "Forward links from this note");
    cmd_query->add_option("--tag", q_tag, "Filter by tag");
    cmd_query->add_option("--modified-within", q_modified_within, "e.g. 2d, 12h, 30m");
    cmd_query->add_option("--title", q_title, "Filter by title substring");
    cmd_query->add_flag("--phantom", q_phantom, "Show only phantom (unresolved) notes");
    cmd_query->add_option("--format", q_format, "Output format: table, json, paths")
             ->check(CLI::IsMember({"table", "json", "paths"}));

    // --- stats subcommand ---
    std::string stats_vault;
    auto* cmd_stats = app.add_subcommand("stats", "Show vault statistics");
    cmd_stats->add_option("vault", stats_vault, "Path to vault directory")->required();

    // --- phantom subcommand ---
    std::string phantom_vault;
    auto* cmd_phantom = app.add_subcommand("phantom", "List unresolved wikilinks");
    cmd_phantom->add_option("vault", phantom_vault, "Path to vault directory")->required();

    // --- server subcommand ---
    std::string server_vault;
    int server_port = 4242;
    auto* cmd_server = app.add_subcommand("server", "Start JSON-over-TCP query server");
    cmd_server->add_option("vault", server_vault, "Path to vault directory")->required();
    cmd_server->add_option("--port", server_port, "Port to listen on (default: 4242)");

    CLI11_PARSE(app, argc, argv);

    try {
        if (cmd_index->parsed()) {
            mdgraph::Engine engine(index_vault);
            auto start = std::chrono::high_resolution_clock::now();
            engine.index();
            auto end = std::chrono::high_resolution_clock::now();
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

            auto s = engine.stats();
            std::cout << "Indexed " << s.real_notes << " notes ("
                      << s.phantom_notes << " phantom, "
                      << s.total_links << " links, "
                      << s.unique_tags << " unique tags) in "
                      << ms << "ms\n";
        }
        else if (cmd_watch->parsed()) {
            mdgraph::Engine engine(watch_vault);
            engine.index();

            auto s = engine.stats();
            std::cout << "Indexed " << s.real_notes << " notes. Watching for changes...\n";
            std::cout << "Press Ctrl+C to stop.\n";

            g_engine = &engine;
            std::signal(SIGINT, signal_handler);

            engine.watch();
        }
        else if (cmd_query->parsed()) {
            mdgraph::Engine engine(query_vault);

            // Try loading from LMDB first
            auto snapshot = engine.graph_snapshot();
            if (snapshot->total_note_count() == 0) {
                // No cached data, need to index first
                engine.index();
            }

            auto q = engine.query();

            if (!q_linked_to.empty())     q.linked_to(q_linked_to);
            if (!q_linked_from.empty())   q.linked_from(q_linked_from);
            if (!q_tag.empty())           q.with_tag(q_tag);
            if (!q_title.empty())         q.title_contains(q_title);
            if (q_phantom)                q.only_phantoms();

            if (!q_modified_within.empty()) {
                auto dur = parse_duration(q_modified_within);
                q.modified_within(dur);
            }

            auto results = q.execute_notes();

            if (q_format == "json")       print_results_json(results);
            else if (q_format == "paths") print_results_paths(results);
            else                          print_results_table(results);
        }
        else if (cmd_stats->parsed()) {
            mdgraph::Engine engine(stats_vault);
            engine.index();

            auto s = engine.stats();
            std::cout << "Vault Statistics:\n"
                      << "  Total notes:     " << s.total_notes << "\n"
                      << "  Real notes:      " << s.real_notes << "\n"
                      << "  Phantom notes:   " << s.phantom_notes << "\n"
                      << "  Total links:     " << s.total_links << "\n"
                      << "  Unique tags:     " << s.unique_tags << "\n";
        }
        else if (cmd_phantom->parsed()) {
            mdgraph::Engine engine(phantom_vault);
            engine.index();

            auto results = engine.query().only_phantoms().execute_notes();

            if (results.empty()) {
                std::cout << "No phantom (unresolved) notes found.\n";
            } else {
                std::cout << "Phantom notes (" << results.size() << " unresolved links):\n\n";
                for (const auto* n : results) {
                    // Find who links to this phantom
                    auto snapshot = engine.graph_snapshot();
                    const mdgraph::NoteId* begin = snapshot->in_begin(n->id);
                    const mdgraph::NoteId* end   = snapshot->in_end(n->id);

                    std::cout << "  [[" << n->title << "]]  ← linked from:";
                    if (begin && end) {
                        for (const mdgraph::NoteId* it = begin; it != end; ++it) {
                            if (*it < snapshot->notes.size()) {
                                std::cout << " " << snapshot->notes[*it].path;
                            }
                        }
                    }
                    std::cout << "\n";
                }
            }
        }
        else if (cmd_server->parsed()) {
            mdgraph::Engine engine(server_vault);
            engine.index();

            auto s = engine.stats();
            std::cout << "[Server] Vault cached: " << s.real_notes << " notes, " << s.total_links << " links.\n";

            mdgraph::QueryServer server(engine, server_port);
            static mdgraph::QueryServer* g_server = &server;

            g_engine = &engine;
            std::signal(SIGINT, [](int /*sig*/) {
                if (g_server) g_server->stop();
                if (g_engine) g_engine->stop_watching();
            });

            server.run();
            std::cout << "[Server] Stopped.\n";
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
