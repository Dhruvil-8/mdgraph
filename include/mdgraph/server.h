// mdgraph — Local-First Markdown Knowledge Graph Engine
// Copyright (c) 2026 mdgraph contributors — MIT License
//
// QueryServer: Exposes the query engine via JSON-over-TCP.

#pragma once

#include "mdgraph/engine.h"
#include <atomic>
#include <thread>

namespace mdgraph {

class QueryServer {
public:
    explicit QueryServer(const Engine& engine, int port = 4242);
    ~QueryServer();

    // Disable copy/move
    QueryServer(const QueryServer&) = delete;
    QueryServer& operator=(const QueryServer&) = delete;

    /// Start the server (non-blocking, spawns background thread).
    void start();

    /// Stop the server.
    void stop();

    /// Check if the server is currently running.
    [[nodiscard]] bool is_running() const { return running_.load(); }

    /// Run the server loop synchronously (blocks calling thread).
    void run();

private:
    const Engine&      engine_;
    int                port_;
    std::atomic<bool>  running_{false};
    std::thread        server_thread_;
#ifdef _WIN32
    uintptr_t          server_fd_ = ~0ULL; // INVALID_SOCKET
#else
    int                server_fd_ = -1;
#endif

    void handle_client(int client_fd);
};

} // namespace mdgraph
