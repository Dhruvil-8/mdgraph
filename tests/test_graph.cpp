// mdgraph — test_graph.cpp

#include "mdgraph/graph.h"
#include <gtest/gtest.h>
#include <algorithm>

using namespace mdgraph;

// Helper: create a simple parsed note
ParsedNote make_note(const std::string& path, const std::string& title,
                     const std::vector<std::string>& tags = {},
                     const std::vector<std::string>& links = {},
                     Timestamp mtime = 1000) {
    ParsedNote n;
    n.path = path;
    n.title = title;
    n.tags = tags;
    n.outbound_links = links;
    n.modified_at = mtime;
    n.content_hash = 0;
    return n;
}

TEST(Graph, BasicBuild) {
    std::vector<ParsedNote> notes = {
        make_note("a.md", "Note A", {}, {"Note B"}),
        make_note("b.md", "Note B", {}, {"Note A"}),
    };

    auto g = build_graph(notes);

    EXPECT_EQ(g.total_note_count(), 2);
    EXPECT_EQ(g.real_note_count(), 2);
}

TEST(Graph, ForwardEdges) {
    std::vector<ParsedNote> notes = {
        make_note("a.md", "A", {}, {"B"}),
        make_note("b.md", "B"),
    };

    auto g = build_graph(notes);
    NoteId a = g.resolve("a.md");
    NoteId b = g.resolve("b.md");
    ASSERT_NE(a, INVALID_NOTE_ID);
    ASSERT_NE(b, INVALID_NOTE_ID);

    auto* begin = g.out_begin(a);
    auto* end   = g.out_end(a);
    ASSERT_NE(begin, nullptr);
    std::vector<NoteId> out(begin, end);
    EXPECT_EQ(out.size(), 1);
    EXPECT_EQ(out[0], b);
}

TEST(Graph, BackwardEdges) {
    std::vector<ParsedNote> notes = {
        make_note("a.md", "A", {}, {"B"}),
        make_note("b.md", "B"),
    };

    auto g = build_graph(notes);
    NoteId b = g.resolve("b.md");

    auto* begin = g.in_begin(b);
    auto* end   = g.in_end(b);
    ASSERT_NE(begin, nullptr);
    std::vector<NoteId> in(begin, end);
    EXPECT_EQ(in.size(), 1);
}

TEST(Graph, PhantomNodes) {
    std::vector<ParsedNote> notes = {
        make_note("a.md", "A", {}, {"Nonexistent"}),
    };

    auto g = build_graph(notes);

    EXPECT_EQ(g.real_note_count(), 1);
    EXPECT_EQ(g.total_note_count(), 2); // 1 real + 1 phantom

    NoteId phantom = g.resolve("nonexistent");
    ASSERT_NE(phantom, INVALID_NOTE_ID);
    EXPECT_TRUE(g.notes[phantom].is_phantom);
}

TEST(Graph, TagIndex) {
    std::vector<ParsedNote> notes = {
        make_note("a.md", "A", {"urgent", "work"}),
        make_note("b.md", "B", {"urgent"}),
        make_note("c.md", "C", {"personal"}),
    };

    auto g = build_graph(notes);

    auto it = g.tag_index.find("urgent");
    ASSERT_NE(it, g.tag_index.end());
    EXPECT_EQ(it->second.size(), 2);
}

TEST(Graph, CaseInsensitiveResolution) {
    std::vector<ParsedNote> notes = {
        make_note("MyNote.md", "My Note"),
    };

    auto g = build_graph(notes);

    EXPECT_NE(g.resolve("mynote.md"), INVALID_NOTE_ID);
    EXPECT_NE(g.resolve("MyNote.md"), INVALID_NOTE_ID);
    EXPECT_NE(g.resolve("mynote"), INVALID_NOTE_ID);
}

TEST(Graph, ResolveByStem) {
    std::vector<ParsedNote> notes = {
        make_note("folder/deep/note.md", "Note Title"),
    };

    auto g = build_graph(notes);

    // Should resolve by stem
    EXPECT_NE(g.resolve("note"), INVALID_NOTE_ID);
}

TEST(Graph, EmptyGraph) {
    auto g = build_graph({});
    EXPECT_EQ(g.total_note_count(), 0);
    EXPECT_TRUE(g.edges_out.empty());
    EXPECT_TRUE(g.edges_in.empty());
}

TEST(Graph, SelfLink) {
    std::vector<ParsedNote> notes = {
        make_note("a.md", "A", {}, {"A"}),
    };

    auto g = build_graph(notes);

    NoteId a = g.resolve("a");
    auto* begin = g.out_begin(a);
    auto* end   = g.out_end(a);
    ASSERT_NE(begin, nullptr);
    std::vector<NoteId> out(begin, end);
    EXPECT_EQ(out.size(), 1);
    EXPECT_EQ(out[0], a); // self-link
}
