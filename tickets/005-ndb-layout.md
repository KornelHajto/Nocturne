# Issue #5: .ndb Binary Layout & Compiler

## Status
done

## PR
#21

## Description
Binary database format for hash signatures with builder and reader.

## Dependencies
- #3 (hash_engine for SHA-256)
- #2 (stream_reader for mmap)

## Implementation
### Files Created
- `include/nocturne/ndb.h` — NDB format structs + builder/reader
- `src/db/ndb.cpp` — Implementation

### Key Decisions
- Header: magic 'NDB1', version, entry_count, bloom_offset, data_offset
- Entries: hash_type + hash[32] + signature_offset + signature_len
- Builder sorts entries for deterministic output
- Reader uses binary search (O(log n))

### How to Test
```bash
# Build NDB from corpus
./build/corpus_ingest /path/to/samples -o signatures.ndb
```

## Agent Notes
Used by #6 (Bloom Filter), #14 (Corpus Ingest).
