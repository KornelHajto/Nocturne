# Issue #1: CLI & Build System

## Status
done

## PR
#17

## Description
CMake build system with C++20, ASan/UBSan in Debug mode. Zero-allocation argument parser.

## Dependencies
None (foundation issue).

## Implementation
### Files Created
- `CMakeLists.txt` — C++20, ASan/UBSan, Threads
- `include/nocturne/version.h` — Version constants (0.1.0)
- `src/cli/arg_parser.h` — CLI parser header (string_view, span, no malloc)
- `src/cli/arg_parser.cpp` — Parser implementation (std::from_chars, bounds-checked)
- `src/main.cpp` — Entry point with --help, --version, --scan

### Key Decisions
- Zero-allocation: only string_view and span in hot path
- std::from_chars for integer parsing (no std::stoi)
- Strict bounds checking on argv access

### How to Test
```bash
./build/nocturne --help
./build/nocturne --version
./build/nocturne --scan /tmp
```

## Agent Notes
Foundation for all other issues. Must be merged first.
