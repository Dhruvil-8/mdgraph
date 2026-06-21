// mdgraph — query.cpp
// Module 6: Composable, chainable query engine over the CSR graph.

#include "mdgraph/query.h"

#include <algorithm>
#include <cctype>
#include <chrono>

namespace mdgraph {
namespace {

std::string to_lower(const std::string& s) {
    std::string result = s;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return result;
}

} // anonymous namespace

Query::Query(const CsrGraph& graph) : graph_(graph) {}

Query& Query::linked_from(const std::string& note_path) {
    NoteId id = graph_.resolve(note_path);
    if (id == INVALID_NOTE_ID) {
        // No such note — result will be empty
        seed_set_.clear();
        has_seed_ = true;
        return *this;
    }

    // Seed with forward neighbors
    std::vector<NoteId> neighbors;
    const NoteId* begin = graph_.out_begin(id);
    const NoteId* end   = graph_.out_end(id);
    if (begin && end) {
        neighbors.assign(begin, end);
    }

    if (has_seed_) {
        // Intersect with existing seed
        std::sort(neighbors.begin(), neighbors.end());
        std::sort(seed_set_.begin(), seed_set_.end());
        std::vector<NoteId> intersected;
        std::set_intersection(seed_set_.begin(), seed_set_.end(),
                              neighbors.begin(), neighbors.end(),
                              std::back_inserter(intersected));
        seed_set_ = std::move(intersected);
    } else {
        seed_set_ = std::move(neighbors);
        has_seed_ = true;
    }

    return *this;
}

Query& Query::linked_to(const std::string& note_path) {
    NoteId id = graph_.resolve(note_path);
    if (id == INVALID_NOTE_ID) {
        seed_set_.clear();
        has_seed_ = true;
        return *this;
    }

    // Seed with backlinks (incoming edges)
    std::vector<NoteId> backlinks;
    const NoteId* begin = graph_.in_begin(id);
    const NoteId* end   = graph_.in_end(id);
    if (begin && end) {
        backlinks.assign(begin, end);
    }

    if (has_seed_) {
        std::sort(backlinks.begin(), backlinks.end());
        std::sort(seed_set_.begin(), seed_set_.end());
        std::vector<NoteId> intersected;
        std::set_intersection(seed_set_.begin(), seed_set_.end(),
                              backlinks.begin(), backlinks.end(),
                              std::back_inserter(intersected));
        seed_set_ = std::move(intersected);
    } else {
        seed_set_ = std::move(backlinks);
        has_seed_ = true;
    }

    return *this;
}

Query& Query::with_tag(const std::string& tag) {
    std::string lt = to_lower(tag);
    auto it = graph_.tag_index.find(lt);

    if (it == graph_.tag_index.end()) {
        seed_set_.clear();
        has_seed_ = true;
        return *this;
    }

    const auto& tagged_ids = it->second;

    if (has_seed_) {
        std::sort(seed_set_.begin(), seed_set_.end());
        std::vector<NoteId> intersected;
        std::set_intersection(seed_set_.begin(), seed_set_.end(),
                              tagged_ids.begin(), tagged_ids.end(),
                              std::back_inserter(intersected));
        seed_set_ = std::move(intersected);
    } else {
        seed_set_ = tagged_ids;
        has_seed_ = true;
    }

    return *this;
}

Query& Query::without_tag(const std::string& tag) {
    std::string lt = to_lower(tag);
    filters_.emplace_back([lt](const Note& note, NoteId) {
        for (const auto& t : note.tags) {
            std::string lower_t = to_lower(t);
            if (lower_t == lt) return false;
        }
        return true;
    });
    return *this;
}

Query& Query::modified_within(std::chrono::seconds window) {
    auto now = std::chrono::system_clock::now();
    auto cutoff = std::chrono::system_clock::to_time_t(now - window);
    Timestamp ts = static_cast<Timestamp>(cutoff);

    filters_.emplace_back([ts](const Note& note, NoteId) {
        return note.modified_at >= ts;
    });
    return *this;
}

Query& Query::modified_before(Timestamp ts) {
    filters_.emplace_back([ts](const Note& note, NoteId) {
        return note.modified_at < ts;
    });
    return *this;
}

Query& Query::title_contains(const std::string& substr) {
    std::string lower_sub = to_lower(substr);
    filters_.emplace_back([lower_sub](const Note& note, NoteId) {
        std::string lower_title = to_lower(note.title);
        return lower_title.find(lower_sub) != std::string::npos;
    });
    return *this;
}

Query& Query::only_phantoms() {
    filters_.emplace_back([](const Note& note, NoteId) {
        return note.is_phantom;
    });
    return *this;
}

Query& Query::only_real() {
    filters_.emplace_back([](const Note& note, NoteId) {
        return !note.is_phantom;
    });
    return *this;
}

std::vector<NoteId> Query::execute() const {
    std::vector<NoteId> candidates;

    if (has_seed_) {
        candidates = seed_set_;
    } else {
        // Start with all notes
        candidates.resize(graph_.notes.size());
        for (size_t i = 0; i < graph_.notes.size(); ++i) {
            candidates[i] = static_cast<NoteId>(i);
        }
    }

    // Apply all filters
    std::vector<NoteId> result;
    result.reserve(candidates.size());

    for (NoteId id : candidates) {
        if (id >= graph_.notes.size()) continue;
        const Note& note = graph_.notes[id];

        bool pass = true;
        for (const auto& filter : filters_) {
            if (!filter(note, id)) {
                pass = false;
                break;
            }
        }
        if (pass) {
            result.push_back(id);
        }
    }

    return result;
}

std::vector<const Note*> Query::execute_notes() const {
    auto ids = execute();
    std::vector<const Note*> result;
    result.reserve(ids.size());
    for (NoteId id : ids) {
        if (id < graph_.notes.size()) {
            result.push_back(&graph_.notes[id]);
        }
    }
    return result;
}

} // namespace mdgraph
