# Nocturne Architecture

## Overview

Nocturne is a high-performance antivirus scanner built on:
- **Zero-copy I/O**: mmap-based file reading
- **Lock-free database**: .ndb format with atomic hot-swap
- **SIMD signatures**: AVX2/NEON pattern matching
- **Modular design**: Each component is independently testable

## Components

### StreamReader (Phase 1)
Memory-mapped file reader with bounds checking.

### Hashing Engine (Phase 1)
SHA-256 and Murmur3 for file identification.

### NDB Database (Phase 2)
Binary format for hash signatures with Bloom filter acceleration.

### PE Parser (Phase 3)
Executable analysis using zero-copy pointer arithmetic.

### Signature Engine (Phase 4)
SIMD pattern matching and YARA rule evaluation.

## Data Flow

```
File -> StreamReader -> HashEngine -> NdbLookup -> (PE Parser) -> Scanner -> Result
```
