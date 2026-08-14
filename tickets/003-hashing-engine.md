# Issue #3: Hashing Engine

## Status
done

## PR
#19

## Description
SHA-256 and Murmur3 hash functions from scratch. Zero-allocation.

## Dependencies
None (foundation issue).

## Implementation
### Files Created
- `include/nocturne/hash_engine.h` — Hash function headers
- `src/core/hash_engine.cpp` — Full implementations

### Key Decisions
- SHA-256: 64-round implementation per FIPS 180-4
- MurmurHash3 32-bit for Bloom filter
- sha256_file() for direct file hashing
- sha256_to_hex() for display

### How to Test
```bash
./build/nocturne  # shows "hash engine ready"
```

## Agent Notes
Used by #5 (NDB), #6 (Bloom Filter), #14 (Corpus Ingest).
