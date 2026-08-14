# Issue #11: SIMD Pattern Matcher

## Status
done

## PR
Merged directly to master

## Description
SSE2/AVX2-accelerated byte pattern matching with scalar fallback.

## Dependencies
- #2 (stream_reader)

## Implementation
### Files Created
- `include/nocturne/simd_matcher.h` — SimdMatcher class
- `src/signatures/simd_matcher.cpp` — SSE2/AVX2/scalar implementations

### Key Decisions
- Runtime CPUID dispatch (SSE2 16-byte, AVX2 32-byte)
- Scalar fallback for non-x86 platforms
- find_pattern() and find_all_patterns()
- Zero-allocation hot path

### How to Test
- Used internally for signature matching

## Agent Notes
Used by #12 (YARA Integration).
