// mdgraph — gen_vault.cpp
// Tool: Generate a synthetic vault for benchmarking.

#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace fs = std::filesystem;

int main(int argc, char** argv) {
    // Defaults
    int note_count = 1000;
    int links_per_note = 10;
    int tag_count = 100;
    std::string output_dir = "synthetic_vault";

    // Simple arg parsing
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--notes" && i + 1 < argc) note_count = std::stoi(argv[++i]);
        else if (arg == "--links" && i + 1 < argc) links_per_note = std::stoi(argv[++i]);
        else if (arg == "--tags" && i + 1 < argc) tag_count = std::stoi(argv[++i]);
        else if (arg == "--output" && i + 1 < argc) output_dir = argv[++i];
        else if (arg == "--help") {
            std::cout << "Usage: gen_vault [options]\n"
                      << "  --notes N    Number of notes (default: 1000)\n"
                      << "  --links N    Avg links per note (default: 10)\n"
                      << "  --tags N     Number of unique tags (default: 100)\n"
                      << "  --output DIR Output directory (default: synthetic_vault)\n";
            return 0;
        }
    }

    std::cout << "Generating vault: " << note_count << " notes, ~"
              << links_per_note << " links/note, " << tag_count << " unique tags\n";

    // Create output directory
    fs::create_directories(output_dir);

    // Generate tag pool
    std::vector<std::string> tag_pool;
    for (int i = 0; i < tag_count; ++i) {
        tag_pool.push_back("tag" + std::to_string(i));
    }

    // Generate note names
    std::vector<std::string> note_names;
    for (int i = 0; i < note_count; ++i) {
        note_names.push_back("note_" + std::to_string(i));
    }

    std::mt19937 rng(42); // deterministic seed
    std::uniform_int_distribution<int> link_dist(0, note_count - 1);
    std::uniform_int_distribution<int> tag_dist(0, tag_count - 1);
    std::uniform_int_distribution<int> tag_count_dist(1, 5);
    std::uniform_int_distribution<int> link_count_dist(
        std::max(1, links_per_note - 3),
        links_per_note + 3
    );

    // Generate some subdirectories for realism
    std::vector<std::string> folders = {"", "projects/", "daily/", "reference/", "ideas/"};
    std::uniform_int_distribution<int> folder_dist(0, static_cast<int>(folders.size()) - 1);

    for (int i = 0; i < note_count; ++i) {
        std::string folder = folders[folder_dist(rng)];
        std::string filename = folder + note_names[i] + ".md";
        fs::path filepath = fs::path(output_dir) / filename;
        fs::create_directories(filepath.parent_path());

        std::ofstream ofs(filepath);

        // Frontmatter
        int n_tags = tag_count_dist(rng);
        ofs << "---\n";
        ofs << "title: " << note_names[i] << "\n";
        ofs << "tags: [";
        for (int t = 0; t < n_tags; ++t) {
            if (t > 0) ofs << ", ";
            ofs << tag_pool[tag_dist(rng)];
        }
        ofs << "]\n";
        ofs << "---\n\n";

        // Heading
        ofs << "# " << note_names[i] << "\n\n";

        // Body with wikilinks
        int n_links = link_count_dist(rng);
        ofs << "This note contains links to other notes in the vault.\n\n";

        for (int l = 0; l < n_links; ++l) {
            int target = link_dist(rng);
            if (target == i) target = (target + 1) % note_count; // avoid self-link
            ofs << "See [[" << note_names[target] << "]] for more details.\n";
        }

        // Some inline tags
        ofs << "\n#inline-tag-" << (i % 20) << "\n";

        if ((i + 1) % 1000 == 0 || i + 1 == note_count) {
            std::cout << "  Generated " << (i + 1) << "/" << note_count << " notes\r" << std::flush;
        }
    }

    std::cout << "\nDone! Vault generated at: " << output_dir << "\n";
    return 0;
}
