// mdgraph — test_server.cpp

#include "mdgraph/server.h"
#include "mdgraph/engine.h"
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <thread>
#include <chrono>
#include <nlohmann/json.hpp>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
#define close_socket closesocket
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
using socket_t = int;
#define close_socket close
#define INVALID_SOCKET -1
#endif

namespace fs = std::filesystem;
using namespace mdgraph;

class ServerAndIncrementalTest : public ::testing::Test {
protected:
    fs::path vault_dir;
    fs::path db_dir;

    void SetUp() override {
        vault_dir = fs::temp_directory_path() / "mdgraph_test_vault";
        db_dir = fs::temp_directory_path() / "mdgraph_test_db";
        fs::remove_all(vault_dir);
        fs::remove_all(db_dir);
        fs::create_directories(vault_dir);
        fs::create_directories(db_dir);

#ifdef _WIN32
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
    }

    void TearDown() override {
        fs::remove_all(vault_dir);
        fs::remove_all(db_dir);
#ifdef _WIN32
        WSACleanup();
#endif
    }

    void write_file(const std::string& rel_path, const std::string& content) {
        fs::path full = vault_dir / rel_path;
        fs::create_directories(full.parent_path());
        std::ofstream ofs(full, std::ios::binary);
        ofs << content;
    }

    std::string send_query(int port, const std::string& query_json) {
        socket_t client_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (client_fd == INVALID_SOCKET) return "";

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = inet_addr("127.0.0.1");
        addr.sin_port = htons(static_cast<uint16_t>(port));

        if (connect(client_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            close_socket(client_fd);
            return "";
        }

        std::string request = query_json + "\n";
        send(client_fd, request.data(), static_cast<int>(request.size()), 0);

        std::string response;
        char buf[1024];
        while (true) {
            int n = recv(client_fd, buf, sizeof(buf) - 1, 0);
            if (n <= 0) break;
            buf[n] = '\0';
            response.append(buf, static_cast<size_t>(n));
        }
        close_socket(client_fd);
        return response;
    }
};

TEST_F(ServerAndIncrementalTest, IncrementalIndex) {
    write_file("note1.md", "---\ntags: [tag1]\n---\n# Note 1\nSee [[note2]]");
    write_file("note2.md", "# Note 2");

    {
        Engine engine(vault_dir, db_dir);
        engine.index();
        auto stats = engine.stats();
        EXPECT_EQ(stats.real_notes, 2);
        EXPECT_EQ(stats.total_links, 1);
    }

    // Modify note1.md to remove link and change tag, sleep slightly to ensure file mtime update
    std::this_thread::sleep_for(std::chrono::seconds(1));
    write_file("note1.md", "---\ntags: [tag2]\n---\n# Note 1 modified");

    {
        // Warm startup - should load from DB
        Engine engine(vault_dir, db_dir);
        auto stats = engine.stats();
        EXPECT_EQ(stats.real_notes, 2);

        // Perform incremental index
        engine.index();
        auto stats2 = engine.stats();
        EXPECT_EQ(stats2.real_notes, 2);
        EXPECT_EQ(stats2.total_links, 0); // link was removed

        // Query the new tag
        auto results = engine.query().with_tag("tag2").execute_notes();
        ASSERT_EQ(results.size(), 1);
        EXPECT_EQ(results[0]->title, "Note 1 modified");
    }
}

TEST_F(ServerAndIncrementalTest, QueryServerTCP) {
    write_file("project_x.md", "---\ntags: [urgent]\n---\n# Project X");
    
    Engine engine(vault_dir, db_dir);
    engine.index();

    int port = 4545;
    QueryServer server(engine, port);
    server.start();

    // Give server thread a moment to bind and listen
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    ASSERT_TRUE(server.is_running());

    std::string response = send_query(port, "{\"query\": {\"with_tag\": \"urgent\"}}");
    server.stop();

    ASSERT_FALSE(response.empty());
    
    auto res_json = nlohmann::json::parse(response);
    EXPECT_EQ(res_json["status"], "success");
    ASSERT_TRUE(res_json.contains("results"));
    EXPECT_EQ(res_json["results"].size(), 1);
    EXPECT_EQ(res_json["results"][0]["title"], "Project X");
}
