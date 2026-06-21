// mdgraph — test_frontmatter.cpp

#include "mdgraph/frontmatter.h"
#include <gtest/gtest.h>

using namespace mdgraph;

TEST(Frontmatter, BasicScalar) {
    auto [data, body_start] = parse_frontmatter(
        "---\ntitle: Hello World\nauthor: Alice\n---\nBody text here.");

    EXPECT_EQ(data.size(), 2);
    ASSERT_TRUE(data.count("title"));
    EXPECT_EQ(data["title"][0], "Hello World");
    ASSERT_TRUE(data.count("author"));
    EXPECT_EQ(data["author"][0], "Alice");
    EXPECT_GT(body_start, 0u);
}

TEST(Frontmatter, FlowSequence) {
    auto [data, body_start] = parse_frontmatter(
        "---\ntags: [alpha, beta, gamma]\n---\nBody");

    ASSERT_TRUE(data.count("tags"));
    EXPECT_EQ(data["tags"].size(), 3);
    EXPECT_EQ(data["tags"][0], "alpha");
    EXPECT_EQ(data["tags"][1], "beta");
    EXPECT_EQ(data["tags"][2], "gamma");
}

TEST(Frontmatter, QuotedValues) {
    auto [data, _] = parse_frontmatter(
        "---\ntitle: \"Hello World\"\nauthor: 'Bob'\n---\n");

    ASSERT_TRUE(data.count("title"));
    EXPECT_EQ(data["title"][0], "Hello World");
    ASSERT_TRUE(data.count("author"));
    EXPECT_EQ(data["author"][0], "Bob");
}

TEST(Frontmatter, QuotedFlowItems) {
    auto [data, _] = parse_frontmatter(
        "---\ntags: [\"alpha\", 'beta', gamma]\n---\n");

    ASSERT_TRUE(data.count("tags"));
    EXPECT_EQ(data["tags"].size(), 3);
    EXPECT_EQ(data["tags"][0], "alpha");
    EXPECT_EQ(data["tags"][1], "beta");
    EXPECT_EQ(data["tags"][2], "gamma");
}

TEST(Frontmatter, NoFrontmatter) {
    auto [data, body_start] = parse_frontmatter("# Just a heading\nBody");

    EXPECT_TRUE(data.empty());
    EXPECT_EQ(body_start, 0u);
}

TEST(Frontmatter, EmptyContent) {
    auto [data, body_start] = parse_frontmatter("");
    EXPECT_TRUE(data.empty());
    EXPECT_EQ(body_start, 0u);
}

TEST(Frontmatter, UnclosedFrontmatter) {
    auto [data, body_start] = parse_frontmatter(
        "---\ntitle: Hello\nNo closing delimiter");

    EXPECT_TRUE(data.empty());
    EXPECT_EQ(body_start, 0u);
}

TEST(Frontmatter, EmptyFrontmatter) {
    auto [data, body_start] = parse_frontmatter("---\n---\nBody");

    EXPECT_TRUE(data.empty());
    EXPECT_GT(body_start, 0u);
}

TEST(Frontmatter, DotDotDotClosing) {
    auto [data, body_start] = parse_frontmatter(
        "---\ntitle: Test\n...\nBody");

    ASSERT_TRUE(data.count("title"));
    EXPECT_EQ(data["title"][0], "Test");
}

TEST(Frontmatter, BodyStartCorrect) {
    std::string content = "---\ntitle: Test\n---\nThe body starts here.";
    auto [data, body_start] = parse_frontmatter(content);

    EXPECT_EQ(content.substr(body_start), "The body starts here.");
}
