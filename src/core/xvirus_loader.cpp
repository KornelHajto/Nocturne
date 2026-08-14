#include "nocturne/xvirus_loader.h"
#include "nocturne/bloom_filter.h"

#include <algorithm>
#include <cassert>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace nocturne {

// ── helpers ──────────────────────────────────────────────────────────────────

std::string XvirusLoader::normalize_hash(std::string_view raw) {
    std::string out;
    out.reserve(raw.size());
    for (char c : raw) {
        if (std::isxdigit(static_cast<unsigned char>(c))) {
            out.push_back(static_cast<char>(
                std::toupper(static_cast<unsigned char>(c))));
        }
    }
    return out;
}

// ── construction / movement ──────────────────────────────────────────────────

XvirusLoader::XvirusLoader(const std::string& db_dir) {
    namespace fs = std::filesystem;

    if (!fs::is_directory(db_dir)) {
        throw std::runtime_error("XvirusLoader: not a directory: " + db_dir);
    }

    // 1. Load whitelist first so we can exclude false positives during main load.
    const auto wl_path = fs::path(db_dir) / "whitelist.db";
    if (fs::is_regular_file(wl_path)) {
        load_hash_list(wl_path.string(), whitelist_);
    }

    // 2. Load main virus hash lists (viruslist.db + dailylist.db).
    const auto vl_path = fs::path(db_dir) / "viruslist.db";
    if (fs::is_regular_file(vl_path)) {
        load_hash_list(vl_path.string(), virus_hashes_);
    } else {
        // XvirusLoader: viruslist.db not found; engine will run with zero signatures
    }

    const auto dl_path = fs::path(db_dir) / "dailylist.db";
    if (fs::is_regular_file(dl_path)) {
        load_hash_list(dl_path.string(), virus_hashes_);
    }

    // Remove whitelisted hashes from the virus set.
    for (const auto& wl : whitelist_) {
        virus_hashes_.erase(wl);
    }

    // 3. Build a Bloom filter over the virus hashes for fast negative lookups.
    //    Target ~1% false-positive rate.
    //    m ≈ -n * ln(p) / (ln(2)^2), k = (m/n) * ln(2)
    //    For ~2M hashes at 1% FP:  m ≈ 19.2M bits ≈ 2.4MB, k ≈ 7
    const std::size_t n = virus_hashes_.size();
    if (n > 0) {
        const double p = 0.01;
        const double ln2 = 0.69314718056;
        const std::size_t m_bits = static_cast<std::size_t>(
            -static_cast<double>(n) * std::log(p) / (ln2 * ln2));
        const std::size_t m_bytes = (m_bits + 7) / 8;
        const auto k = static_cast<std::uint32_t>(
            std::max(1.0, static_cast<double>(m_bytes * 8) / n * ln2));

        bloom_filter_ = std::make_unique<BloomFilter>(
            std::max<std::size_t>(m_bytes, 1024 * 1024), k);

        for (const auto& hash : virus_hashes_) {
            bloom_filter_->insert(std::span<const std::uint8_t>(
                reinterpret_cast<const std::uint8_t*>(hash.data()), hash.size()));
        }
    }

    // 4. Load heuristic hex-pattern signatures.
    const auto he_path = fs::path(db_dir) / "heurlist.db";
    if (fs::is_regular_file(he_path)) {
        load_heuristics(he_path.string());
    } else {
        // XvirusLoader: heurlist.db not found; heuristic detection disabled
    }

    // 5. Load vendor detection list.
    const auto mv_path = fs::path(db_dir) / "malvendor.db";
    if (fs::is_regular_file(mv_path)) {
        load_vendors(mv_path.string());
    } else {
        // XvirusLoader: malvendor.db not found; vendor detection disabled
    }
}

XvirusLoader::~XvirusLoader() = default;

XvirusLoader::XvirusLoader(XvirusLoader&&) noexcept = default;
XvirusLoader& XvirusLoader::operator=(XvirusLoader&&) noexcept = default;

