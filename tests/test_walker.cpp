// mdgraph — test_walker.cpp

#include "mdgraph/walker.h"
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <algorithm>

namespace fs = std::filesystem;

class WalkerTest : public ::testing::Test {
protected:
    fs::path test_dir;

    void SetUp() override {
        test_dir = fs::temp_directory_path() / "mdgraph_walker_test";
        fs::remove_all(test_dir);
        fs::create_directories(test_dir);
    }

    void TearDown() override {
        fs::remove_all(test_dir);
    }

    void create_file(const fs::path& rel_path, const std::string& content = "# Test") {
        auto full = test_dir / rel_path;
        fs::create_directories(full.parent_path());
        std::ofstream ofs(full);
        ofs << content;
    }
};

TEST_F(WalkerTest, FindsMarkdownFiles) {
    create_file("note1.md");
    create_file("note2.md");
    create_file("readme.txt"); // should be ignored

    auto results = mdgraph::walk_vault(test_dir);
    EXPECT_EQ(results.size(), 2);
}

TEST_F(WalkerTest, RecursiveDiscovery) {
    create_file("top.md");
    create_file("sub/nested.md");
    create_file("sub/deep/deeper.md");

    auto results = mdgraph::walk_vault(test_dir);
    EXPECT_EQ(results.size(), 3);
}

TEST_F(WalkerTest, IgnoresGitDir) {
    create_file("note.md");
    create_file(".git/HEAD", "ref: refs/heads/main");

    auto results = mdgraph::walk_vault(test_dir);
    EXPECT_EQ(results.size(), 1);
}

TEST_F(WalkerTest, IgnoresObsidianDir) {
    create_file("note.md");
    create_file(".obsidian/config.json", "{}");

    auto results = mdgraph::walk_vault(test_dir);
    EXPECT_EQ(results.size(), 1);
}

TEST_F(WalkerTest, CustomIgnorePatterns) {
    create_file("note.md");
    create_file("drafts/draft.md");

    auto results = mdgraph::walk_vault(test_dir, {"drafts"});
    EXPECT_EQ(results.size(), 1);
}

TEST_F(WalkerTest, EmptyDirectory) {
    auto results = mdgraph::walk_vault(test_dir);
    EXPECT_TRUE(results.empty());
}

TEST_F(WalkerTest, RelativePaths) {
    create_file("folder/note.md");

    auto results = mdgraph::walk_vault(test_dir);
    ASSERT_EQ(results.size(), 1);
    EXPECT_EQ(results[0].generic_string(), "folder/note.md");
}

TEST_F(WalkerTest, SortedOutput) {
    create_file("z_note.md");
    create_file("a_note.md");
    create_file("m_note.md");

    auto results = mdgraph::walk_vault(test_dir);
    EXPECT_TRUE(std::is_sorted(results.begin(), results.end()));
}
