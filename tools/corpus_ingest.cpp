/// tools/corpus_ingest.cpp — Corpus Ingestion Tool for Nocturne
/// Issue #14: Walks a directory of malware samples, computes SHA-256 hashes,
/// and builds an NDB database for fast hash-based lookups.
///
/// Usage:
///   corpus_ingest <sample_dir> <output.ndb> [--ext <ext>] [--threads <N>]
///
/// Dependencies: #3 (hash_engine), #4 (dir_crawler), #5 (ndb)

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#include "nocturne/dir_crawler.h"
#include "nocturne/hash_engine.h"
#include "nocturne/ndb.h"

namespace {

struct Config {
    std::string sample_dir;
    std::string output_path;
    std::vector<std::string> extensions;
    unsigned int threads = 0;  // 0 = auto-detect
};

void usage(const char* prog) {
    std::cerr
        << "Usage: " << prog << " <sample_dir> <output.ndb> [options]\n"
        << "\n"
        << "Walk a directory of malware samples, hash each file with SHA-256,\n"
        << "and write an NDB database for fast lookups.\n"
        << "\n"
        << "Options:\n"
        << "  --ext <ext>      Only process files with this extension\n"
        << "                   (may be repeated; default: all files)\n"
        << "  --threads <N>    Number of worker threads (default: auto)\n"
        << "  -h, --help       Show this help message\n";
}

bool parse_args(int argc, char* argv[], Config& cfg) {
    if (argc < 3) {
        usage(argv[0]);
        return false;
    }

    cfg.sample_dir = argv[1];
    cfg.output_path = argv[2];

    for (int i = 3; i < argc; ++i) {
        std::string_view arg = argv[i];

        if (arg == "-h" || arg == "--help") {
            usage(argv[0]);
            return false;
        }

        if (arg == "--ext") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --ext requires a value\n";
                return false;
            }
            std::string ext = argv[++i];
            // Ensure extension starts with a dot
            if (!ext.empty() && ext[0] != '.') {
                ext = "." + ext;
            }
            cfg.extensions.push_back(std::move(ext));
            continue;
        }

        if (arg == "--threads") {
            if (i + 1 >= argc) {
                std::cerr << "Error: --threads requires a value\n";
                return false;
            }
            int n = 0;
            try {
                n = std::stoi(argv[++i]);
            } catch (...) {
                std::cerr << "Error: invalid thread count: " << argv[i] << "\n";
                return false;
            }
            if (n < 0) {
                std::cerr << "Error: thread count must be non-negative\n";
                return false;
            }
            cfg.threads = static_cast<unsigned int>(n);
            continue;
        }

        std::cerr << "Error: unknown option: " << arg << "\n";
        return false;
    }

    return true;
}

}  // namespace

int main(int argc, char* argv[]) {
    Config cfg;
    if (!parse_args(argc, argv, cfg)) {
        return 1;
    }

    // Validate sample directory exists
    std::error_code ec;
    if (!std::filesystem::is_directory(cfg.sample_dir, ec)) {
        std::cerr << "Error: '" << cfg.sample_dir
                  << "' is not a valid directory: " << ec.message() << "\n";
        return 1;
    }

    std::cout << "Nocturne Corpus Ingestion Tool\n"
              << "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n"
              << "  Samples:  " << cfg.sample_dir << "\n"
              << "  Output:   " << cfg.output_path << "\n";

    if (!cfg.extensions.empty()) {
        std::cout << "  Extensions: ";
        for (std::size_t i = 0; i < cfg.extensions.size(); ++i) {
            if (i > 0) std::cout << ", ";
            std::cout << cfg.extensions[i];
        }
        std::cout << "\n";
    }
    if (cfg.threads > 0) {
        std::cout << "  Threads:  " << cfg.threads << "\n";
    } else {
        std::cout << "  Threads:  auto\n";
    }
    std::cout << "\n";

    // Shared state for the crawl callback
    nocturne::NdbBuilder builder;
    std::atomic_size_t files_processed{0};
    std::atomic_size_t files_failed{0};
    std::atomic_size_t files_empty{0};

    // Crawl and ingest
    nocturne::DirCrawler crawler(cfg.threads);

    std::cout << "Scanning samples...\n";
    crawler.crawl(
        cfg.sample_dir,
        [&](const std::filesystem::path& path) {
            // Compute SHA-256 hash of the file
            auto digest = nocturne::sha256_file(path.c_str());

            // Check for failure (all-zero digest)
            constexpr std::array<uint8_t, 32> kZeroDigest{};
            if (digest == kZeroDigest) {
                ++files_failed;
                return;
            }

            // Read the entire file content as the signature payload
            std::ifstream ifs(path, std::ios::binary | std::ios::ate);
            if (!ifs.is_open()) {
                ++files_failed;
                return;
            }

            auto file_size = ifs.tellg();
            if (file_size <= 0) {
                ++files_empty;
                return;
            }

            ifs.seekg(0, std::ios::beg);
            std::vector<uint8_t> content(static_cast<std::size_t>(file_size));
            if (!ifs.read(reinterpret_cast<char*>(content.data()),
                          static_cast<std::streamsize>(file_size))) {
                ++files_failed;
                return;
            }
            ifs.close();

            // Add entry to NDB builder
            builder.add_entry(digest, std::span<const uint8_t>{content});
            ++files_processed;
        },
        cfg.extensions
    );

    std::cout << "\n"
              << "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n"
              << "Results:\n"
              << "  Processed: " << files_processed.load() << " files\n"
              << "  Failed:    " << files_failed.load() << " files\n"
              << "  Empty:     " << files_empty.load() << " files\n"
              << "  DB entries: " << builder.entry_count() << "\n";

    if (builder.entry_count() == 0) {
        std::cerr << "\nWarning: No entries to write. "
                  << "Check the sample directory and file extensions.\n";
        return 1;
    }

    // Write the NDB database
    std::cout << "\nWriting NDB database to " << cfg.output_path << "...\n";
    if (!builder.write(cfg.output_path)) {
        std::cerr << "Error: Failed to write NDB database to "
                  << cfg.output_path << "\n";
        return 1;
    }

    // Report file size
    auto file_size = std::filesystem::file_size(cfg.output_path, ec);
    if (!ec) {
        double size_mb = static_cast<double>(file_size) / (1024.0 * 1024.0);
        std::cout << "Database written successfully (" << size_mb << " MB)\n";
    } else {
        std::cout << "Database written successfully\n";
    }

    return 0;
}