// ── public API ───────────────────────────────────────────────────────────────

bool XvirusLoader::is_malicious(std::string_view md5_hash) const {
    const auto normalized = normalize_hash(md5_hash);
    if (normalized.size() != 32) {
        return false;  // invalid MD5 length
    }

    // Whitelist takes precedence.
    if (whitelist_.count(normalized)) {
        return false;
    }

    // Bloom filter: fast negative path (definitely not present).
    if (bloom_filter_) {
        if (!bloom_filter_->might_contain(std::span<const std::uint8_t>(
                reinterpret_cast<const std::uint8_t*>(normalized.data()),
                normalized.size()))) {
            return false;
        }
    }

    // Exact set lookup.
    return virus_hashes_.count(normalized) > 0;
}

bool XvirusLoader::is_whitelisted(std::string_view md5_hash) const {
    const auto normalized = normalize_hash(md5_hash);
    return whitelist_.count(normalized) > 0;
}

std::optional<std::string>
XvirusLoader::get_heuristic_detection(std::string_view hex_pattern) const {
    auto it = heuristics_.find(std::string(hex_pattern));
    if (it != heuristics_.end()) {
        return it->second;
    }
    return std::nullopt;
}

std::optional<std::string>
XvirusLoader::get_vendor_detection(std::string_view vendor) const {
    auto it = vendors_.find(std::string(vendor));
    if (it != vendors_.end()) {
        return it->second;
    }
    return std::nullopt;
}

std::size_t XvirusLoader::total_hashes() const noexcept {
    return virus_hashes_.size();
}

std::size_t XvirusLoader::whitelist_size() const noexcept {
    return whitelist_.size();
}

std::size_t XvirusLoader::heuristic_count() const noexcept {
    return heuristics_.size();
}

std::size_t XvirusLoader::vendor_count() const noexcept {
    return vendors_.size();
}

// ── private loaders ──────────────────────────────────────────────────────────

void XvirusLoader::load_hash_list(const std::string& filepath,
                                   std::unordered_set<std::string>& out) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        throw std::runtime_error("XvirusLoader: cannot open " + filepath);
    }

    std::string line;
    while (std::getline(file, line)) {
        // Trim whitespace / carriage return.
        while (!line.empty() &&
               (line.back() == '\r' || line.back() == '\n' ||
                line.back() == ' ')) {
            line.pop_back();
        }
        if (line.empty()) continue;

        auto normalized = normalize_hash(line);
        if (normalized.size() == 32) {
            out.insert(std::move(normalized));
        }
    }
}

void XvirusLoader::load_heuristics(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        throw std::runtime_error("XvirusLoader: cannot open " + filepath);
    }

    std::string line;
    while (std::getline(file, line)) {
        while (!line.empty() &&
               (line.back() == '\r' || line.back() == '\n' ||
                line.back() == ' ')) {
            line.pop_back();
        }
        if (line.empty()) continue;

        // Format: hex-bytes,detection-name
        auto comma = line.find(',');
        if (comma != std::string::npos) {
            auto pattern = line.substr(0, comma);
            auto detection = line.substr(comma + 1);
            heuristics_[std::move(pattern)] = std::move(detection);
        }
    }
}

void XvirusLoader::load_vendors(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        throw std::runtime_error("XvirusLoader: cannot open " + filepath);
    }

    std::string line;
    while (std::getline(file, line)) {
        while (!line.empty() &&
               (line.back() == '\r' || line.back() == '\n' ||
                line.back() == ' ')) {
            line.pop_back();
        }
        if (line.empty()) continue;

        // Format: vendor|detection-name
        auto pipe = line.find('|');
        if (pipe != std::string::npos) {
            auto vendor = line.substr(0, pipe);
            auto detection = line.substr(pipe + 1);
            vendors_[std::move(vendor)] = std::move(detection);
        }
    }
}

}  // namespace nocturne
