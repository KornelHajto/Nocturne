#include "nocturne/yara_loader.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace nocturne {

// ============================================================================
// YaraLoader Implementation
// ============================================================================

std::string YaraLoader::category_from_path(const std::filesystem::path& path) {
    // Derive category from filename without extension.
    // e.g. "indicator_suspicious.yar" -> "indicator_suspicious"
    //      "malware.yar" -> "malware"
    std::string stem = path.stem().string();
    return stem;
}

bool YaraLoader::load_directory(const std::filesystem::path& dir) {
    if (!std::filesystem::exists(dir)) {
        error_ = "Directory does not exist: " + dir.string();
        return false;
    }

    if (!std::filesystem::is_directory(dir)) {
        error_ = "Path is not a directory: " + dir.string();
        return false;
    }

    bool any_loaded = false;
    errors_.clear();

    // Recursively find all .yar and .yara files.
    for (const auto& entry :
         std::filesystem::recursive_directory_iterator(dir)) {
        if (!entry.is_regular_file()) continue;

        const auto& path = entry.path();
        const auto ext = path.extension().string();

        if (ext == ".yar" || ext == ".yara") {
            if (load_file(path)) {
                any_loaded = true;
            }
        }
    }

    if (!any_loaded && error_.empty()) {
        error_ = "No .yar files found in directory: " + dir.string();
    }

    return any_loaded;
}

bool YaraLoader::load_file(const std::filesystem::path& file) {
    if (!std::filesystem::exists(file)) {
        error_ = "File does not exist: " + file.string();
        errors_.push_back(error_);
        YaraFile meta;
        meta.path = file;
        meta.category = category_from_path(file);
        meta.loaded = false;
        files_.push_back(std::move(meta));
        return false;
    }

    // Read the entire file into a string.
    std::ifstream ifs(file, std::ios::binary);
    if (!ifs.is_open()) {
        error_ = "Cannot open file: " + file.string();
        errors_.push_back(error_);
        YaraFile meta;
        meta.path = file;
        meta.category = category_from_path(file);
        meta.loaded = false;
        files_.push_back(std::move(meta));
        return false;
    }

    std::ostringstream oss;
    oss << ifs.rdbuf();
    const std::string content = oss.str();

    if (content.empty()) {
        error_ = "File is empty: " + file.string();
        errors_.push_back(error_);
        YaraFile meta;
        meta.path = file;
        meta.category = category_from_path(file);
        meta.loaded = false;
        files_.push_back(std::move(meta));
        return false;
    }

    // Create a new engine and parse the rules.
    YaraEngine engine;
    if (!engine.parse(content)) {
        error_ = "Parse error in " + file.string() + ": " + engine.error();
        errors_.push_back(error_);
        YaraFile meta;
        meta.path = file;
        meta.category = category_from_path(file);
        meta.loaded = false;
        files_.push_back(std::move(meta));
        return false;
    }

    // Track metadata.
    YaraFile meta;
    meta.path = file;
    meta.category = category_from_path(file);
    meta.rule_count = engine.rule_count();
    meta.loaded = true;

    engines_.push_back(std::move(engine));
    files_.push_back(std::move(meta));

    return true;
}

std::vector<ScanResult>
YaraLoader::scan(std::span<const uint8_t> buffer) const {
    std::vector<ScanResult> all_results;

    for (std::size_t i = 0; i < engines_.size(); ++i) {
        auto results = engines_[i].scan(buffer);
        if (!results.empty()) {
            // Annotate each result with the file category.
            for (auto& result : results) {
                result.meta["category"] = files_[i].category;
            }
            all_results.insert(all_results.end(),
                               std::make_move_iterator(results.begin()),
                               std::make_move_iterator(results.end()));
        }
    }

    return all_results;
}

std::size_t YaraLoader::total_rule_count() const noexcept {
    std::size_t total = 0;
    for (const auto& f : files_) {
        total += f.rule_count;
    }
    return total;
}

std::size_t YaraLoader::loaded_file_count() const noexcept {
    std::size_t count = 0;
    for (const auto& f : files_) {
        if (f.loaded) ++count;
    }
    return count;
}

std::size_t YaraLoader::failed_file_count() const noexcept {
    std::size_t count = 0;
    for (const auto& f : files_) {
        if (!f.loaded) ++count;
    }
    return count;
}

}  // namespace nocturne
