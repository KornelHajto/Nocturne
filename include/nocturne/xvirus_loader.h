#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace nocturne {

class BloomFilter;

/// XVirus database loader for malware hash lookups.
/// Loads viruslist.db, dailylist.db, heurlist.db, whitelist.db
/// and provides fast lookup with Bloom filter acceleration.
class XvirusLoader {
public:
    /// Load XVirus databases from the given directory.
    /// @param db_dir  Directory containing the .db files.
    /// @throws std::runtime_error if the directory cannot be read.
    explicit XvirusLoader(const std::string& db_dir);

    /// RAII: release resources on destruction.
    ~XvirusLoader();

    // Non-copyable, movable.
    XvirusLoader(const XvirusLoader&) = delete;
    XvirusLoader& operator=(const XvirusLoader&) = delete;
    XvirusLoader(XvirusLoader&&) noexcept;
    XvirusLoader& operator=(XvirusLoader&&) noexcept;

    /// Check if an MD5 hash is in the virus database.
    /// Uses Bloom filter for fast negative lookups, then set for confirmation.
    /// @param md5_hash  Uppercase hex MD5 hash string (32 chars).
    /// @return true if the hash is known malicious AND not whitelisted.
    [[nodiscard]] bool is_malicious(std::string_view md5_hash) const;

    /// Check if hash is whitelisted (false positive suppression).
    /// @param md5_hash  Uppercase hex MD5 hash string (32 chars).
    /// @return true if the hash is in the whitelist.
    [[nodiscard]] bool is_whitelisted(std::string_view md5_hash) const;

    /// Look up heuristic detection name for a hex byte pattern.
    /// @param hex_pattern  Hex bytes pattern (e.g. "43-00-72-00-79-00-70-00-74-00-65-00").
    /// @return Detection name if found, nullopt otherwise.
    [[nodiscard]] std::optional<std::string>
    get_heuristic_detection(std::string_view hex_pattern) const;

    /// Look up vendor detection name for a code-signing vendor.
    /// @param vendor  Vendor name string.
    /// @return Detection name if found, nullopt otherwise.
    [[nodiscard]] std::optional<std::string>
    get_vendor_detection(std::string_view vendor) const;

    /// Total number of virus hashes loaded (viruslist + dailylist, deduplicated).
    [[nodiscard]] std::size_t total_hashes() const noexcept;

    /// Number of whitelisted hashes.
    [[nodiscard]] std::size_t whitelist_size() const noexcept;

    /// Number of heuristic patterns loaded.
    [[nodiscard]] std::size_t heuristic_count() const noexcept;

    /// Number of vendor entries loaded.
    [[nodiscard]] std::size_t vendor_count() const noexcept;

private:
    /// Parse a single hex MD5 hash string to lowercase.
    [[nodiscard]] static std::string normalize_hash(std::string_view raw);

    /// Load an MD5 hash list file into the given set.
    void load_hash_list(const std::string& filepath,
                        std::unordered_set<std::string>& out);

    /// Load the heuristic hex-pattern -> detection-name map.
    void load_heuristics(const std::string& filepath);

    /// Load the vendor -> detection-name map.
    void load_vendors(const std::string& filepath);

    std::unordered_set<std::string>                       virus_hashes_;
    std::unordered_set<std::string>                       whitelist_;
    std::unordered_map<std::string, std::string>          heuristics_;
    std::unordered_map<std::string, std::string>          vendors_;
    std::unique_ptr<BloomFilter>                          bloom_filter_;
};

}  // namespace nocturne
