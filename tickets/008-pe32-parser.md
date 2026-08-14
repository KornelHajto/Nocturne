# Issue #8: PE32/PE32+ Parser

## Status
done

## PR
#24

## Description
Zero-copy PE executable parser using pointer arithmetic.

## Dependencies
- #2 (stream_reader)

## Implementation
### Files Created
- `include/nocturne/pe_parser.h` — PeParser class with packed structs
- `src/core/pe_parser.cpp` — Full implementation

### Key Decisions
- Packed structs for on-disk format (no alignment padding)
- Supports both PE32 (32-bit) and PE32+ (64-bit)
- Validates MZ → PE signature → COFF → optional header
- Zero-copy: pointers into mmap'd memory
- Bounds-checked: every offset validated

### How to Test
```bash
# Parse a PE file
./build/nocturne --scan /path/to/file.exe
```

## Agent Notes
Used by #9 (Authenticode), #10 (Fuzzing Harness).
