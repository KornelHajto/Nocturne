# Issue #2: Zero-Copy StreamReader

## Status
done

## PR
#18

## Description
Memory-mapped file reader with RAII and bounds-checked typed reads.

## Dependencies
None (foundation issue).

## Implementation
### Files Created
- `include/nocturne/stream_reader.h` — StreamReader class
- `src/core/stream_reader.cpp` — mmap/RAII implementation

### Key Decisions
- mmap in constructor, munmap + close in destructor
- Move semantics (non-copyable)
- read<T>(offset) for typed reads with bounds checking
- data(), size(), view() for raw access

### How to Test
```bash
# Reads /etc/hostname
./build/nocturne --scan /etc/hostname
```

## Agent Notes
Used by #5 (NDB), #8 (PE Parser), #11 (SIMD Matcher).
