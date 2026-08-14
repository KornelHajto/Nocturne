# Issue #10: Fuzzing Harness

## Status
pending

## Description
libFuzzer/AFL++ harness for PE parser fuzzing.

## Dependencies
- #8 (pe_parser)

## Implementation
### Files To Create
- `tests/fuzz_pe_parser.cpp` — Fuzzing entry point

### Key Decisions
- LLVM libFuzzer compatible
- Feeds arbitrary bytes to PeParser::parse()
- ASan/UBSan enabled

## Agent Notes
Finds crashes and edge cases in PE parser.
