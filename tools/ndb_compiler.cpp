/// tools/ndb_compiler.cpp — NDB Signature Compiler for Nocturne
/// Issue #36: Compiles YARA rule files (.yar) into .ndb signature databases
/// for fast pattern-matching scans.
///
/// Usage:
///   ndb_compiler <rules_dir|rules.yar> [-o output.ndb] [--category <cat>]
///
/// Supports rule categories (via meta.category or --category flag) and tags.
/// Validates all rules before writing. Reports compilation statistics.
///
/// Dependencies: #5 (NDB), #12 (YARA Engine)

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "nocturne/ndb.h"
#include "nocturne/yara_engine.h"

namespace {

// ============================================================================
// Compilation statistics
// ============================================================================

struct CompileStats {
    std::size_t files_processed = 0;
    std::size_t rules_parsed = 0;
    std::size_t rules_compiled = 0;
    std::size_t patterns_extracted = 0;
    std::size_t errors = 0;
    std::vector<std::string> error_messages;
};

// ============================================================================
// Rule metadata for NDB signature storage
// ============================================================================

/// Serialized YARA rule stored as NDB signature data.
///
/// Binary layout (all little-endian):
///   uint32  rule_name_len
///   char[]  rule_name
///   uint32  category_len
///   char[]  category
///   uint32  tags_len
///   char[]  tags (comma-separated)
///   uint32  condition_len
///   char[]  condition_text
///   uint32  num_strings
///   For each string:
///     uint32  name_len
///     char[]  name
///     uint8   is_hex
///     uint8   modifiers
///     uint32  pattern_len
///     uint8[] pattern
struct SerializedRule {
    std::string rule_name;
    std::string category;
    std::string tags;
    std::string condition_text;
    std::vector<nocturne::YaraString> strings;
};

/// Serialize a CompiledRule into a binary blob for NDB storage.
std::vector<uint8_t> serialize_rule(const nocturne::CompiledRule& rule,
                                    const std::string& category,
                                    const std::string& tags) {
    std::vector<uint8_t> buf;

    auto write_u32 = [&buf](uint32_t v) {
        buf.push_back(static_cast<uint8_t>(v & 0xFF));
        buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
        buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
        buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
    };

    auto write_str = [&buf, &write_u32](const std::string& s) {
        write_u32(static_cast<uint32_t>(s.size()));
        buf.insert(buf.end(), s.begin(), s.end());
    };

    auto write_u8 = [&buf](uint8_t v) {
        buf.push_back(v);
    };

    // Rule name
    write_str(rule.name);

    // Category
    write_str(category);

    // Tags
    write_str(tags);

    // Condition text
    write_str(rule.condition_text);

    // Strings
    write_u32(static_cast<uint32_t>(rule.strings.size()));
    for (const auto& s : rule.strings) {
        write_str(s.name);
        write_u8(s.is_hex ? 1 : 0);
        write_u8(s.modifiers);
        write_u32(static_cast<uint32_t>(s.pattern.size()));
        buf.insert(buf.end(), s.pattern.begin(), s.pattern.end());
    }

    return buf;
}

/// Extract category from rule metadata, defaulting to "default".
std::string extract_category(const nocturne::CompiledRule& rule) {
    auto it = rule.meta.find("category");
    if (it != rule.meta.end() && !it->second.empty()) {
        return it->second;
    }
    return "default";
}

/// Compute a simple Murmur3-like 32-bit hash of a string.
/// Used as the NDB entry key for rule name lookup.
uint32_t murmur3_32(const std::string& key, uint32_t seed = 0) {
    uint32_t h = seed;
    for (unsigned char c : key) {
        h ^= c;
        h *= 0x5bd1e995;
        h ^= h >> 15;
    }
    // Finalize
    h ^= static_cast<uint32_t>(key.size());
    h ^= h >> 13;
    h *= 0x5bd1e995;
    h ^= h >> 15;
    return h;
}

// ============================================================================
// File I/O helpers
// ============================================================================

/// Read an entire file into a string. Returns empty string on failure.
std::string read_file(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return {};
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

/// Collect all .yar / .yara files from a path (file or directory).
std::vector<std::filesystem::path> collect_yara_files(
    const std::filesystem::path& input) {
    std::vector<std::filesystem::path> files;

    if (std::filesystem::is_regular_file(input)) {
        auto ext = input.extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return std::tolower(c); });
        if (ext == ".yar" || ext == ".yara") {
            files.push_back(input);
        }
        return files;
    }

    if (std::filesystem::is_directory(input)) {
        for (const auto& entry :
             std::filesystem::directory_iterator(input)) {
            if (!entry.is_regular_file()) continue;
            auto ext = entry.path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return std::tolower(c); });
            if (ext == ".yar" || ext == ".yara") {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());
    }

    return files;
}

// ============================================================================
// Main
// ============================================================================

void usage(const char* prog) {
    std::cerr
        << "Usage: " << prog << " <rules_dir|rules.yar> [options]\n"
        << "\n"
        << "Compile YARA rule files (.yar) into an NDB signature database.\n"
        << "Supports rule categories and tags.\n"
        << "\n"
        << "Options:\n"
        << "  -o, --output <path>    Output .ndb file (default: signatures.ndb)\n"
        << "  --category <cat>       Override category for all rules\n"
        << "  --validate-only        Validate rules without writing output\n"
        << "  -h, --help             Show this help message\n"
        << "  -v, --version          Show version information\n";
}

