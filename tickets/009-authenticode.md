# Issue #9: Authenticode Extraction

## Status
pending

## Description
Extract and verify Authenticode signatures from PE files.

## Dependencies
- #8 (pe_parser)

## Implementation
### Files To Create
- `include/nocturne/authenticode.h` — Authenticode class
- `src/core/authenticode.cpp` — Implementation

### Key Decisions
- Parse PE security directory (data directory index 4)
- Extract PKCS#7 signed data
- Verify certificate chain

## Agent Notes
Critical for Windows executable validation.
