// mdgraph — test_storage.cpp

#include "mdgraph/graph.h"
#include "mdgraph/storage.h"
#include <gtest/gtest.h>
#include <filesystem>

namespace fs = std::filesystem;
using namespace mdgraph;

class StorageTest : public ::testing::Test {
protected:
    fs::path db_dir;

    void SetUp() override {
        db_dir = fs::temp_directory_path() / "mdgraph_storage_test";
        fs::remove_all(db_dir);
        fs::create_directories(db_dir);
    }

    void TearDown() override {
        fs::remove_all(db_dir);
    }
};

TEST_F(StorageTest, RoundTrip) {
    // Build a graph
    std::vector<ParsedNote> notes;
    {
        ParsedNote n;
        n.path = "note1.md";
        n.title = "Note 1";
        n.tags = {"tag1", "tag2"};
        n.modified_at = 12345;
        n.content_hash = 9999;
        n.outbound_links = {"Note 2"};
        notes.push_back(std::move(n));
    }
    {
        ParsedNote n;
        n.path = "note2.md";
        n.title = "Note 2";
        n.tags = {"tag2", "tag3"};
        n.modified_at = 67890;
        n.content_hash = 8888;
        notes.push_back(std::move(n));
    }

    auto original = build_graph(notes);

    // Persist
    {
        Storage storage(db_dir);
        storage.persist(original);
    }

    // Load
    {
        Storage storage(db_dir);
        auto loaded = storage.load();

        EXPECT_EQ(loaded.real_note_count(), original.real_note_count());
        EXPECT_EQ(loaded.total_note_count(), original.total_note_count());
        EXPECT_EQ(loaded.edges_out.size(), original.edges_out.size());
    }
}

TEST_F(StorageTest, EmptyGraph) {
    auto empty = build_graph({});

    {
        Storage storage(db_dir);
        storage.persist(empty);
    }

    {
        Storage storage(db_dir);
        auto loaded = storage.load();
        EXPECT_EQ(loaded.total_note_count(), 0);
    }
}

TEST_F(StorageTest, IsUnchanged) {
    ParsedNote n;
    n.path = "test.md";
    n.title = "Test";
    n.content_hash = 42;

    auto g = build_graph({n});

    Storage storage(db_dir);
    storage.persist(g);

    EXPECT_TRUE(storage.is_unchanged("test.md", 42));
    EXPECT_FALSE(storage.is_unchanged("test.md", 99));
    EXPECT_FALSE(storage.is_unchanged("nonexistent.md", 42));
}
