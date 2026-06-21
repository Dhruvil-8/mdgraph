// mdgraph — storage.cpp
// Module 4: LMDB persistence layer.

#include "mdgraph/storage.h"

#include <lmdb.h>

#include <cstring>
#include <stdexcept>
#include <vector>

namespace mdgraph {

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
namespace {

void check_mdb(int rc, const char* msg) {
    if (rc != MDB_SUCCESS) {
        throw std::runtime_error(
            std::string(msg) + ": " + mdb_strerror(rc));
    }
}

// Simple binary serialization for Note.
// Format: [id:4][is_phantom:1][path_len:4][path][title_len:4][title]
//         [tag_count:4]([tag_len:4][tag])*[modified_at:8][content_hash:8]
std::vector<char> serialize_note(const Note& n) {
    size_t total = 4 + 1 + 4 + n.path.size() + 4 + n.title.size() + 4 + 8 + 8;
    for (const auto& t : n.tags) total += 4 + t.size();

    std::vector<char> buf(total);
    char* p = buf.data();

    auto write_u32 = [&](uint32_t v) { std::memcpy(p, &v, 4); p += 4; };
    auto write_u64 = [&](uint64_t v) { std::memcpy(p, &v, 8); p += 8; };
    auto write_i64 = [&](int64_t v)  { std::memcpy(p, &v, 8); p += 8; };
    auto write_str = [&](const std::string& s) {
        write_u32(static_cast<uint32_t>(s.size()));
        std::memcpy(p, s.data(), s.size());
        p += s.size();
    };

    write_u32(n.id);
    *p++ = n.is_phantom ? 1 : 0;
    write_str(n.path);
    write_str(n.title);
    write_u32(static_cast<uint32_t>(n.tags.size()));
    for (const auto& t : n.tags) write_str(t);
    write_i64(n.modified_at);
    write_u64(n.content_hash);

    buf.resize(static_cast<size_t>(p - buf.data()));
    return buf;
}

Note deserialize_note(const char* data, size_t len) {
    Note n;
    const char* p = data;
    const char* end = data + len;

    auto read_u32 = [&]() -> uint32_t {
        uint32_t v; std::memcpy(&v, p, 4); p += 4; return v;
    };
    auto read_u64 = [&]() -> uint64_t {
        uint64_t v; std::memcpy(&v, p, 8); p += 8; return v;
    };
    auto read_i64 = [&]() -> int64_t {
        int64_t v; std::memcpy(&v, p, 8); p += 8; return v;
    };
    auto read_str = [&]() -> std::string {
        uint32_t slen = read_u32();
        std::string s(p, slen);
        p += slen;
        return s;
    };

    n.id = read_u32();
    n.is_phantom = (*p++ != 0);
    n.path = read_str();
    n.title = read_str();
    uint32_t tag_count = read_u32();
    n.tags.resize(tag_count);
    for (uint32_t i = 0; i < tag_count; ++i) n.tags[i] = read_str();
    n.modified_at = read_i64();
    n.content_hash = read_u64();

    return n;
}

} // anonymous namespace

// ---------------------------------------------------------------------------
// Storage::Impl (PIMPL)
// ---------------------------------------------------------------------------

struct Storage::Impl {
    MDB_env* env = nullptr;
    MDB_dbi  dbi_notes = 0;     // path -> serialized Note
    MDB_dbi  dbi_edges = 0;     // from:to (8 bytes) -> empty
    MDB_dbi  dbi_meta  = 0;     // metadata (note count, etc.)

