#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "nocturne/hash_engine.h"
#include "nocturne/stream_reader.h"

namespace nocturne {

// ============================================================================
// NDB Binary Format Constants
// ============================================================================

/// Magic bytes identifying an NDB file: 'N', 'D', 'B', '1'
constexpr std::array<uint8_t, 4> kNdbMagic = {'N', 'D', 'B', '1'};

/// Current NDB format version.
constexpr uint32_t kNdbVersion = 1;

/// Maximum supported hash length in bytes (SHA-256 = 32).
constexpr uint32_t kNdbMaxHashLen = 32;

// ============================================================================
// NDB File Layout (all little-endian)
// ============================================================================
//
// ┌─────────────────────────────────────────────────────────────┐
// │ NdbHeader (28 bytes)                                        │
// │   magic[4]          'NDB1'                                  │
// │   version           uint32                                  │
// │   entry_count       uint32                                  │
// │   bloom_offset      uint64                                  │
// │   data_offset       uint64                                  │
// ├─────────────────────────────────────────────────────────────┤
// │ Bloom Filter (reserved, zeroed)                             │
// ├─────────────────────────────────────────────────────────────┤
// │ NdbEntry[] (entry_count × 42 bytes each)                    │
// │   hash_type         uint8  (0=SHA-256, 1=Murmur3)           │
// │   hash[32]          raw bytes                                │
// │   signature_offset  uint32  (offset from data_offset)        │
// │   signature_len     uint16                                   │
// ├─────────────────────────────────────────────────────────────┤
// │ Signature Data                                               │
// │   raw signature bytes                                        │
// └─────────────────────────────────────────────────────────────┘
//
// ============================================================================

#pragma pack(push, 1)

/// On-disk NDB file header. Always 28 bytes.
struct NdbHeader {
    std::array<uint8_t, 4> magic{};
    uint32_t version = 0;
    uint32_t entry_count = 0;
    uint64_t bloom_offset = 0;
    uint64_t data_offset = 0;

    /// Verify this is a valid NDB header.
    [[nodiscard]] bool is_valid() const noexcept {
        return magic == kNdbMagic && version <= kNdbVersion;
    }
};

/// Single NDB entry: 42 bytes fixed + variable-length signature in data section.
struct NdbEntry {
    uint8_t hash_type = 0;                              // 0=SHA-256, 1=Murmur3
    std::array<uint8_t, kNdbMaxHashLen> hash{};         // 32 bytes (zero-padded for Murmur3)
    uint32_t signature_offset = 0;                       // offset from data_offset
    uint16_t signature_len = 0;                          // signature length in bytes

    /// Size of this struct on disk.
    static constexpr std::size_t kOnDiskSize = 1 + kNdbMaxHashLen + 4 + 2;  // 42 bytes
};

#pragma pack(pop)

// ============================================================================
// Hash Type Enum
// ============================================================================

enum class HashType : uint8_t {
    Sha256  = 0,
    Murmur3 = 1,
};

// ============================================================================
// NdbBuilder — constructs .ndb files
// ============================================================================

class NdbBuilder {
public:
    NdbBuilder() = default;

    /// Add a SHA-256 entry with the given hash and signature.
    void add_entry(const std::array<uint8_t, 32>& hash,
                   std::span<const uint8_t> signature);

    /// Add a Murmur3 32-bit entry. Hash is stored zero-padded to 32 bytes.
    void add_entry(uint32_t hash,
                   std::span<const uint8_t> signature);

    /// Number of entries added so far.
    [[nodiscard]] std::size_t entry_count() const noexcept {
        return entries_.size();
    }

    /// Write the .ndb file to disk. Returns true on success.
    [[nodiscard]] bool write(std::string_view path) const;

private:
    struct PendingEntry {
        NdbEntry header;
        std::vector<uint8_t> signature;
    };

    std::vector<PendingEntry> entries_;
};

// ============================================================================
// NdbReader — reads .ndb files via mmap
// ============================================================================

class NdbReader {
public:
    NdbReader() = default;

    /// Open and mmap an .ndb file. Returns true on success.
    [[nodiscard]] bool open(std::string_view path);

    /// Look up a SHA-256 hash. Returns a span of the signature data,
    /// or an empty span if not found. Zero-allocation in hot path.
    [[nodiscard]] std::span<const uint8_t> lookup(
        const std::array<uint8_t, 32>& hash) const;

    /// Look up a Murmur3 32-bit hash. Returns a span of the signature data,
    /// or an empty span if not found.
    [[nodiscard]] std::span<const uint8_t> lookup(uint32_t murmur3_hash) const;

    /// Number of entries in the database.
    [[nodiscard]] uint32_t entry_count() const noexcept;

    /// Whether the database is open and valid.
    [[nodiscard]] bool is_open() const noexcept;

private:
    std::unique_ptr<StreamReader> reader_;
    const NdbHeader* header_ = nullptr;
    const NdbEntry* entries_ = nullptr;

    /// Find an entry by raw 32-byte key using binary search.
    [[nodiscard]] const NdbEntry* find_entry(
        const std::array<uint8_t, 32>& key,
        uint8_t hash_type) const;
};

}  // namespace nocturne
