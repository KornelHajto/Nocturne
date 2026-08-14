# Hash Engine API Reference

Cryptographic and non-cryptographic hash functions for file identification and signature lookup.

**Header:** `nocturne/hash_engine.h`
**Namespace:** `nocturne`

---

## Functions

### `sha256(data)`
Compute SHA-256 hash of arbitrary-length data.

**Parameters:**
- `data` — `std::span<const uint8_t>` — Input data.

**Returns:** `std::array<uint8_t, 32>` — 32-byte SHA-256 digest.

**Zero-allocation:** Yes, in hot path.

**Example:**
```cpp
#include "nocturne/hash_engine.h"

std::array<uint8_t, 32> digest = nocturne::sha256(data_span);
```

### `murmur3_32(data, seed)`
Compute MurmurHash3 32-bit hash of arbitrary-length data.

**Parameters:**
- `data` — `std::span<const uint8_t>` — Input data.
- `seed` — `uint32_t` — Hash seed (default: 0).

**Returns:** `uint32_t` — 32-bit hash value.

**Zero-allocation:** Yes, in hot path.

**Example:**
```cpp
uint32_t hash = nocturne::murmur3_32(data_span, 0);
```

### `sha256_file(path)`
Compute SHA-256 hash of a file at the given path.

**Parameters:**
- `path` — `const char*` — File path.

**Returns:** `std::array<uint8_t, 32>` — 32-byte digest, or all-zero array on failure.

**Example:**
```cpp
auto digest = nocturne::sha256_file("/path/to/file.exe");
```

### `sha256_to_hex(digest)`
Convert a SHA-256 digest to a lowercase hex string.

**Parameters:**
- `digest` — `const std::array<uint8_t, 32>&` — SHA-256 digest.

**Returns:** `std::array<char, 64>` — Null-terminated hex string.

**Example:**
```cpp
auto digest = nocturne::sha256(data_span);
auto hex = nocturne::sha256_to_hex(digest);
std::string hex_str(hex.data(), 64);
```
