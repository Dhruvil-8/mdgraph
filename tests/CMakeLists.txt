# ===========================================================================
# mdgraph — Tests
# ===========================================================================

set(TEST_SOURCES
    test_frontmatter.cpp
    test_scanner.cpp
    test_parser.cpp
    test_walker.cpp
    test_graph.cpp
    test_storage.cpp
    test_query.cpp
    test_watcher.cpp
    test_server.cpp
)

add_executable(mdgraph_tests ${TEST_SOURCES})

target_link_libraries(mdgraph_tests PRIVATE
    mdgraph_lib
    GTest::gtest_main
)

# Copy test fixtures to build dir
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/fixtures
     DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

include(GoogleTest)
gtest_discover_tests(mdgraph_tests
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
