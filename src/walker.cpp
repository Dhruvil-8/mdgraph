// mdgraph — walker.cpp
// Module 1: Recursive Markdown file discovery using std::filesystem.

#include "mdgraph/walker.h"

#include <algorithm>
#include <string>

namespace mdgraph {

std::vector<std::filesystem::path> walk_vault(
    const std::filesystem::path& root,
    const std::vector<std::string>& ignore_dirs)
{
    namespace fs = std::filesystem;

    std::vector<fs::path> results;

    if (!fs::exists(root) || !fs::is_directory(root)) {
        return results;
    }

    const fs::path canonical_root = fs::canonical(root);

    auto should_ignore = [&](const fs::path& dir_name) -> bool {
        const std::string name = dir_name.filename().string();
        for (const auto& pattern : ignore_dirs) {
            if (name == pattern) return true;
        }
        return false;
    };

    fs::recursive_directory_iterator it(canonical_root,
                                         fs::directory_options::skip_permission_denied);
    fs::recursive_directory_iterator end;

    for (; it != end; ++it) {
        const auto& entry = *it;

        // Skip ignored directories
        if (entry.is_directory() && should_ignore(entry.path())) {
            it.disable_recursion_pending();
            continue;
        }

        // Collect .md files
        if (entry.is_regular_file()) {
            const auto ext = entry.path().extension().string();
            if (ext == ".md" || ext == ".MD" || ext == ".Md" || ext == ".mD") {
                // Store as relative path from root
                results.push_back(fs::relative(entry.path(), canonical_root));
            }
        }
    }

    // Sort for deterministic output
    std::sort(results.begin(), results.end());
    return results;
}

} // namespace mdgraph
