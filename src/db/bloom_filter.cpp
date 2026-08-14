#include "nocturne/bloom_filter.h"
#include "nocturne/hash_engine.h"

#include <algorithm>
#include <cassert>
#include <vector>

namespace nocturne {

BloomFilter::BloomFilter(std::size_t bit_size_bytes, std::uint32_t num_hashes)
    : bit_count_(bit_size_bytes * 8),
      num_hashes_(num_hashes) {
    assert(bit_size_bytes > 0);
    assert(num_hashes > 0);
    // Round up to next 64-bit word boundary.
    const std::size_t word_count = (bit_count_ + 63) / 64;
    bits_.assign(word_count, 0ULL);
}

void BloomFilter::insert(std::span<const std::uint8_t> key) {
    for (std::uint32_t k = 0; k < num_hashes_; ++k) {
        const std::size_t pos = hash_position(key, k);
        const std::size_t word = pos / 64;
        const std::size_t bit  = pos % 64;
        bits_[word] |= (1ULL << bit);
    }
}

bool BloomFilter::might_contain(std::span<const std::uint8_t> key) const {
    for (std::uint32_t k = 0; k < num_hashes_; ++k) {
        const std::size_t pos = hash_position(key, k);
        const std::size_t word = pos / 64;
        const std::size_t bit  = pos % 64;
        if ((bits_[word] & (1ULL << bit)) == 0) {
            return false;
        }
    }
    return true;
}

void BloomFilter::clear() noexcept {
    std::fill(bits_.begin(), bits_.end(), 0ULL);
}

std::size_t BloomFilter::hash_position(std::span<const std::uint8_t> key,
                                        std::uint32_t k) const noexcept {
    // Double-hashing scheme: h_i(x) = (h1(x) + i * h2(x)) mod m
    // This gives k independent hash functions from just 2 Murmur3 calls.
    const uint32_t h1 = nocturne::murmur3_32(key, 0x9747b28c);
    const uint32_t h2 = nocturne::murmur3_32(key, 0x4fa1c1a7);
    const uint64_t combined = static_cast<uint64_t>(h1) +
                              static_cast<uint64_t>(k) * static_cast<uint64_t>(h2);
    return combined % bit_count_;
}

}  // namespace nocturne
