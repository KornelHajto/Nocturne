#include "nocturne/simd_matcher.h"
#include "nocturne/platform.h"

#include <algorithm>
#include <cstring>

// ============================================================================
// Platform-specific SIMD includes
// ============================================================================
#ifdef NOCTURNE_COMPILER_MSVC
    #ifdef NOCTURNE_HAS_AVX2
        #include <immintrin.h>
    #elif defined(NOCTURNE_HAS_SSE2)
        #include <emmintrin.h>
    #endif
#else
    #if defined(__SSE2__) || defined(__AVX2__)
        #include <cpuid.h>
    #endif
    #ifdef __SSE2__
        #include <emmintrin.h>
    #endif
    #ifdef __AVX2__
        #include <immintrin.h>
    #endif
#endif

namespace nocturne {

// ============================================================================
// CPU feature detection
// ============================================================================
namespace {

SimdMatcher::CpuFeatures detect_cpu_features() {
    SimdMatcher::CpuFeatures f;

#if defined(NOCTURNE_HAS_AVX2)
    f.sse2 = true;
    f.avx2 = true;

    #ifdef NOCTURNE_COMPILER_MSVC
    // MSVC: use __cpuidex for AVX2 detection
    int info[4]{};
    __cpuidex(info, 7, 0);
    if (!(info[1] & (1 << 5))) {  // EBX bit 5 = AVX2
        f.avx2 = false;
    }
    #else
    // GCC/Clang: use __get_cpuid_count
    unsigned int eax, ebx, ecx, edx;
    if (__get_cpuid_count(7, 0, &eax, &ebx, &ecx, &edx)) {
        if (!(ebx & (1u << 5))) {  // EBX bit 5 = AVX2
            f.avx2 = false;
        }
    }
    #endif

#elif defined(NOCTURNE_HAS_SSE2)
    f.sse2 = true;
#endif

    return f;
}

}  // namespace

const SimdMatcher::CpuFeatures& SimdMatcher::cpu_features() {
    static const CpuFeatures features = detect_cpu_features();
    return features;
}

// ============================================================================
// Scalar fallback
// ============================================================================
namespace {

/// Byte-by-byte search. Guaranteed portable, no SIMD required.
std::optional<std::size_t>
scalar_find(std::span<const uint8_t> haystack,
            std::span<const uint8_t> needle) {
    if (needle.empty()) return 0;
    if (needle.size() > haystack.size()) return std::nullopt;

    const std::size_t h_len = haystack.size();
    const std::size_t n_len = needle.size();
    const std::size_t limit = h_len - n_len;

    for (std::size_t i = 0; i <= limit; ++i) {
        bool match = true;
        for (std::size_t j = 0; j < n_len; ++j) {
            if (haystack[i + j] != needle[j]) {
                match = false;
                break;
            }
        }
        if (match) return i;
    }
    return std::nullopt;
}

}  // namespace

// ============================================================================
// SSE2 path
// ============================================================================

#ifdef NOCTURNE_HAS_SSE2
namespace {

// Portable count-trailing-zeros (works on GCC, Clang, and MSVC)
inline unsigned ctz32(uint32_t x) {
#ifdef NOCTURNE_COMPILER_MSVC
    unsigned long index;
    _BitScanForward(&index, x);
    return static_cast<unsigned>(index);
#else
    return static_cast<unsigned>(__builtin_ctz(x));
#endif
}

std::optional<std::size_t>
sse2_find(std::span<const uint8_t> haystack,
          std::span<const uint8_t> needle) {
    if (needle.empty()) return 0;
    if (needle.size() > haystack.size()) return std::nullopt;

    const uint8_t* h = haystack.data();
    const std::size_t h_len = haystack.size();
    const uint8_t* n = needle.data();
    const std::size_t n_len = needle.size();

    // Broadcast the first needle byte to all 16 lanes.
    const __m128i first = _mm_set1_epi8(static_cast<char>(n[0]));
    const __m128i* h128 = reinterpret_cast<const __m128i*>(h);

    // Number of full 16-byte chunks we can safely load.
    const std::size_t simd_end = (h_len >= n_len)
        ? (h_len - n_len + 1)
        : 0;
    const std::size_t chunks = simd_end / 16;
    const std::size_t remainder_start = chunks * 16;

    for (std::size_t i = 0; i < chunks; ++i) {
        // Load 16 bytes and compare with first needle byte.
        __m128i block = _mm_loadu_si128(h128 + i);
        __m128i cmp = _mm_cmpeq_epi8(block, first);
        uint32_t mask = static_cast<uint32_t>(_mm_movemask_epi8(cmp));

        while (mask != 0) {
            unsigned bit = ctz32(mask);
            std::size_t offset = i * 16 + bit;

            // Bounds check.
            if (offset + n_len > h_len) {
                mask &= mask - 1;  // clear lowest bit
                continue;
            }

            // Full verification.
            if (std::memcmp(h + offset + 1, n + 1, n_len - 1) == 0) {
                return offset;
            }
            mask &= mask - 1;
        }
    }

    // Scalar tail for remaining bytes.
    for (std::size_t i = remainder_start; i <= h_len - n_len; ++i) {
        if (std::memcmp(h + i, n, n_len) == 0) return i;
    }

    return std::nullopt;
}

}  // namespace
#endif  // NOCTURNE_HAS_SSE2

// ============================================================================
// AVX2 path
// ============================================================================

#ifdef NOCTURNE_HAS_AVX2
namespace {

std::optional<std::size_t>
avx2_find(std::span<const uint8_t> haystack,
          std::span<const uint8_t> needle) {
    if (needle.empty()) return 0;
    if (needle.size() > haystack.size()) return std::nullopt;

    const uint8_t* h = haystack.data();
    const std::size_t h_len = haystack.size();
    const uint8_t* n = needle.data();
    const std::size_t n_len = needle.size();

    // Broadcast the first needle byte to all 32 lanes.
    const __m256i first = _mm256_set1_epi8(static_cast<char>(n[0]));
    const __m256i* h256 = reinterpret_cast<const __m256i*>(h);

    const std::size_t simd_end = (h_len >= n_len)
        ? (h_len - n_len + 1)
        : 0;
    const std::size_t chunks = simd_end / 32;
    const std::size_t remainder_start = chunks * 32;

    for (std::size_t i = 0; i < chunks; ++i) {
        __m256i block = _mm256_loadu_si256(h256 + i);
        __m256i cmp = _mm256_cmpeq_epi8(block, first);
        uint32_t mask = static_cast<uint32_t>(_mm256_movemask_epi8(cmp));

        while (mask != 0) {
            unsigned bit = ctz32(mask);
            std::size_t offset = i * 32 + bit;

            if (offset + n_len > h_len) {
                mask &= mask - 1;
                continue;
            }

            if (std::memcmp(h + offset + 1, n + 1, n_len - 1) == 0) {
                return offset;
            }
            mask &= mask - 1;
        }
    }

    // Scalar tail for remaining bytes.
    for (std::size_t i = remainder_start; i <= h_len - n_len; ++i) {
        if (std::memcmp(h + i, n, n_len) == 0) return i;
    }

    return std::nullopt;
}

}  // namespace
#endif  // NOCTURNE_HAS_AVX2

// ============================================================================
// Public API — runtime dispatch
// ============================================================================

std::optional<std::size_t>
SimdMatcher::find_pattern(std::span<const uint8_t> haystack,
                          std::span<const uint8_t> needle) {
    const auto& features = cpu_features();

#if defined(NOCTURNE_HAS_AVX2)
    if (features.avx2) {
        return avx2_find(haystack, needle);
    }
#endif

#if defined(NOCTURNE_HAS_SSE2)
    if (features.sse2) {
        return sse2_find(haystack, needle);
    }
#endif

    return scalar_find(haystack, needle);
}

std::vector<std::pair<std::size_t, std::size_t>>
SimdMatcher::find_all_patterns(
    std::span<const uint8_t> haystack,
    std::span<const std::span<const uint8_t>> patterns) {
    std::vector<std::pair<std::size_t, std::size_t>> results;

    for (std::size_t pid = 0; pid < patterns.size(); ++pid) {
        auto pos = find_pattern(haystack, patterns[pid]);
        if (pos.has_value()) {
            results.emplace_back(*pos, pid);
        }
    }

    // Sort by offset for deterministic output.
    std::sort(results.begin(), results.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });

    return results;
}

}  // namespace nocturne
