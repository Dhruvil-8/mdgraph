// mdgraph — watcher_win32.cpp
// Module 5: Windows file watcher using ReadDirectoryChangesW.

#ifdef _WIN32

#include "mdgraph/watcher.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>

namespace mdgraph {

class Win32Watcher : public IFileWatcher {
public:
    void watch(const std::filesystem::path& root,
               std::function<void(std::vector<FsEvent>)> on_events) override
    {
        namespace fs = std::filesystem;

        running_.store(true);
        root_ = fs::canonical(root);

        HANDLE hDir = CreateFileW(
            root_.wstring().c_str(),
            FILE_LIST_DIRECTORY,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr,
            OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,
            nullptr
        );

        if (hDir == INVALID_HANDLE_VALUE) {
            throw std::runtime_error("Win32Watcher: cannot open directory");
        }

        dir_handle_ = hDir;

        // Create event for overlapped I/O
        HANDLE hEvent = CreateEvent(nullptr, TRUE, FALSE, nullptr);
        OVERLAPPED overlapped = {};
        overlapped.hEvent = hEvent;

        constexpr DWORD BUF_SIZE = 32768;
        std::vector<BYTE> buffer(BUF_SIZE);

        // Debounce state
        std::vector<FsEvent> pending_events;
        auto last_event_time = std::chrono::steady_clock::now();
        constexpr auto DEBOUNCE_MS = std::chrono::milliseconds(300);

        while (running_.load()) {
            DWORD bytes_returned = 0;

            BOOL ok = ReadDirectoryChangesW(
                hDir,
                buffer.data(),
                BUF_SIZE,
                TRUE,   // watch subtree
                FILE_NOTIFY_CHANGE_FILE_NAME |
                FILE_NOTIFY_CHANGE_DIR_NAME  |
                FILE_NOTIFY_CHANGE_LAST_WRITE |
                FILE_NOTIFY_CHANGE_SIZE,
                nullptr,
                &overlapped,
                nullptr
            );

            if (!ok) break;

            // Wait with timeout for debouncing
            DWORD wait_result = WaitForSingleObject(hEvent, 100);

            if (wait_result == WAIT_OBJECT_0) {
                if (!GetOverlappedResult(hDir, &overlapped, &bytes_returned, FALSE))
                    break;

                ResetEvent(hEvent);

                if (bytes_returned > 0) {
                    auto* fni = reinterpret_cast<FILE_NOTIFY_INFORMATION*>(buffer.data());

                    do {
                        std::wstring wname(fni->FileName,
                                           fni->FileNameLength / sizeof(WCHAR));
                        fs::path changed_path = root_ / wname;

                        // Only care about .md files
                        std::string ext = changed_path.extension().string();
                        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

                        if (ext == ".md") {
                            FsEvent ev;
                            ev.path = fs::relative(changed_path, root_);

                            switch (fni->Action) {
                                case FILE_ACTION_ADDED:
                                    ev.type = FsEvent::Type::Created;
                                    break;
                                case FILE_ACTION_REMOVED:
                                    ev.type = FsEvent::Type::Deleted;
                                    break;
                                case FILE_ACTION_MODIFIED:
                                    ev.type = FsEvent::Type::Modified;
                                    break;
                                case FILE_ACTION_RENAMED_OLD_NAME:
                                    ev.type = FsEvent::Type::Renamed;
                                    ev.old_path = ev.path;
                                    break;
                                case FILE_ACTION_RENAMED_NEW_NAME:
                                    // Try to pair with the previous RENAMED_OLD_NAME
                                    if (!pending_events.empty() &&
                                        pending_events.back().type == FsEvent::Type::Renamed) {
                                        pending_events.back().path = ev.path;
                                        goto next_entry;
                                    }
                                    ev.type = FsEvent::Type::Created;
                                    break;
                            }

                            pending_events.push_back(std::move(ev));
                        }

                        next_entry:
                        if (fni->NextEntryOffset == 0) break;
                        fni = reinterpret_cast<FILE_NOTIFY_INFORMATION*>(
                            reinterpret_cast<BYTE*>(fni) + fni->NextEntryOffset);
                    } while (true);

                    last_event_time = std::chrono::steady_clock::now();
                }
            }

            // Debounce: flush pending events if enough time has passed
            if (!pending_events.empty()) {
                auto elapsed = std::chrono::steady_clock::now() - last_event_time;
                if (elapsed >= DEBOUNCE_MS) {
                    on_events(std::move(pending_events));
                    pending_events.clear();
                }
            }
        }

        // Flush remaining events
        if (!pending_events.empty()) {
            on_events(std::move(pending_events));
        }

        CloseHandle(hEvent);
        CloseHandle(hDir);
        dir_handle_ = INVALID_HANDLE_VALUE;
    }

    void stop() override {
        running_.store(false);
        if (dir_handle_ != INVALID_HANDLE_VALUE) {
            CancelIoEx(dir_handle_, nullptr);
        }
    }

private:
    std::atomic<bool>     running_{false};
    std::filesystem::path root_;
    HANDLE                dir_handle_ = INVALID_HANDLE_VALUE;
};

std::unique_ptr<IFileWatcher> create_file_watcher() {
    return std::make_unique<Win32Watcher>();
}

} // namespace mdgraph

#endif // _WIN32
