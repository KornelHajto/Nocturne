# Issue #13: Archive Unwrapping

## Status
pending

## Description
Extract files from ZIP, 7z, and other archive formats.

## Dependencies
- #2 (stream_reader)

## Implementation
### Files To Create
- `include/nocturne/archive.h` — ArchiveExtractor class
- `src/core/archive.cpp` — Implementation

### Key Decisions
- Support ZIP and 7z formats
- Stream extraction (no temp files)
- Recursive unwrapping (archive in archive)

## Agent Notes
Malware often hides in archives.
