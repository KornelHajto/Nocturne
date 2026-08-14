#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace nocturne {

/// SIMD-accelerated byte pattern matcher with scalar fallback.
///
/// Supports SSE2 (16-byte) and AVX2 (32-byte) vectorised search paths,
/// automatically detected at runtime via CPUID. Falls back to scalar
/// comparison on platforms without SIMD support.
class SimdMatcher {
public:
    /// Runtime capability flags, detected once via CPUID.
    struct CpuFeatures {
        bool sse2 = false;
        bool avx2 = false;
    };

    /// Search for the first occurrence of `needle` in `haystack`.
    /// Returns the byte offset if found, std::nullopt otherwise.
    /// Zero-allocation in hot path for single-pattern search.
    [[nodiscard]] static std::optional<std::size_t>
    find_pattern(std::span<const uint8_t> haystack,
                 std::span<const uint8_t> needle);

    /// Search for all occurrences of any pattern in `patterns`.
    /// Returns vector of (offset, pattern_index) pairs sorted by offset.
    [[nodiscard]] static std::vector<std::pair<std::size_t, std::size_t>>
    find_all_patterns(std::span<const uint8_t> haystack,
                      std::span<const std::span<const uint8_t>> patterns);

private:
    [[nodiscard]] static const CpuFeatures& cpu_features();
};

}  // namespace nocturne
