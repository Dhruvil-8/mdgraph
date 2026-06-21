// mdgraph — watcher_inotify.cpp
// Module 5: Linux file watcher using inotify.
// Only compiled on Linux.

#ifndef _WIN32

#include "mdgraph/watcher.h"

#ifdef __linux__
#include <sys/inotify.h>
#include <poll.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace mdgraph {

class InotifyWatcher : public IFileWatcher {
public:
    ~InotifyWatcher() override {
        stop();
        if (inotify_fd_ >= 0) close(inotify_fd_);
    }

    void watch(const std::filesystem::path& root,
               std::function<void(std::vector<FsEvent>)> on_events) override
    {
        namespace fs = std::filesystem;

        running_.store(true);
        root_ = fs::canonical(root);

        inotify_fd_ = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
        if (inotify_fd_ < 0) {
            throw std::runtime_error("InotifyWatcher: inotify_init1 failed");
        }

        // Add watches recursively
        add_watch_recursive(root_);

        // Event loop
        constexpr size_t BUF_SIZE = 4096 * (sizeof(inotify_event) + 256);
        std::vector<char> buffer(BUF_SIZE);

        std::vector<FsEvent> pending_events;
        auto last_event_time = std::chrono::steady_clock::now();
        constexpr auto DEBOUNCE_MS = std::chrono::milliseconds(300);

        while (running_.load()) {
            struct pollfd pfd;
            pfd.fd = inotify_fd_;
            pfd.events = POLLIN;
            pfd.revents = 0;

            int ret = poll(&pfd, 1, 100); // 100ms timeout
            if (ret < 0) break;

            if (ret > 0 && (pfd.revents & POLLIN)) {
                ssize_t len = read(inotify_fd_, buffer.data(), BUF_SIZE);
                if (len <= 0) continue;

                size_t offset = 0;
                while (offset < static_cast<size_t>(len)) {
                    auto* event = reinterpret_cast<inotify_event*>(buffer.data() + offset);

                    if (event->len > 0) {
                        std::string name(event->name);
                        auto wd_it = wd_to_path_.find(event->wd);
                        if (wd_it != wd_to_path_.end()) {
                            fs::path full_path = wd_it->second / name;
                            std::string ext = full_path.extension().string();
                            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

                            // Handle new directories
                            if ((event->mask & IN_CREATE) && (event->mask & IN_ISDIR)) {
                                add_watch_recursive(full_path);
                            }

                            if (ext == ".md") {
                                FsEvent ev;
                                ev.path = fs::relative(full_path, root_);

                                if (event->mask & IN_CREATE)
                                    ev.type = FsEvent::Type::Created;
                                else if (event->mask & IN_DELETE)
                                    ev.type = FsEvent::Type::Deleted;
                                else if (event->mask & (IN_MODIFY | IN_CLOSE_WRITE))
                                    ev.type = FsEvent::Type::Modified;
                                else if (event->mask & IN_MOVED_FROM) {
                                    ev.type = FsEvent::Type::Renamed;
                                    ev.old_path = ev.path;
                                    rename_cookies_[event->cookie] = pending_events.size();
                                } else if (event->mask & IN_MOVED_TO) {
                                    auto cookie_it = rename_cookies_.find(event->cookie);
                                    if (cookie_it != rename_cookies_.end()) {
                                        pending_events[cookie_it->second].path = ev.path;
                                        rename_cookies_.erase(cookie_it);
                                        goto skip_push;
                                    }
                                    ev.type = FsEvent::Type::Created;
                                }

                                pending_events.push_back(std::move(ev));
                                skip_push:;
                            }
                        }
                    }

                    offset += sizeof(inotify_event) + event->len;
                }

                last_event_time = std::chrono::steady_clock::now();
            }

            // Debounce
            if (!pending_events.empty()) {
                auto elapsed = std::chrono::steady_clock::now() - last_event_time;
                if (elapsed >= DEBOUNCE_MS) {
                    on_events(std::move(pending_events));
                    pending_events.clear();
                    rename_cookies_.clear();
                }
            }
        }

        if (!pending_events.empty()) {
            on_events(std::move(pending_events));
        }
    }

    void stop() override {
        running_.store(false);
    }

private:
    void add_watch_recursive(const std::filesystem::path& dir) {
        namespace fs = std::filesystem;
        int wd = inotify_add_watch(inotify_fd_, dir.c_str(),
                                   IN_CREATE | IN_DELETE | IN_MODIFY |
                                   IN_CLOSE_WRITE | IN_MOVED_FROM | IN_MOVED_TO);
        if (wd >= 0) {
            wd_to_path_[wd] = dir;
        }

        for (const auto& entry : fs::directory_iterator(dir)) {
            if (entry.is_directory()) {
                std::string name = entry.path().filename().string();
                if (name != ".git" && name != ".obsidian" && name != ".mdgraph") {
                    add_watch_recursive(entry.path());
                }
            }
        }
    }

    std::atomic<bool> running_{false};
    std::filesystem::path root_;
    int inotify_fd_ = -1;
    std::map<int, std::filesystem::path> wd_to_path_;
    std::map<uint32_t, size_t> rename_cookies_;
};

std::unique_ptr<IFileWatcher> create_file_watcher() {
    return std::make_unique<InotifyWatcher>();
}

} // namespace mdgraph

#else
// Non-Linux, non-Windows: stub
namespace mdgraph {
std::unique_ptr<IFileWatcher> create_file_watcher() {
    throw std::runtime_error("File watching not supported on this platform");
}
} // namespace mdgraph
#endif // __linux__

#endif // !_WIN32
