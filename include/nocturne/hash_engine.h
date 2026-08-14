#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace nocturne {

/// Compute SHA-256 hash of arbitrary-length data.
/// Returns 32-byte digest. Zero-allocation in hot path.
[[nodiscard]] std::array<uint8_t, 32> sha256(std::span<const uint8_t> data);

/// Compute MurmurHash3 32-bit hash of arbitrary-length data.
/// Returns 32-bit hash. Zero-allocation in hot path.
[[nodiscard]] uint32_t murmur3_32(std::span<const uint8_t> data, uint32_t seed = 0);

/// Compute SHA-256 hash of a file at the given path.
/// Reads the file and returns 32-byte digest.
/// Returns all-zero array on failure.
[[nodiscard]] std::array<uint8_t, 32> sha256_file(const char* path);

/// Convert a SHA-256 digest to a lowercase hex string.
[[nodiscard]] std::array<char, 64> sha256_to_hex(const std::array<uint8_t, 32>& digest);

}  // namespace nocturne