bool parse_args(int argc, char* argv[], std::string& input_path,
                std::string& output_path, std::string& category_override,
                bool& validate_only) {
    if (argc < 2) {
        usage(argv[0]);
        return false;
    }

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);

        if (arg == "-h" || arg == "--help") {
            usage(argv[0]);
            return false;
        }

        if (arg == "-v" || arg == "--version") {
            std::cout << "ndb_compiler 1.0.0\n";
            return false;
        }

        if (arg == "-o" || arg == "--output") {
            if (i + 1 < argc) {
                output_path = argv[++i];
            } else {
                std::cerr << "Error: -o requires a path argument\n";
                return false;
            }
            continue;
        }

        if (arg == "--category") {
            if (i + 1 < argc) {
                category_override = argv[++i];
            } else {
                std::cerr << "Error: --category requires a name\n";
                return false;
            }
            continue;
        }

        if (arg == "--validate-only") {
            validate_only = true;
            continue;
        }

        // Positional: input path
        if (input_path.empty()) {
            input_path = std::string(arg);
        } else {
            std::cerr << "Error: unexpected argument '" << arg << "'\n";
            return false;
        }
    }

    return !input_path.empty();
}

}  // namespace

// ============================================================================
// main — must be at global scope for the linker
// ============================================================================

int main(int argc, char* argv[]) {
    std::string input_path;
    std::string output_path = "signatures.ndb";
    std::string category_override;
    bool validate_only = false;

    if (!parse_args(argc, argv, input_path, output_path,
                    category_override, validate_only)) {
        return 1;
    }

    // Collect YARA files
    auto yara_files = collect_yara_files(input_path);
    if (yara_files.empty()) {
        std::cerr << "Error: no .yar/.yara files found in '" << input_path
                  << "'\n";
        return 1;
    }

    std::cout << "Found " << yara_files.size() << " YARA file(s)\n";

    // Phase 1: Parse all rules
    nocturne::YaraEngine engine;
    CompileStats stats;
    // Store (rule, category, tags) tuples for serialization
    struct CompiledEntry {
        nocturne::CompiledRule rule;
        std::string category;
        std::string tags;
    };
    std::vector<CompiledEntry> entries;

    for (const auto& yara_file : yara_files) {
        ++stats.files_processed;
        std::string content = read_file(yara_file);
        if (content.empty()) {
            std::cerr << "  Warning: could not read '" << yara_file.string()
                      << "'\n";
            ++stats.errors;
            stats.error_messages.push_back(
                "Could not read: " + yara_file.string());
            continue;
        }

        nocturne::YaraEngine file_engine;
        if (!file_engine.parse(content)) {
            std::cerr << "  Error parsing '" << yara_file.filename().string()
                      << "': " << file_engine.error() << "\n";
            ++stats.errors;
            stats.error_messages.push_back(
                yara_file.filename().string() + ": " + file_engine.error());
            continue;
        }

        // Extract rules from this engine and merge into main engine
        for (const auto& rule : file_engine.rules()) {
            ++stats.rules_parsed;
            ++stats.rules_compiled;
            stats.patterns_extracted += rule.strings.size();

            std::string cat = category_override.empty()
                ? extract_category(rule)
                : category_override;

            // Collect tags from condition text or meta
            std::string tags;
            auto tag_it = rule.meta.find("tags");
            if (tag_it != rule.meta.end()) {
                tags = tag_it->second;
            }

            entries.push_back({rule, cat, tags});
        }
    }

    // Report parse results
    std::cout << "\n=== Compilation Stats ===\n"
              << "  Files processed:      " << stats.files_processed << "\n"
              << "  Rules parsed:         " << stats.rules_parsed << "\n"
              << "  Rules compiled:       " << stats.rules_compiled << "\n"
              << "  Patterns extracted:   " << stats.patterns_extracted << "\n"
              << "  Errors:               " << stats.errors << "\n";

    if (!stats.error_messages.empty()) {
        std::cout << "\nErrors:\n";
        for (const auto& msg : stats.error_messages) {
            std::cout << "  - " << msg << "\n";
        }
    }

    if (stats.rules_compiled == 0) {
        std::cerr << "Error: no rules compiled successfully\n";
        return 1;
    }

    if (validate_only) {
        std::cout << "\nValidation passed. No output written (--validate-only).\n";
        return 0;
    }

    // Phase 2: Serialize rules and build NDB
    nocturne::NdbBuilder builder;

    // Sort entries by category then rule name for deterministic output
    std::sort(entries.begin(), entries.end(),
              [](const CompiledEntry& a, const CompiledEntry& b) {
                  if (a.category != b.category) return a.category < b.category;
                  return a.rule.name < b.rule.name;
              });

    for (const auto& entry : entries) {
        auto blob = serialize_rule(entry.rule, entry.category, entry.tags);
        uint32_t hash = murmur3_32(entry.rule.name);
        builder.add_entry(hash, std::span<const uint8_t>(blob));
    }

    // Write NDB file
    if (!builder.write(output_path)) {
        std::cerr << "Error: failed to write '" << output_path << "'\n";
        return 1;
    }

    std::cout << "\nCompiled " << builder.entry_count()
              << " rules to '" << output_path << "'\n";

    // Print category summary
    std::unordered_map<std::string, std::size_t> category_counts;
    for (const auto& entry : entries) {
        ++category_counts[entry.category];
    }

    if (category_counts.size() > 1) {
        std::cout << "\nCategories:\n";
        std::vector<std::pair<std::string, std::size_t>> sorted_cats(
            category_counts.begin(), category_counts.end());
        std::sort(sorted_cats.begin(), sorted_cats.end());
        for (const auto& [cat, count] : sorted_cats) {
            std::cout << "  " << cat << ": " << count << " rule(s)\n";
        }
    }

    return 0;
}
