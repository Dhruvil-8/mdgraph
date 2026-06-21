// mdgraph — Local-First Markdown Knowledge Graph Engine
// Copyright (c) 2026 mdgraph contributors — MIT License
//
// File watcher: abstract interface + platform-specific implementations.

#pragma once

#include "mdgraph/types.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <vector>

namespace mdgraph {

// ---------------------------------------------------------------------------
// IFileWatcher — abstract interface for file system monitoring
// ---------------------------------------------------------------------------

class IFileWatcher {
public:
    virtual ~IFileWatcher() = default;

    /// Begin watching `root` for changes.  Calls `on_events` with batched
    /// events after debouncing.  This call blocks the calling thread until
    /// stop() is called from another thread.
    ///
    /// @param root       Directory to watch recursively.
    /// @param on_events  Callback invoked with a batch of debounced events.
    virtual void watch(const std::filesystem::path& root,
                       std::function<void(std::vector<FsEvent>)> on_events) = 0;

    /// Signal the watcher to stop.  Safe to call from any thread.
    virtual void stop() = 0;
};

/// Create the platform-appropriate file watcher.
/// - Windows: ReadDirectoryChangesW
/// - Linux:   inotify
std::unique_ptr<IFileWatcher> create_file_watcher();

} // namespace mdgraph
