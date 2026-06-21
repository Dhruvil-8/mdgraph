// mdgraph — test_query.cpp

#include "mdgraph/graph.h"
#include "mdgraph/query.h"
#include <gtest/gtest.h>
#include <chrono>

using namespace mdgraph;

class QueryTest : public ::testing::Test {
protected:
    CsrGraph graph;

    void SetUp() override {
        // Build a test graph:
        //   A --links--> B, C
        //   B --links--> C
        //   D --links--> A
        //
        // Tags: A={urgent,work}, B={urgent}, C={personal}, D={work}
        auto now = std::chrono::system_clock::now();
        auto epoch = std::chrono::duration_cast<std::chrono::seconds>(
                         now.time_since_epoch()).count();

        std::vector<ParsedNote> notes;

        {
            ParsedNote n;
            n.path = "a.md"; n.title = "Project X";
            n.tags = {"urgent", "work"};
            n.outbound_links = {"B", "C"};
            n.modified_at = static_cast<Timestamp>(epoch); // just modified
            notes.push_back(std::move(n));
        }
        {
            ParsedNote n;
            n.path = "b.md"; n.title = "B";
            n.tags = {"urgent"};
            n.outbound_links = {"C"};
            n.modified_at = static_cast<Timestamp>(epoch - 3600); // 1 hour ago
            notes.push_back(std::move(n));
        }
        {
            ParsedNote n;
            n.path = "c.md"; n.title = "C";
            n.tags = {"personal"};
            n.modified_at = static_cast<Timestamp>(epoch - 86400 * 5); // 5 days ago
            notes.push_back(std::move(n));
        }
        {
            ParsedNote n;
            n.path = "d.md"; n.title = "D";
            n.tags = {"work"};
            n.outbound_links = {"Project X"};
            n.modified_at = static_cast<Timestamp>(epoch - 86400); // 1 day ago
            notes.push_back(std::move(n));
        }

        graph = build_graph(notes);
    }
};

TEST_F(QueryTest, AllNotes) {
    auto results = Query(graph).only_real().execute();
    EXPECT_EQ(results.size(), 4);
}

TEST_F(QueryTest, WithTag) {
    auto results = Query(graph).with_tag("urgent").execute();
    EXPECT_EQ(results.size(), 2); // A and B
}

TEST_F(QueryTest, LinkedTo) {
    // Backlinks to "Project X" (a.md)
    auto results = Query(graph).linked_to("Project X").execute();
    EXPECT_EQ(results.size(), 1); // D links to Project X
}

TEST_F(QueryTest, LinkedFrom) {
    // Forward links from Project X (a.md)
    auto results = Query(graph).linked_from("Project X").execute();
    EXPECT_EQ(results.size(), 2); // B and C
}

TEST_F(QueryTest, ProjectXQuery) {
    // "Find all notes linked to 'Project X' that are tagged with 'Urgent'
    //  and updated in the last 2 days"
    auto results = Query(graph)
        .linked_to("Project X")
        .with_tag("work")     // D has "work"
        .modified_within(std::chrono::seconds(86400 * 2))
        .execute();

    EXPECT_EQ(results.size(), 1); // Only D (links to Project X, tagged work, modified 1d ago)
}

TEST_F(QueryTest, ModifiedWithin) {
    auto results = Query(graph)
        .modified_within(std::chrono::seconds(7200))  // last 2 hours
        .execute();

    // A (just now) and B (1 hour ago) should match
    EXPECT_EQ(results.size(), 2);
}

TEST_F(QueryTest, ChainedFilters) {
    auto results = Query(graph)
        .with_tag("urgent")
        .modified_within(std::chrono::seconds(7200))
        .execute();

    // A and B are tagged urgent, both modified within 2h
    EXPECT_EQ(results.size(), 2);
}

TEST_F(QueryTest, WithoutTag) {
    auto results = Query(graph)
        .without_tag("urgent")
        .only_real()
        .execute();

    EXPECT_EQ(results.size(), 2); // C and D
}

TEST_F(QueryTest, TitleContains) {
    auto results = Query(graph)
        .title_contains("project")
        .execute();

    EXPECT_EQ(results.size(), 1);
}

TEST_F(QueryTest, PhantomQuery) {
    // Our graph shouldn't have phantoms because all links resolve
    auto results = Query(graph).only_phantoms().execute();
    EXPECT_EQ(results.size(), 0);
}

TEST_F(QueryTest, EmptyResult) {
    auto results = Query(graph)
        .with_tag("nonexistent-tag")
        .execute();

    EXPECT_TRUE(results.empty());
}

TEST_F(QueryTest, NonexistentNote) {
    auto results = Query(graph)
        .linked_to("Nonexistent Note")
        .execute();

    EXPECT_TRUE(results.empty());
}

TEST_F(QueryTest, ExecuteNotes) {
    auto results = Query(graph).with_tag("urgent").execute_notes();
    EXPECT_EQ(results.size(), 2);
    for (const auto* note : results) {
        EXPECT_NE(note, nullptr);
    }
}
