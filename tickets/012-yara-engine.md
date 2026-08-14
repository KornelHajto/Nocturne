# Issue #12: YARA Integration

## Status
pending

## Description
YARA rule engine for advanced pattern matching.

## Dependencies
- #2 (stream_reader)
- #11 (simd_matcher)

## Implementation
### Files To Create
- `include/nocturne/yara_engine.h` — YaraEngine class
- `src/signatures/yara_engine.cpp` — Implementation

### Key Decisions
- Parse YARA rule files
- Compile rules to internal representation
- Use SIMD matcher for pattern execution

## Agent Notes
Enables community YARA rule sharing.
