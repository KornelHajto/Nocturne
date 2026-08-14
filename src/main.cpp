#include "cli/arg_parser.h"
#include "nocturne/hash_engine.h"
#include "nocturne/dir_crawler.h"
#include "nocturne/stream_reader.h"
#include "nocturne/version.h"

#include <atomic>
#include <cstdio>
#include <filesystem>

namespace {

constexpr const char* kUsage = R"(Usage: nocturne [options]

Options:
  -h, --help           Show this help message and exit
  -v, --version        Print version information and exit
      --scan <path>    Scan a file or directory
      --db <path>      Use a custom signature database path
      --threads <n>    Number of scan threads
)";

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

        nocturne::DirCrawler crawler(
            opts.threads > 0
                ? static_cast<unsigned int>(opts.threads)
                : 0);

        std::atomic_size_t file_count{0};
        crawler.crawl(opts.scan_path, [&](const std::filesystem::path& file) {
            ++file_count;
        });

        std::printf("Crawl complete — %zu files found.\n", file_count.load());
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
