#include "arg_parser.h"

#include <charconv>

CLIOptions parse_args(std::span<const char*> argv) {
    CLIOptions opts;

    for (std::size_t i = 1; i < argv.size(); ++i) {
        const std::string_view arg(argv[i]);

        if (arg == "--help" || arg == "-h") {
            opts.help = true;
        } else if (arg == "--version" || arg == "-v") {
            opts.version = true;
        } else if (arg == "--scan") {
            if (i + 1 < argv.size()) {
                opts.scan_path = std::string_view(argv[++i]);
            }
        } else if (arg == "--db") {
            if (i + 1 < argv.size()) {
                opts.db_path = std::string_view(argv[++i]);
            }
        } else if (arg == "--threads") {
            if (i + 1 < argv.size()) {
                const std::string_view value(argv[++i]);
                int n = 0;
                const auto result = std::from_chars(value.data(), value.data() + value.size(), n);
                if (result.ec == std::errc{} && result.ptr == value.data() + value.size() && n > 0) {
                    opts.threads = n;
                }
            }
        }
    }

    return opts;
}
