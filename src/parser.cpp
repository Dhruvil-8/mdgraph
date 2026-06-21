// mdgraph — parser.cpp
// Module 2: Orchestrates MD4C, frontmatter, and scanner to produce a ParsedNote.

#include "mdgraph/parser.h"
#include "mdgraph/frontmatter.h"
#include "mdgraph/scanner.h"

#include <md4c.h>
#define XXH_INLINE_ALL
#include <xxhash.h>

#include <algorithm>
#include <string>

namespace mdgraph {
namespace {

// Callback context for MD4C SAX parsing — we only extract the first H1.
struct Md4cContext {
    std::string first_h1;
    bool        in_h1        = false;
    bool        h1_found     = false;
};

int md4c_enter_block(MD_BLOCKTYPE type, void* detail, void* userdata) {
    auto* ctx = static_cast<Md4cContext*>(userdata);
    if (!ctx->h1_found && type == MD_BLOCK_H) {
        auto* hd = static_cast<MD_BLOCK_H_DETAIL*>(detail);
        if (hd->level == 1) {
            ctx->in_h1 = true;
        }
    }
    return 0;
}

int md4c_leave_block(MD_BLOCKTYPE type, void* /*detail*/, void* userdata) {
    auto* ctx = static_cast<Md4cContext*>(userdata);
    if (ctx->in_h1 && type == MD_BLOCK_H) {
        ctx->in_h1 = false;
        ctx->h1_found = true;
    }
    return 0;
}

int md4c_enter_span(MD_SPANTYPE /*type*/, void* /*detail*/, void* /*userdata*/) {
    return 0;
}

int md4c_leave_span(MD_SPANTYPE /*type*/, void* /*detail*/, void* /*userdata*/) {
    return 0;
}

int md4c_text(MD_TEXTTYPE /*type*/, const MD_CHAR* text, MD_SIZE size, void* userdata) {
    auto* ctx = static_cast<Md4cContext*>(userdata);
    if (ctx->in_h1) {
        ctx->first_h1.append(text, size);
    }
    return 0;
}

// Extract the stem (filename without extension) for fallback title.
std::string path_stem(const std::filesystem::path& p) {
    return p.stem().string();
}

} // anonymous namespace

ParsedNote parse_note(const std::filesystem::path& path,
                      std::string_view content,
                      Timestamp mtime)
{
    ParsedNote note;
    note.path = path.generic_string();
    note.modified_at = mtime;
    note.content_hash = XXH3_64bits(content.data(), content.size());

    // --- 1. Parse frontmatter ---
    auto [fm_data, body_start] = parse_frontmatter(content);

    // Extract tags from frontmatter
    if (auto it = fm_data.find("tags"); it != fm_data.end()) {
        for (auto& t : it->second) {
            // Remove leading # if present
            if (!t.empty() && t[0] == '#') t = t.substr(1);
            if (!t.empty()) note.tags.push_back(std::move(t));
        }
    }

    // Extract title from frontmatter (if present)
    std::string fm_title;
    if (auto it = fm_data.find("title"); it != fm_data.end() && !it->second.empty()) {
        fm_title = it->second[0];
    }

    // --- 2. Parse body with MD4C to find first H1 ---
    std::string_view body = content.substr(body_start);

    Md4cContext ctx;
    MD_PARSER parser = {};
    parser.abi_version = 0;
    parser.flags = MD_FLAG_NOHTML;
    parser.enter_block = md4c_enter_block;
    parser.leave_block = md4c_leave_block;
    parser.enter_span  = md4c_enter_span;
    parser.leave_span  = md4c_leave_span;
    parser.text        = md4c_text;

    md_parse(body.data(), static_cast<MD_SIZE>(body.size()), &parser, &ctx);

    // Title priority: frontmatter title > first H1 > filename stem
    if (!fm_title.empty()) {
        note.title = std::move(fm_title);
    } else if (!ctx.first_h1.empty()) {
        note.title = std::move(ctx.first_h1);
    } else {
        note.title = path_stem(path);
    }

    // --- 3. Scan body for wikilinks and tags ---
    auto scan = scan_links_and_tags(body);

    note.outbound_links = std::move(scan.links);

    // Merge inline tags with frontmatter tags, deduplicate
    for (auto& t : scan.tags) {
        note.tags.push_back(std::move(t));
    }
    std::sort(note.tags.begin(), note.tags.end());
    note.tags.erase(std::unique(note.tags.begin(), note.tags.end()),
                    note.tags.end());

    return note;
}

} // namespace mdgraph
