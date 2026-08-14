/// @file logger_example.cpp
/// @brief Example: Structured logging with Logger
///
/// Compile: g++ -std=c++20 -I include logger_example.cpp -o logger_example

#include "nocturne/logger.h"

int main() {
    // Set log level
    nocturne::Logger::instance().set_level(nocturne::LogLevel::DEBUG);

    // Simple logging
    NOC_INFO("main", "Nocturne engine started");
    NOC_DEBUG("scanner", "Initializing scan threads");
    NOC_WARN("scanner", "Skipping large file: exceeds limit");
    NOC_ERROR("hasher", "Failed to read file: permission denied");

    // Formatted logging
    int rule_count = 1000;
    int elapsed_ms = 42;
    NOC_INFO_F("main", "Loaded %d rules in %d ms", rule_count, elapsed_ms);

    const char* path = "/suspicious/binary.exe";
    NOC_WARN_F("scanner", "File %s too large: %d bytes", path, 524288000);

    // Change log level at runtime
    nocturne::Logger::instance().set_level(nocturne::LogLevel::ERROR);
    NOC_INFO("main", "This won't be printed");  // suppressed
    NOC_ERROR("main", "This will be printed");   // visible

    return 0;
}
