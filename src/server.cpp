// mdgraph — Local-First Markdown Knowledge Graph Engine
// Copyright (c) 2026 mdgraph contributors — MIT License

#include "mdgraph/server.h"
#include "mdgraph/query.h"

#include <nlohmann/json.hpp>

#include <iostream>
#include <sstream>
#include <vector>
#include <chrono>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
#define close_socket closesocket
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
using socket_t = int;
#define close_socket close
#define INVALID_SOCKET -1
#endif

namespace mdgraph {

namespace {

std::chrono::seconds parse_duration_str(const std::string& s) {
    if (s.empty()) return std::chrono::seconds(0);
    char unit = s.back();
    if (unit == 'd' || unit == 'h' || unit == 'm' || unit == 's') {
        std::string val_str = s.substr(0, s.size() - 1);
        try {
            long long val = std::stoll(val_str);
            if (unit == 'd') return std::chrono::seconds(val * 24 * 3600);
            if (unit == 'h') return std::chrono::seconds(val * 3600);
            if (unit == 'm') return std::chrono::seconds(val * 60);
            if (unit == 's') return std::chrono::seconds(val);
        } catch (...) {
            // fallback
        }
    }
    try {
        return std::chrono::seconds(std::stoll(s));
    } catch (...) {
        return std::chrono::seconds(0);
    }
}

} // anonymous namespace

QueryServer::QueryServer(const Engine& engine, int port)
    : engine_(engine), port_(port)
{
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    server_fd_ = INVALID_SOCKET;
#else
    server_fd_ = -1;
#endif
}

QueryServer::~QueryServer() {
    stop();
#ifdef _WIN32
    WSACleanup();
#endif
}

void QueryServer::start() {
    if (running_.load()) return;
    running_.store(true);
    server_thread_ = std::thread(&QueryServer::run, this);
}

void QueryServer::stop() {
    if (!running_.load()) return;
    running_.store(false);

    // Close socket to unblock accept()
    if (server_fd_ != static_cast<decltype(server_fd_)>(INVALID_SOCKET)) {
        close_socket(server_fd_);
        server_fd_ = INVALID_SOCKET;
    }

    if (server_thread_.joinable()) {
        server_thread_.join();
    }
}

void QueryServer::run() {
    socket_t listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd == INVALID_SOCKET) {
        running_.store(false);
        return;
    }

    // Allow address reuse
    int opt = 1;
#ifdef _WIN32
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));
#else
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    server_fd_ = listen_fd;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    addr.sin_port = htons(static_cast<uint16_t>(port_));

    if (bind(listen_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        close_socket(listen_fd);
        server_fd_ = INVALID_SOCKET;
        running_.store(false);
        std::cerr << "[Server] Failed to bind to port " << port_ << std::endl;
        return;
    }

    if (listen(listen_fd, 10) < 0) {
        close_socket(listen_fd);
        server_fd_ = INVALID_SOCKET;
        running_.store(false);
        return;
    }

    std::cout << "[Server] Query server listening on 127.0.0.1:" << port_ << std::endl;

    while (running_.load()) {
        sockaddr_in client_addr{};
#ifdef _WIN32
        int client_len = sizeof(client_addr);
#else
        socklen_t client_len = sizeof(client_addr);
#endif
        socket_t client_fd = accept(listen_fd, reinterpret_cast<sockaddr*>(&client_addr), &client_len);
        if (client_fd == INVALID_SOCKET) {
            break;
        }

        handle_client(static_cast<int>(client_fd));
    }

    if (listen_fd != INVALID_SOCKET) {
        close_socket(listen_fd);
    }
    server_fd_ = INVALID_SOCKET;
    running_.store(false);
}

void QueryServer::handle_client(int client_fd) {
    std::string request_str;
    char buf[1024];
    bool newline_found = false;

    // Read until newline or EOF
    while (running_.load()) {
        int n = recv(static_cast<socket_t>(client_fd), buf, sizeof(buf) - 1, 0);
        if (n <= 0) break;
        buf[n] = '\0';
        request_str.append(buf, static_cast<size_t>(n));

        if (request_str.find('\n') != std::string::npos) {
            newline_found = true;
            break;
        }
    }

    if (!newline_found && request_str.empty()) {
        close_socket(static_cast<socket_t>(client_fd));
        return;
    }

    // Process first line
    std::string line;
    std::size_t nl = request_str.find('\n');
    if (nl != std::string::npos) {
        line = request_str.substr(0, nl);
    } else {
        line = request_str;
    }

    // Strip carriage return if present
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }

    nlohmann::json response_json;
    try {
        auto req = nlohmann::json::parse(line);
        if (req.contains("query")) {
            auto q_obj = req["query"];
            Query q = engine_.query();

            if (q_obj.contains("linked_to")) {
                q.linked_to(q_obj["linked_to"].get<std::string>());
            }
            if (q_obj.contains("linked_from")) {
                q.linked_from(q_obj["linked_from"].get<std::string>());
            }
            if (q_obj.contains("with_tag")) {
                q.with_tag(q_obj["with_tag"].get<std::string>());
            }
            if (q_obj.contains("without_tag")) {
                q.without_tag(q_obj["without_tag"].get<std::string>());
            }
            if (q_obj.contains("modified_within")) {
                auto dur = parse_duration_str(q_obj["modified_within"].get<std::string>());
                q.modified_within(dur);
            }
            if (q_obj.contains("title_contains")) {
                q.title_contains(q_obj["title_contains"].get<std::string>());
            }
            if (q_obj.contains("is_phantom")) {
                if (q_obj["is_phantom"].get<bool>()) {
                    q.only_phantoms();
                } else {
                    q.only_real();
                }
            }

            auto notes = q.execute_notes();
            auto results = nlohmann::json::array();
            for (const auto* note : notes) {
                nlohmann::json n_json;
                n_json["path"] = note->path;
                n_json["title"] = note->title;
                n_json["tags"] = note->tags;
                n_json["modified_at"] = note->modified_at;
                results.push_back(std::move(n_json));
            }
            response_json["status"] = "success";
            response_json["results"] = results;
        } else {
            response_json["status"] = "error";
            response_json["message"] = "Missing 'query' field";
        }
    } catch (const std::exception& e) {
        response_json["status"] = "error";
        response_json["message"] = std::string("JSON Parse/Execution error: ") + e.what();
    }

    std::string response_str = response_json.dump() + "\n";
    send(static_cast<socket_t>(client_fd), response_str.data(), static_cast<int>(response_str.size()), 0);
    close_socket(static_cast<socket_t>(client_fd));
}

} // namespace mdgraph
