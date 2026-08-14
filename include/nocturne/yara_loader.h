#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "nocturne/yara_engine.h"

namespace nocturne {

/// Metadata about a loaded YARA rule file.
struct YaraFile {
    std::filesystem::path path;     ///< Path to the .yar file
    std::string category;           ///< Category (derived from filename)
    std::size_t rule_count = 0;     ///< Number of rules parsed from this file
    bool loaded = false;            ///< Whether the file was successfully loaded
};

/// YaraLoader loads .yar rule files from a directory and compiles them
/// for use by the scanner.
///
/// Usage:
/// @code
///     YaraLoader loader;
///     if (loader.load_directory("rules/community/")) {
///         auto results = loader.scan(buffer);
///         for (const auto& result : results) {
///             std::cout << result.rule_name << " matched!\n";
///         }
///     }
/// @endcode
///
/// The loader:
///   - Recursively scans a directory for .yar/.yara files
///   - Parses each rule file using YaraEngine
///   - Tracks loaded file metadata (category, rule count)
///   - Provides aggregate scanning across all loaded rules
class YaraLoader {
public:
    YaraLoader() = default;

    /// Load all .yar files from a directory (recursively).
    /// Returns true if at least one file was loaded successfully.
    bool load_directory(const std::filesystem::path& dir);

    /// Load a single .yar file.
    /// Returns true on success.
    bool load_file(const std::filesystem::path& file);

    /// Scan a buffer against all loaded rules.
    /// Returns vector of results for rules that matched.
    [[nodiscard]] std::vector<ScanResult>
    scan(std::span<const uint8_t> buffer) const;

    /// Number of loaded rules across all files.
    [[nodiscard]] std::size_t total_rule_count() const noexcept;

    /// Number of successfully loaded files.
    [[nodiscard]] std::size_t loaded_file_count() const noexcept;

    /// Number of files that failed to load.
    [[nodiscard]] std::size_t failed_file_count() const noexcept;

    /// Get metadata for all loaded files.
    [[nodiscard]] const std::vector<YaraFile>& files() const noexcept {
        return files_;
    }

    /// Get the last error message (empty if no error).
    [[nodiscard]] const std::string& error() const noexcept {
        return error_;
    }

    /// Get all error messages from the last load_directory() call.
    [[nodiscard]] const std::vector<std::string>& errors() const noexcept {
        return errors_;
    }

    /// Check if any rules are loaded.
    [[nodiscard]] bool has_rules() const noexcept {
        return total_rule_count() > 0;
    }

private:
    std::vector<YaraEngine> engines_;      ///< One engine per loaded file
    std::vector<YaraFile> files_;          ///< Metadata per loaded file
    std::string error_;                    ///< Last error message
    std::vector<std::string> errors_;      ///< All error messages from load_directory()

    /// Derive a category name from a .yar filename.
    static std::string category_from_path(const std::filesystem::path& path);
};

}  // namespace nocturne
