// mdgraph — test_scanner.cpp

#include "mdgraph/scanner.h"
#include <gtest/gtest.h>
#include <algorithm>

using namespace mdgraph;

TEST(Scanner, SimpleWikilinks) {
    auto r = scan_links_and_tags("See [[Note A]] and [[Note B]].");
    EXPECT_EQ(r.links.size(), 2);
    EXPECT_TRUE(std::find(r.links.begin(), r.links.end(), "Note A") != r.links.end());
    EXPECT_TRUE(std::find(r.links.begin(), r.links.end(), "Note B") != r.links.end());
}

TEST(Scanner, AliasedWikilink) {
    auto r = scan_links_and_tags("Link: [[Target Note|Display Text]]");
    EXPECT_EQ(r.links.size(), 1);
    EXPECT_EQ(r.links[0], "Target Note");
}

TEST(Scanner, WikilinkWithHeading) {
    auto r = scan_links_and_tags("See [[Note#section]]");
    EXPECT_EQ(r.links.size(), 1);
    EXPECT_EQ(r.links[0], "Note");
}

TEST(Scanner, WikilinkWithAliasAndHeading) {
    auto r = scan_links_and_tags("[[Target#heading|display]]");
    EXPECT_EQ(r.links.size(), 1);
    EXPECT_EQ(r.links[0], "Target");
}

TEST(Scanner, WikilinksInCodeBlockIgnored) {
    auto r = scan_links_and_tags("```\n[[Not A Link]]\n```\n[[Real Link]]");
    EXPECT_EQ(r.links.size(), 1);
    EXPECT_EQ(r.links[0], "Real Link");
}

TEST(Scanner, WikilinksInInlineCodeIgnored) {
    auto r = scan_links_and_tags("See `[[Not A Link]]` and [[Real]]");
    EXPECT_EQ(r.links.size(), 1);
    EXPECT_EQ(r.links[0], "Real");
}

TEST(Scanner, SimpleTags) {
    auto r = scan_links_and_tags("Note with #hello and #world tags.");
    EXPECT_EQ(r.tags.size(), 2);
    EXPECT_TRUE(std::find(r.tags.begin(), r.tags.end(), "hello") != r.tags.end());
    EXPECT_TRUE(std::find(r.tags.begin(), r.tags.end(), "world") != r.tags.end());
}

TEST(Scanner, NestedTags) {
    auto r = scan_links_and_tags("Tag: #project/work");
    EXPECT_EQ(r.tags.size(), 1);
    EXPECT_EQ(r.tags[0], "project/work");
}

TEST(Scanner, TagsWithDashAndUnderscore) {
    auto r = scan_links_and_tags("#my-tag #my_tag");
    EXPECT_EQ(r.tags.size(), 2);
    EXPECT_TRUE(std::find(r.tags.begin(), r.tags.end(), "my-tag") != r.tags.end());
    EXPECT_TRUE(std::find(r.tags.begin(), r.tags.end(), "my_tag") != r.tags.end());
}

TEST(Scanner, TagsInCodeBlockIgnored) {
    auto r = scan_links_and_tags("```\n#not-a-tag\n```\n#real-tag");
    EXPECT_EQ(r.tags.size(), 1);
    EXPECT_EQ(r.tags[0], "real-tag");
}

TEST(Scanner, TagsInInlineCodeIgnored) {
    auto r = scan_links_and_tags("See `#not-a-tag` and #real-tag");
    EXPECT_EQ(r.tags.size(), 1);
    EXPECT_EQ(r.tags[0], "real-tag");
}

TEST(Scanner, NumberOnlyTagIgnored) {
    auto r = scan_links_and_tags("#123 should not be a tag");
    EXPECT_EQ(r.tags.size(), 0);
}

TEST(Scanner, TagStartingWithNumberIgnored) {
    auto r = scan_links_and_tags("#123abc should not be a tag but #abc123 should");
    EXPECT_EQ(r.tags.size(), 1);
    EXPECT_EQ(r.tags[0], "abc123");
}

TEST(Scanner, Deduplication) {
    auto r = scan_links_and_tags("[[Note]] and [[Note]] and #tag and #tag");
    EXPECT_EQ(r.links.size(), 1);
    EXPECT_EQ(r.tags.size(), 1);
}

TEST(Scanner, FourBacktickFence) {
    auto r = scan_links_and_tags("````\n#not-a-tag\n[[not-a-link]]\n````\n#real");
    EXPECT_EQ(r.tags.size(), 1);
    EXPECT_EQ(r.tags[0], "real");
    EXPECT_EQ(r.links.size(), 0);
}

TEST(Scanner, EmptyInput) {
    auto r = scan_links_and_tags("");
    EXPECT_TRUE(r.links.empty());
    EXPECT_TRUE(r.tags.empty());
}

TEST(Scanner, WikilinkWithSpaces) {
    auto r = scan_links_and_tags("[[  Spaced Note  ]]");
    EXPECT_EQ(r.links.size(), 1);
    EXPECT_EQ(r.links[0], "Spaced Note");
}
