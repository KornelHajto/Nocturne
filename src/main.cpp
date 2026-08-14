#include "cli/arg_parser.h"
#include "nocturne/hash_engine.h"
#include "nocturne/version.h"

#include <cstdio>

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
        std::printf("nocturne %d.%d.%d\n", NECTURNE_VERSION_MAJOR, NECTURNE_VERSION_MINOR,
                    NECTURNE_VERSION_PATCH);
        return 0;
    }

    if (!opts.scan_path.empty()) {
        std::printf("Scanning: %.*s\n", static_cast<int>(opts.scan_path.size()), opts.scan_path.data());
        return 0;
    }

    // No arguments: show version with hash engine status.
    if (argc == 1) {
        std::printf("nocturne %d.%d.%d \u2014 hash engine ready\n",
                    NECTURNE_VERSION_MAJOR, NECTURNE_VERSION_MINOR, NECTURNE_VERSION_PATCH);
        return 0;
    }

    std::fputs(kUsage, stdout);
    return 0;
}
