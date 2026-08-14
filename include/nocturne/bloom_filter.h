#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace nocturne {

/// Bloom filter for probabilistic set membership queries.
/// Uses MurmurHash3 with k independent seeds for k hash functions.
/// Zero-allocation in hot path (insert / might_contain).
class BloomFilter {
public:
    /// Construct a bloom filter with the given bit-array size (in bytes).
    /// num_hashes controls the number of hash seeds (k).
    /// Both parameters are fixed at construction time.
    BloomFilter(std::size_t bit_size_bytes, std::uint32_t num_hashes);

    ~BloomFilter() = default;

    // Non-copyable, movable.
    BloomFilter(const BloomFilter&) = delete;
    BloomFilter& operator=(const BloomFilter&) = delete;
    BloomFilter(BloomFilter&&) noexcept = default;
    BloomFilter& operator=(BloomFilter&&) noexcept = default;

    /// Insert a key into the filter.
    void insert(std::span<const std::uint8_t> key);

    /// Returns true if the key *might* be in the filter (true positive or false positive).
    /// Returns false only if the key is *definitely* not in the filter.
    [[nodiscard]] bool might_contain(std::span<const std::uint8_t> key) const;

    /// Number of bits in the filter.
    [[nodiscard]] std::size_t bit_count() const noexcept { return bits_.size() * 8; }

    /// Number of hash functions (seeds).
    [[nodiscard]] std::uint32_t num_hashes() const noexcept { return num_hashes_; }

    /// Reset all bits to zero.
    void clear() noexcept;

private:
    /// Compute the k-th hash position for the given key.
    [[nodiscard]] std::size_t hash_position(std::span<const std::uint8_t> key,
                                            std::uint32_t k) const noexcept;

    std::vector<std::uint64_t> bits_;  // packed bit array (64-bit words)
    std::size_t                     bit_count_;
    std::uint32_t                   num_hashes_;
};

}  // namespace nocturne
