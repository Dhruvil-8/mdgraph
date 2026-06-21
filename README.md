# mdgraph

**A local-first, high-performance personal knowledge graph engine.**

mdgraph is a fast, embedded graph database engine optimized for managing local Markdown notes. It parses files, maps connections, and serves complex graph queries in microseconds.

> [!NOTE]
> **Disclaimer**: This is an AI-generated codebase created in collaboration with Antigravity to explore C++20 design patterns, local storage optimization, and high-performance graph processing.

## What It Does

- 🔍 **Recursively indexes** a directory of Markdown files
- 📊 **Builds an in-memory graph** using a cache-friendly CSR (Compressed Sparse Row) layout
- 🔗 **Extracts** wikilinks (`[[like this]]`), tags (`#tag`), frontmatter metadata, and titles
- 💾 **Persists to LMDB** so startup is a fast load, not a full re-parse
- 👁️ **Watches for changes** and incrementally updates without full rebuild
- ⚡ **Queries in microseconds** with composable filters

## Quick Start

### Prerequisites

- C++20 compiler (GCC 12+, Clang 15+, or MSVC 2022+)
- CMake 3.20+
- [vcpkg](https://github.com/microsoft/vcpkg) package manager
- Ninja build system (recommended)

### Build

```bash
# Set vcpkg root
export VCPKG_ROOT=/path/to/vcpkg   # Linux/macOS
set VCPKG_ROOT=C:\vcpkg             # Windows

# Configure and build
cmake --preset debug
cmake --build --preset debug

# Run tests
ctest --preset debug
```

### Usage

```bash
# Index a vault
mdgraph index ~/notes

# Query: find notes linked to "Project X" tagged "urgent" modified in last 2 days
mdgraph query ~/notes --linked-to "Project X" --tag urgent --modified-within 2d

# Watch for live changes
mdgraph watch ~/notes

# Show vault statistics
mdgraph stats ~/notes

# Find unresolved wikilinks (phantom notes)
mdgraph phantom ~/notes
```

### Query Options

| Flag | Description | Example |
|------|-------------|---------|
| `--linked-to` | Backlinks to a note | `--linked-to "Project X"` |
| `--linked-from` | Forward links from a note | `--linked-from "Index"` |
| `--tag` | Filter by tag | `--tag urgent` |
| `--modified-within` | Recent modifications | `--modified-within 2d` |
| `--title` | Title substring search | `--title "meeting"` |
| `--phantom` | Only unresolved links | `--phantom` |
| `--format` | Output format | `--format json` |

## Architecture

```
┌─────────────────────┐
│   CLI / Query API   │
└──────────┬──────────┘
           │
┌──────────▼──────────┐
│   Query Engine      │  composable filter pipeline
└──────────┬──────────┘
           │
┌──────────▼──────────┐
│ In-Memory Graph     │  CSR layout, cache-friendly
└──────┬────────┬─────┘
       │        │
┌──────▼──┐  ┌──▼────────────┐
│  LMDB   │  │ File Watcher  │
│  Store  │  │ (Win32/inotify)│
└─────────┘  └───────────────┘
       │        │
┌──────▼────────▼─────┐
│  Markdown Parser    │  MD4C + custom scanner
└──────────┬──────────┘
           │
┌──────────▼──────────┐
│  File Walker        │  std::filesystem
└─────────────────────┘
```

## Why C++?

Lexical analysis, file system monitoring, and graph traversal are computationally intensive. C++ lets us build cache-friendly data structures (CSR graph, flat hash maps) that can query millions of relations in microseconds. Key decisions:

- **CSR graph layout** — contiguous memory, no pointer chasing
- **LMDB** — memory-mapped B+tree, zero-copy reads, no compaction
- **ankerl::unordered_dense** — open-addressing hash map with vector storage
- **XXH3** — fastest hash function for content change detection
- **RCU concurrency** — lock-free reads via atomic `shared_ptr` swap

## Tech Stack

| Component | Library | Why |
|-----------|---------|-----|
| Markdown parsing | MD4C | Fast SAX-style C parser |
| Persistence | LMDB | Zero-copy reads, memory-mapped |
| Hashing | xxHash (XXH3) | Fastest content hashing |
| Hash maps | ankerl::unordered_dense | Cache-friendly open addressing |
| CLI | CLI11 | Header-only, composable subcommands |
| Testing | GoogleTest | Industry standard |
| Build | CMake + Ninja + vcpkg | Reproducible cross-platform builds |

## License

MIT — see [LICENSE](LICENSE).