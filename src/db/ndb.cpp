#include "nocturne/ndb.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <limits>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace nocturne {

// ============================================================================
// NdbBuilder
// ============================================================================

void NdbBuilder::add_entry(const std::array<uint8_t, 32>& hash,
                           std::span<const uint8_t> signature) {
    PendingEntry pe;
    pe.header.hash_type = static_cast<uint8_t>(HashType::Sha256);
    pe.header.hash = hash;
    pe.signature.assign(signature.begin(), signature.end());
    entries_.push_back(std::move(pe));
}

void NdbBuilder::add_entry(uint32_t murmur3_hash,
                           std::span<const uint8_t> signature) {
    PendingEntry pe;
    pe.header.hash_type = static_cast<uint8_t>(HashType::Murmur3);
    // Zero-pad the 4-byte murmur3 hash into the 32-byte hash field.
    pe.header.hash = {};
    pe.header.hash[0] = static_cast<uint8_t>(murmur3_hash & 0xFF);
    pe.header.hash[1] = static_cast<uint8_t>((murmur3_hash >> 8) & 0xFF);
    pe.header.hash[2] = static_cast<uint8_t>((murmur3_hash >> 16) & 0xFF);
    pe.header.hash[3] = static_cast<uint8_t>((murmur3_hash >> 24) & 0xFF);
    pe.signature.assign(signature.begin(), signature.end());
    entries_.push_back(std::move(pe));
}

bool NdbBuilder::write(std::string_view path) const {
    // Sort entries by hash type, then by hash bytes for deterministic output
    // and efficient binary search at read time.
    std::vector<PendingEntry> sorted = entries_;
    std::sort(sorted.begin(), sorted.end(),
              [](const PendingEntry& a, const PendingEntry& b) {
                  if (a.header.hash_type != b.header.hash_type)
                      return a.header.hash_type < b.header.hash_type;
                  return a.header.hash < b.header.hash;
              });

    // Compute layout offsets.
    constexpr std::size_t kHeaderSize = sizeof(NdbHeader);
    constexpr std::size_t kBloomSize = 256;  // reserved bloom filter space
    constexpr std::size_t kEntrySize = NdbEntry::kOnDiskSize;

    const uint64_t bloom_offset = static_cast<uint64_t>(kHeaderSize);
    const uint64_t entries_offset = bloom_offset + kBloomSize;
    const uint64_t data_offset = entries_offset + sorted.size() * kEntrySize;

    // Compute per-entry data offsets (cumulative).
    std::vector<uint32_t> sig_offsets(sorted.size());
    uint32_t running_offset = 0;
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        sig_offsets[i] = running_offset;
        running_offset += static_cast<uint32_t>(sorted[i].signature.size());
    }

    // Open output file.
    FILE* f = std::fopen(path.data(), "wb");
    if (!f) return false;

    // Write header.
    NdbHeader hdr{};
    hdr.magic = kNdbMagic;
    hdr.version = kNdbVersion;
    hdr.entry_count = static_cast<uint32_t>(sorted.size());
    hdr.bloom_offset = bloom_offset;
    hdr.data_offset = data_offset;

    std::fwrite(&hdr, sizeof(hdr), 1, f);

    // Write bloom filter placeholder (zeroed).
    uint8_t bloom[kBloomSize]{};
    std::fwrite(bloom, sizeof(bloom), 1, f);

    // Write entry headers.
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        NdbEntry entry = sorted[i].header;
        entry.signature_offset = sig_offsets[i];
        entry.signature_len = static_cast<uint16_t>(
            std::min(sorted[i].signature.size(),
                     static_cast<std::size_t>(std::numeric_limits<uint16_t>::max())));
        std::fwrite(&entry, sizeof(entry), 1, f);
    }

    // Write signature data.
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        if (!sorted[i].signature.empty()) {
            std::fwrite(sorted[i].signature.data(), sorted[i].signature.size(), 1, f);
        }
    }

    std::fclose(f);
    return true;
}

// ============================================================================
// NdbReader
// ============================================================================

bool NdbReader::open(std::string_view path) {
    reader_ = std::make_unique<StreamReader>(path);

    if (reader_->size() < sizeof(NdbHeader)) {
        reader_.reset();
        return false;
    }

    header_ = &reader_->read<NdbHeader>(0);

    if (!header_->is_valid()) {
        reader_.reset();
        header_ = nullptr;
        return false;
    }

    // Validate that the entry table fits within the file.
    const std::size_t entry_table_size =
        static_cast<std::size_t>(header_->entry_count) * NdbEntry::kOnDiskSize;
    if (header_->data_offset + entry_table_size > reader_->size()) {
        reader_.reset();
        header_ = nullptr;
        return false;
    }

    entries_ = reinterpret_cast<const NdbEntry*>(
        reader_->data() + header_->bloom_offset + 256);  // skip header + bloom

    return true;
}

uint32_t NdbReader::entry_count() const noexcept {
    return header_ ? header_->entry_count : 0;
}

bool NdbReader::is_open() const noexcept {
    return reader_ != nullptr && header_ != nullptr && header_->is_valid();
}

std::span<const uint8_t> NdbReader::lookup(
        const std::array<uint8_t, 32>& hash) const {
    const NdbEntry* e = find_entry(hash, static_cast<uint8_t>(HashType::Sha256));
    if (!e) return {};

    const auto* base = reader_->data() + header_->data_offset;
    return std::span<const uint8_t>(
        base + e->signature_offset, e->signature_len);
}

std::span<const uint8_t> NdbReader::lookup(uint32_t murmur3_hash) const {
    // Reconstruct the same zero-padded key used by NdbBuilder.
    std::array<uint8_t, 32> key{};
    key[0] = static_cast<uint8_t>(murmur3_hash & 0xFF);
    key[1] = static_cast<uint8_t>((murmur3_hash >> 8) & 0xFF);
    key[2] = static_cast<uint8_t>((murmur3_hash >> 16) & 0xFF);
    key[3] = static_cast<uint8_t>((murmur3_hash >> 24) & 0xFF);

    const NdbEntry* e = find_entry(key, static_cast<uint8_t>(HashType::Murmur3));
    if (!e) return {};

    const auto* base = reader_->data() + header_->data_offset;
    return std::span<const uint8_t>(
        base + e->signature_offset, e->signature_len);
}

const NdbEntry* NdbReader::find_entry(
        const std::array<uint8_t, 32>& key,
        uint8_t hash_type) const {
    if (!is_open() || !entries_ || header_->entry_count == 0) return nullptr;

    // Binary search over entries. Entries are sorted by (hash_type, hash).
    const uint32_t count = header_->entry_count;

    // Find the range of entries with matching hash_type.
    uint32_t lo = 0, hi = count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (entries_[mid].hash_type < hash_type) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    const uint32_t range_start = lo;

    lo = range_start;
    hi = count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (entries_[mid].hash_type <= hash_type) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    const uint32_t range_end = lo;

    if (range_start == range_end) return nullptr;

    // Binary search within the matching type range by hash bytes.
    const NdbEntry* result = nullptr;
    uint32_t s = range_start, e = range_end;
    while (s < e) {
        uint32_t mid = s + (e - s) / 2;
        int cmp = std::memcmp(entries_[mid].hash.data(),
                              key.data(), kNdbMaxHashLen);
        if (cmp == 0) {
            result = &entries_[mid];
            break;
        } else if (cmp < 0) {
            s = mid + 1;
        } else {
            e = mid;
        }
    }

    return result;
}

}  // namespace nocturne
