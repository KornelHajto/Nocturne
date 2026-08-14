#include "cli/arg_parser.h"
#include "nocturne/hash_engine.h"
#include "nocturne/dir_crawler.h"
#include "nocturne/ndb.h"
#include "nocturne/stream_reader.h"
#include "nocturne/version.h"

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <string_view>

namespace {

constexpr const char* kUsage = R"(Usage: nocturne [options]

Options:
  -h, --help           Show this help message and exit
  -v, --version        Print version information and exit
      --scan <path>    Scan a file or directory
      --db <path>      Use a custom signature database path
      --threads <n>    Number of scan threads
)";

/// Scan result counters.
struct ScanStats {
    std::atomic_size_t total{0};
    std::atomic_size_t clean{0};
    std::atomic_size_t infected{0};
    std::atomic_size_t unknown{0};
    std::atomic_size_t errors{0};
    std::mutex print_mutex;
};

/// Convert a span of bytes to a printable string (truncate at 80 chars).
std::string sig_to_string(std::span<const uint8_t> data) {
    std::string s;
    s.reserve(data.size());
    for (auto b : data) {
        if (b >= 32 && b < 127) {
            s += static_cast<char>(b);
        } else {
            s += '.';
        }
        if (s.size() >= 80) {
            s += "...";
            break;
        }
    }
    return s;
}

}  // namespace

int main(int argc, char* argv[]) {
    const auto cargv = const_cast<const char**>(argv);
    const CLIOptions opts = parse_args(std::span<const char*>(cargv, static_cast<std::size_t>(argc)));

    if (opts.help) {
        std::fputs(kUsage, stdout);
        return 0;
    }

    if (opts.version) {
        std::printf("nocturne %d.%d.%d\n", NOCTURNE_VERSION_MAJOR, NOCTURNE_VERSION_MINOR,
                    NOCTURNE_VERSION_PATCH);
        return 0;
    }

    if (!opts.scan_path.empty()) {
        const std::filesystem::path scan_root(opts.scan_path);
        std::printf("Scanning: %s\n", scan_root.string().c_str());

        // Load signature database if --db was provided.
        nocturne::NdbReader ndb;
        bool have_db = false;
        if (!opts.db_path.empty()) {
            if (ndb.open(opts.db_path)) {
                have_db = true;
                std::printf("Loaded signature database: %s (%u entries)\n",
                            std::string(opts.db_path).c_str(), ndb.entry_count());
            } else {
                std::fprintf(stderr, "Warning: could not open database '%s'\n",
                             std::string(opts.db_path).c_str());
            }
        }

        if (!have_db) {
            std::printf("No signature database loaded — results will be UNKNOWN\n");
        }

        // Scan stats (thread-safe).
        ScanStats stats;

        // Crawl and scan each file.
        nocturne::DirCrawler crawler(
            opts.threads > 0
                ? static_cast<unsigned int>(opts.threads)
                : 0);

        crawler.crawl(opts.scan_path, [&](const std::filesystem::path& file) {
            ++stats.total;

            try {
                // Open and memory-map the file.
                nocturne::StreamReader reader(file.string().c_str());

                // Compute SHA-256 hash of the file contents.
                const auto hash = nocturne::sha256(reader.view());

                if (have_db) {
                    // Lookup hash in the signature database.
                    const auto sig = ndb.lookup(hash);
                    if (!sig.empty()) {
                        // INFECTED — hash matched a known signature.
                        std::lock_guard lock(stats.print_mutex);
                        std::printf("  [INFECTED] %s  sig: %s\n",
                                    file.string().c_str(), sig_to_string(sig).c_str());
                        ++stats.infected;
                    } else {
                        ++stats.clean;
                    }
                } else {
                    // No database loaded — report UNKNOWN.
                    ++stats.unknown;
                }
            } catch (const std::exception& e) {
                std::lock_guard lock(stats.print_mutex);
                std::fprintf(stderr, "  [ERROR] %s: %s\n",
                             file.string().c_str(), e.what());
                ++stats.errors;
            }
        });

        // Print summary.
        std::printf("\n--- Scan Summary ---\n");
        std::printf("  Files scanned:  %zu\n", stats.total.load());
        if (have_db) {
            std::printf("  Clean:          %zu\n", stats.clean.load());
            std::printf("  Infected:       %zu\n", stats.infected.load());
        }
        std::printf("  Unknown:        %zu\n", stats.unknown.load());
        std::printf("  Errors:         %zu\n", stats.errors.load());

        return 0;
    }

    // No arguments: show version with hash engine status.
    if (argc == 1) {
        std::printf("nocturne %d.%d.%d — hash engine ready\n",
                    NOCTURNE_VERSION_MAJOR, NOCTURNE_VERSION_MINOR, NOCTURNE_VERSION_PATCH);
        return 0;
    }

    std::fputs(kUsage, stdout);
    return 0;
}
