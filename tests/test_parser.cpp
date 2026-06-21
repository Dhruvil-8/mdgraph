// mdgraph — test_parser.cpp

#include "mdgraph/parser.h"
#include <gtest/gtest.h>
#include <algorithm>

using namespace mdgraph;

TEST(Parser, BasicParse) {
    std::string content =
        "---\ntags: [project, important]\n---\n"
        "# My Note Title\n\n"
        "Content linking to [[Another Note]] with #inline-tag.\n";

    auto note = parse_note("test.md", content, 1000);

    EXPECT_EQ(note.path, "test.md");
    EXPECT_EQ(note.title, "My Note Title");
    EXPECT_EQ(note.modified_at, 1000);
    EXPECT_NE(note.content_hash, 0u);

    // Tags from frontmatter + inline, deduplicated
    EXPECT_TRUE(std::find(note.tags.begin(), note.tags.end(), "project") != note.tags.end());
    EXPECT_TRUE(std::find(note.tags.begin(), note.tags.end(), "important") != note.tags.end());
    EXPECT_TRUE(std::find(note.tags.begin(), note.tags.end(), "inline-tag") != note.tags.end());

    // Links
    EXPECT_EQ(note.outbound_links.size(), 1);
    EXPECT_EQ(note.outbound_links[0], "Another Note");
}

TEST(Parser, TitleFromFrontmatter) {
    std::string content =
        "---\ntitle: FM Title\n---\n"
        "# Heading Title\n\nBody.";

    auto note = parse_note("test.md", content, 0);
    EXPECT_EQ(note.title, "FM Title");  // frontmatter wins
}

TEST(Parser, TitleFromHeading) {
    std::string content = "# Heading Title\n\nBody.";
    auto note = parse_note("test.md", content, 0);
    EXPECT_EQ(note.title, "Heading Title");
}

TEST(Parser, TitleFromFilename) {
    std::string content = "Just some text, no heading.";
    auto note = parse_note("my-note.md", content, 0);
    EXPECT_EQ(note.title, "my-note");
}

TEST(Parser, EmptyFile) {
    auto note = parse_note("empty.md", "", 0);
    EXPECT_EQ(note.title, "empty");
    EXPECT_TRUE(note.tags.empty());
    EXPECT_TRUE(note.outbound_links.empty());
}

TEST(Parser, ContentHashDiffers) {
    auto note1 = parse_note("a.md", "Content A", 0);
    auto note2 = parse_note("b.md", "Content B", 0);
    EXPECT_NE(note1.content_hash, note2.content_hash);
}

TEST(Parser, ContentHashSame) {
    auto note1 = parse_note("a.md", "Same content", 0);
    auto note2 = parse_note("b.md", "Same content", 0);
    EXPECT_EQ(note1.content_hash, note2.content_hash);
}

TEST(Parser, FrontmatterTagsWithHash) {
    std::string content = "---\ntags: [#alpha, #beta]\n---\nBody";
    auto note = parse_note("test.md", content, 0);
    // Should strip leading #
    EXPECT_TRUE(std::find(note.tags.begin(), note.tags.end(), "alpha") != note.tags.end());
    EXPECT_TRUE(std::find(note.tags.begin(), note.tags.end(), "beta") != note.tags.end());
}

TEST(Parser, PathStoredAsGeneric) {
    auto note = parse_note(std::filesystem::path("folder") / "sub" / "note.md",
                           "Content", 0);
    // Should use forward slashes
    EXPECT_EQ(note.path, "folder/sub/note.md");
}