    ~Impl() {
        if (env) mdb_env_close(env);
    }
};

// ---------------------------------------------------------------------------
// Storage lifecycle
// ---------------------------------------------------------------------------

Storage::Storage(const std::filesystem::path& db_dir) : impl_(std::make_unique<Impl>()) {
    namespace fs = std::filesystem;
    if (!fs::exists(db_dir)) fs::create_directories(db_dir);

    int rc = mdb_env_create(&impl_->env);
    check_mdb(rc, "mdb_env_create");

    rc = mdb_env_set_maxdbs(impl_->env, 4);
    check_mdb(rc, "mdb_env_set_maxdbs");

    // 256 MB map size — plenty for even large vaults
    rc = mdb_env_set_mapsize(impl_->env, 256UL * 1024UL * 1024UL);
    check_mdb(rc, "mdb_env_set_mapsize");

    rc = mdb_env_open(impl_->env, db_dir.string().c_str(), 0, 0664);
    check_mdb(rc, "mdb_env_open");

    // Open named databases
    MDB_txn* txn;
    rc = mdb_txn_begin(impl_->env, nullptr, 0, &txn);
    check_mdb(rc, "mdb_txn_begin");

    rc = mdb_dbi_open(txn, "notes", MDB_CREATE, &impl_->dbi_notes);
    check_mdb(rc, "mdb_dbi_open notes");

    rc = mdb_dbi_open(txn, "edges", MDB_CREATE, &impl_->dbi_edges);
    check_mdb(rc, "mdb_dbi_open edges");

    rc = mdb_dbi_open(txn, "meta", MDB_CREATE, &impl_->dbi_meta);
    check_mdb(rc, "mdb_dbi_open meta");

    rc = mdb_txn_commit(txn);
    check_mdb(rc, "mdb_txn_commit");
}

Storage::~Storage() = default;
Storage::Storage(Storage&&) noexcept = default;
Storage& Storage::operator=(Storage&&) noexcept = default;

// ---------------------------------------------------------------------------
// persist
// ---------------------------------------------------------------------------

void Storage::persist(const CsrGraph& graph) {
    MDB_txn* txn;
    int rc = mdb_txn_begin(impl_->env, nullptr, 0, &txn);
    check_mdb(rc, "persist: mdb_txn_begin");

    // Clear existing data
    mdb_drop(txn, impl_->dbi_notes, 0);
    mdb_drop(txn, impl_->dbi_edges, 0);

    // Write notes
    for (const auto& note : graph.notes) {
        auto buf = serialize_note(note);

        MDB_val key, val;
        key.mv_size = note.path.empty() ?
            note.title.size() : note.path.size();
        key.mv_data = note.path.empty() ?
            const_cast<char*>(note.title.data()) :
            const_cast<char*>(note.path.data());
        val.mv_size = buf.size();
        val.mv_data = buf.data();

        rc = mdb_put(txn, impl_->dbi_notes, &key, &val, 0);
        check_mdb(rc, "persist: mdb_put note");
    }

    // Write edges
    for (size_t i = 0; i < graph.notes.size(); ++i) {
        NoteId from = static_cast<NoteId>(i);
        const NoteId* begin = graph.out_begin(from);
        const NoteId* end   = graph.out_end(from);
        if (!begin || !end) continue;

        for (const NoteId* it = begin; it != end; ++it) {
            uint64_t edge_key_val = (static_cast<uint64_t>(from) << 32) |
                                    static_cast<uint64_t>(*it);

            MDB_val key, val;
            key.mv_size = sizeof(edge_key_val);
            key.mv_data = &edge_key_val;
            val.mv_size = 0;
            val.mv_data = nullptr;

            rc = mdb_put(txn, impl_->dbi_edges, &key, &val, 0);
            check_mdb(rc, "persist: mdb_put edge");
        }
    }

    rc = mdb_txn_commit(txn);
    check_mdb(rc, "persist: mdb_txn_commit");
}

// ---------------------------------------------------------------------------
// load
// ---------------------------------------------------------------------------

CsrGraph Storage::load() {
    std::vector<Note> notes;
    std::vector<std::pair<NoteId, NoteId>> edge_pairs;

    MDB_txn* txn;
    int rc = mdb_txn_begin(impl_->env, nullptr, MDB_RDONLY, &txn);
    check_mdb(rc, "load: mdb_txn_begin");

    // Read notes
    {
        MDB_cursor* cursor;
        rc = mdb_cursor_open(txn, impl_->dbi_notes, &cursor);
        check_mdb(rc, "load: mdb_cursor_open notes");

        MDB_val key, val;
        while (mdb_cursor_get(cursor, &key, &val, MDB_NEXT) == MDB_SUCCESS) {
            Note n = deserialize_note(static_cast<const char*>(val.mv_data),
                                      val.mv_size);
            notes.push_back(std::move(n));
        }
        mdb_cursor_close(cursor);
    }

    // Read edges
    {
        MDB_cursor* cursor;
        rc = mdb_cursor_open(txn, impl_->dbi_edges, &cursor);
        check_mdb(rc, "load: mdb_cursor_open edges");

        MDB_val key, val;
        while (mdb_cursor_get(cursor, &key, &val, MDB_NEXT) == MDB_SUCCESS) {
            uint64_t packed;
            std::memcpy(&packed, key.mv_data, sizeof(packed));
            NoteId from = static_cast<NoteId>(packed >> 32);
            NoteId to   = static_cast<NoteId>(packed & 0xFFFFFFFF);
            edge_pairs.emplace_back(from, to);
        }
        mdb_cursor_close(cursor);
    }

    mdb_txn_abort(txn);

    // Reconstruct graph
    CsrGraph g;
    if (notes.empty()) return g;

    // Sort notes by ID
    std::sort(notes.begin(), notes.end(),
              [](const Note& a, const Note& b) { return a.id < b.id; });
    g.notes = std::move(notes);

    const size_t n = g.notes.size();
    const size_t m = edge_pairs.size();

    // Build forward CSR
    std::sort(edge_pairs.begin(), edge_pairs.end());

    g.offsets_out.assign(n + 1, 0);
    g.edges_out.resize(m);

    for (const auto& [from, to] : edge_pairs) {
        if (from < n) g.offsets_out[from + 1]++;
    }
    for (size_t i = 1; i <= n; ++i) {
        g.offsets_out[i] += g.offsets_out[i - 1];
    }
    auto pos = g.offsets_out;
    for (const auto& [from, to] : edge_pairs) {
        if (from < n) g.edges_out[pos[from]++] = to;
    }

    // Build backward CSR
    g.offsets_in.assign(n + 1, 0);
    g.edges_in.resize(m);

    for (const auto& [from, to] : edge_pairs) {
        if (to < n) g.offsets_in[to + 1]++;
    }
    for (size_t i = 1; i <= n; ++i) {
        g.offsets_in[i] += g.offsets_in[i - 1];
    }
    pos = g.offsets_in;
    for (const auto& [from, to] : edge_pairs) {
        if (to < n) g.edges_in[pos[to]++] = from;
    }

    rebuild_indexes(g);
    return g;
}

// ---------------------------------------------------------------------------
// is_unchanged
// ---------------------------------------------------------------------------

bool Storage::is_unchanged(const std::string& path, uint64_t content_hash) const {
    MDB_txn* txn;
    int rc = mdb_txn_begin(impl_->env, nullptr, MDB_RDONLY, &txn);
    if (rc != MDB_SUCCESS) return false;

    MDB_val key, val;
    key.mv_size = path.size();
    key.mv_data = const_cast<char*>(path.data());

    rc = mdb_get(txn, impl_->dbi_notes, &key, &val);
    if (rc != MDB_SUCCESS) {
        mdb_txn_abort(txn);
        return false;
    }

    Note n = deserialize_note(static_cast<const char*>(val.mv_data), val.mv_size);
    mdb_txn_abort(txn);

    return n.content_hash == content_hash;
}

} // namespace mdgraph
