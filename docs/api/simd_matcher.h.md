# SimdMatcher API Reference

SIMD-accelerated byte pattern matcher with scalar fallback. Supports SSE2 (16-byte) and AVX2 (32-byte) vectorized search paths, automatically detected at runtime.

**Header:** `nocturne/simd_matcher.h`
**Namespace:** `nocturne`

---

## Struct: `CpuFeatures`

Runtime capability flags, detected once via CPUID.

```cpp
struct CpuFeatures {
    bool sse2 = false;
    bool avx2 = false;
};
```

## Class: `SimdMatcher`

```cpp
class SimdMatcher {
public:
    [[nodiscard]] static std::optional<std::size_t>
    find_pattern(std::span<const uint8_t> haystack,
                 std::span<const uint8_t> needle);

    [[nodiscard]] static std::vector<std::pair<std::size_t, std::size_t>>
    find_all_patterns(std::span<const uint8_t> haystack,
                      const std::vector<std::span<const uint8_t>>& patterns);
};
```

## Methods

### `find_pattern(haystack, needle)`
Search for the first occurrence of `needle` in `haystack`.

**Parameters:**
- `haystack` — `std::span<const uint8_t>` — Data to search in.
- `needle` — `std::span<const uint8_t>` — Pattern to find.

**Returns:** `std::optional<std::size_t>` — Byte offset if found, `std::nullopt` otherwise.

**Zero-allocation:** Yes, for single-pattern search.

**Example:**
```cpp
#include "nocturne/simd_matcher.h"

std::vector<uint8_t> data = {/* ... */};
std::vector<uint8_t> pattern = {0xDE, 0xAD, 0xBE, 0xEF};

auto offset = nocturne::SimdMatcher::find_pattern(data, pattern);
if (offset) {
    std::cout << "Found at offset: " << *offset << std::endl;
}
```

### `find_all_patterns(haystack, patterns)`
Search for all occurrences of any pattern in `patterns`.

**Parameters:**
- `haystack` — `std::span<const uint8_t>` — Data to search in.
- `patterns` — `const std::vector<std::span<const uint8_t>>&` — Patterns to find.

**Returns:** `std::vector<std::pair<std::size_t, std::size_t>>` — Vector of (offset, pattern_index) pairs sorted by offset.

**Example:**
```cpp
std::vector<std::span<const uint8_t>> patterns = {pattern1, pattern2};
auto matches = nocturne::SimdMatcher::find_all_patterns(data, patterns);

for (const auto& [offset, idx] : matches) {
    std::cout << "Pattern " << idx << " at offset " << offset << std::endl;
}
```

## Performance

- **AVX2:** Searches 32 bytes per iteration.
- **SSE2:** Searches 16 bytes per iteration.
- **Scalar:** Falls back to byte-by-byte comparison.
- Automatic CPU feature detection at first call.
