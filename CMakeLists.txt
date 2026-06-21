# ===========================================================================
# mdgraph — Local-First Markdown Knowledge Graph Engine
# Root CMakeLists.txt
# ===========================================================================
cmake_minimum_required(VERSION 3.20)

project(mdgraph
    VERSION 0.1.0
    DESCRIPTION "Local-first, high-performance Markdown knowledge graph engine"
    LANGUAGES CXX C
)

# ---------------------------------------------------------------------------
# Global settings
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ---------------------------------------------------------------------------
# Dependencies (via vcpkg)
# ---------------------------------------------------------------------------
find_package(md4c CONFIG REQUIRED)
find_package(unofficial-lmdb CONFIG REQUIRED)
find_package(xxHash CONFIG REQUIRED)
find_package(unordered_dense CONFIG REQUIRED)
find_package(CLI11 CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

# ---------------------------------------------------------------------------
# Core library (everything except main.cpp)
# ---------------------------------------------------------------------------
set(MDGRAPH_LIB_SOURCES
    src/walker.cpp
    src/frontmatter.cpp
    src/scanner.cpp
    src/parser.cpp
    src/graph.cpp
    src/storage.cpp
    src/query.cpp
    src/engine.cpp
    src/server.cpp
)

# Platform-specific watcher
if(WIN32)
    list(APPEND MDGRAPH_LIB_SOURCES src/watcher_win32.cpp)
else()
    list(APPEND MDGRAPH_LIB_SOURCES src/watcher_inotify.cpp)
endif()

add_library(mdgraph_lib STATIC ${MDGRAPH_LIB_SOURCES})

target_include_directories(mdgraph_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(mdgraph_lib PUBLIC
    md4c::md4c
    unofficial::lmdb::lmdb
    xxHash::xxhash
    unordered_dense::unordered_dense
    nlohmann_json::nlohmann_json
)

# Link Windows-specific libraries for the file watcher and socket API
if(WIN32)
    target_link_libraries(mdgraph_lib PRIVATE shlwapi ws2_32)
endif()

# ---------------------------------------------------------------------------
# CLI executable
# ---------------------------------------------------------------------------
add_executable(mdgraph src/main.cpp)

target_link_libraries(mdgraph PRIVATE
    mdgraph_lib
    CLI11::CLI11
)

# ---------------------------------------------------------------------------
# Tests (GoogleTest)
# ---------------------------------------------------------------------------
option(MDGRAPH_BUILD_TESTS "Build unit tests" ON)

if(MDGRAPH_BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)
    add_subdirectory(tests)
endif()

# ---------------------------------------------------------------------------
# Benchmark / tools
# ---------------------------------------------------------------------------
option(MDGRAPH_BUILD_TOOLS "Build benchmark and generator tools" ON)

if(MDGRAPH_BUILD_TOOLS)
    add_executable(gen_vault tools/gen_vault.cpp)
    target_link_libraries(gen_vault PRIVATE mdgraph_lib)
endif()

# ---------------------------------------------------------------------------
# Install
# ---------------------------------------------------------------------------
install(TARGETS mdgraph RUNTIME DESTINATION bin)
install(DIRECTORY include/mdgraph DESTINATION include)
