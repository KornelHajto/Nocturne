# NDB Database API Reference

Binary signature database format and lookup engine. Uses a compact on-disk format with Bloom filter acceleration for fast hash lookups.

**Header:** `nocturne/ndb.h`
**Namespace:** `nocturne`

---

## Constants

| Name | Type | Value | Description |
|------|------|-------|-------------|
| `kNdbMagic` | `std::array<uint8_t, 4>` | `{'N','D','B','1'}` | File magic bytes |
| `kNdbVersion` | `uint32_t` | `1` | Current format version |
| `kNdbMaxHashLen` | `uint32_t` | `32` | Max hash length (SHA-256) |
| `kNdbEntrySize` | `std::size_t` | `42` | Fixed entry size (1+32+4+2+3 padding) |

## Binary Format

```
┌─────────────────────────────────────────────────────────────┐
│ NdbHeader (28 bytes)                                        │
│   magic[4]          'NDB1'                                  │
│   version           uint32                                  │
│   entry_count       uint32                                  │
│   bloom_offset      uint64                                  │
│   data_offset       uint64                                  │
├─────────────────────────────────────────────────────────────┤
│ Bloom Filter (reserved, zeroed)                             │
├─────────────────────────────────────────────────────────────┤
│ NdbEntry[] (entry_count x 42 bytes each)                    │
│   hash_type         uint8  (0=SHA-256, 1=Murmur3)           │
│   hash[32]          raw bytes                                │
│   signature_offset  uint32  (offset from data_offset)        │
│   signature_len     uint16                                   │
├─────────────────────────────────────────────────────────────┤
│ Signature Data                                               │
│   raw signature bytes                                        │
└─────────────────────────────────────────────────────────────┘
```

## Classes

### `NdbEntry`
Represents a single hash-signature mapping in the database.

```cpp
struct NdbEntry {
    uint8_t  hash_type;        // 0 = SHA-256, 1 = Murmur3
    uint8_t  hash[32];         // Raw hash bytes
    uint32_t signature_offset; // Offset from data section start
    uint16_t signature_len;    // Length of signature data
};
```

### `NdbDatabase`
Memory-mapped NDB database with Bloom filter acceleration.

```cpp
class NdbDatabase {
public:
    explicit NdbDatabase(const StreamReader& reader);
    ~NdbDatabase() = default;

    // Non-copyable, movable
    NdbDatabase(const NdbDatabase&) = delete;
    NdbDatabase& operator=(const NdbDatabase&) = delete;
    NdbDatabase(NdbDatabase&&) noexcept = default;
    NdbDatabase& operator=(NdbDatabase&&) noexcept = default;

    [[nodiscard]] bool lookup(std::span<const uint8_t> hash) const;
    [[nodiscard]] std::size_t entry_count() const noexcept;
    [[nodiscard]] uint32_t version() const noexcept;
};
```

## Usage

### Loading and querying the database
```cpp
#include "nocturne/stream_reader.h"
#include "nocturne/ndb.h"
#include "nocturne/hash_engine.h"

nocturne::StreamReader reader("signatures.ndb");
nocturne::NdbDatabase db(reader);

// Hash a file
auto digest = nocturne::sha256(file_data);

// Check if hash is in the database
if (db.lookup(digest)) {
    std::cout << "Signature found!" << std::endl;
}
```

### Database statistics
```cpp
std::cout << "Entries: " << db.entry_count() << std::endl;
std::cout << "Version: " << db.version() << std::endl;
```
