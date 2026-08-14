#pragma once

#include <span>
#include <string_view>

struct CLIOptions {
    bool help = false;
    bool version = false;
    std::string_view scan_path;
    std::string_view db_path;
    int threads = 0;
};

CLIOptions parse_args(std::span<const char*> argv);
