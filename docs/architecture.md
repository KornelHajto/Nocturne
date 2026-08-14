# Nocturne Architecture

## Overview

Nocturne is a high-performance open-source antivirus engine built for speed and security. It combines zero-copy I/O, lock-free data structures, and SIMD-accelerated pattern matching into a modular, extensible scanner.

### Design Goals

- **Zero-copy I/O** — mmap-based file reading eliminates buffer copies
- **Lock-free database** — Atomic hot-swap for signature updates without downtime
- **SIMD signatures** — AVX2/NEON pattern matching for maximum throughput
- **Modular design** — Each component is independently testable and replaceable

## System Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                         CLI / Entry Point                        │
│                         src/cli/arg_parser                       │
└──────────────────────────────┬──────────────────────────────────┘
                               │
┌──────────────────────────────▼──────────────────────────────────┐
│                          Pipeline                                │
│                    pipeline.py / main.cpp                        │
└──────┬────────────┬─────────────┬────────────┬─────────────────┘
       │            │             │            │
┌──────▼──────┐ ┌───▼────┐ ┌─────▼─────┐ ┌───▼──────────┐
│   Scanner   │ │   DB   │ │Signature  │ │   Archive    │
│  (core)     │ │ Lookup │ │  Engine   │ │  Extractor   │
│             │ │        │ │           │ │              │
│ StreamReader│ │  NDB   │ │SimdMatcher│ │ArchiveExtract│
│ PeParser    │ │ Bloom  │ │YaraEngine │ │              │
│ Authenticode│ │ RcuSwap│ │           │ │              │
│ HashEngine  │ │        │ │           │ │              │
└──────┬──────┘ └───┬────┘ └─────┬─────┘ └───┬──────────┘
       │            │             │            │
┌──────▼────────────▼─────────────▼────────────▼─────────────────┐
│                     Output / Reporting                          │
│             ScanResultWriter  │  TuiMonitor  │  Logger          │
└─────────────────────────────────────────────────────────────────┘
```

## Components

### Core Layer (`src/core/`)

| Component | Header | Description |
|-----------|--------|-------------|
| **StreamReader** | `stream_reader.h` | Memory-mapped file reader with bounds checking. All file I/O flows through this. |
| **HashEngine** | `hash_engine.h` | SHA-256 and Murmur3 hashing. Zero-allocation in hot path. |
| **PeParser** | `pe_parser.h` | PE32/PE32+ executable parser using zero-copy pointer arithmetic. |
| **Authenticode** | `authenticode.h` | Extracts WIN_CERTIFICATE and PKCS#7 signed data from PE files. |
| **DirCrawler** | `dir_crawler.h` | Concurrent directory traversal with configurable thread pool. |

### Database Layer (`src/db/`)

| Component | Header | Description |
|-----------|--------|-------------|
| **NdbDatabase** | `ndb.h` | Lock-free read-only accessor for NDB signature files. |
| **NdbWriter** | `ndb.h` | Builds and serializes NDB signature databases. |
| **BloomFilter** | `bloom_filter.h` | Probabilistic filter for fast negative lookups before database access. |
| **RcuSwap** | `rcu_swap.h` | Epoch-based reclamation for safe lock-free pointer swaps during hot-swap. |

### Signature Layer (`src/signatures/`)

| Component | Header | Description |
|-----------|--------|-------------|
| **SimdMatcher** | `simd_matcher.h` | SIMD-accelerated byte pattern matching with AVX2/SSE2/scalar fallback. |
| **YaraEngine** | `yara_engine.h` | Parses and evaluates YARA rules against in-memory buffers. |

### Output Layer

| Component | Header | Description |
|-----------|--------|-------------|
| **ScanResultWriter** | `scan_result.h` | Thread-safe multi-format output (JSON, CSV, TEXT). |
| **TuiMonitor** | `tui_monitor.h` | ANSI terminal progress bar with speed metrics. |
| **Logger** | `logger.h` | Thread-safe structured logging with configurable levels. |

### CLI (`src/cli/`)

| Component | Header | Description |
|-----------|--------|-------------|
| **ArgParser** | `arg_parser.h` | Command-line argument parsing for the nocturne binary. |

## Data Flow

A typical scan follows this path:

```
1. CLI parses arguments (ArgParser)
2. DirCrawler discovers files in the target directory
3. For each file:
   a. StreamReader memory-maps the file (zero-copy)
   b. HashEngine computes SHA-256 of file contents
   c. BloomFilter checks if hash might be in the database (fast negative check)
   d. If bloom filter passes → NdbDatabase.lookup() finds signature match
   e. PeParser parses PE structure (if executable)
   f. Authenticode extracts signature info (if PE)
   g. SimdMatcher searches for byte patterns (if applicable)
   h. YaraEngine evaluates YARA rules (if rules loaded)
   i. ArchiveExtractor unwraps nested archives (if archive detected)
4. ScanResultWriter accumulates results (thread-safe)
5. TuiMonitor displays real-time progress
6. Results output in chosen format (JSON/CSV/TEXT)
```

## Database Hot-Swap

Nocturne supports updating the signature database without restarting:

```
┌──────────────┐     RcuSwap::store()     ┌──────────────┐
│  Old Database │ ──────────────────────►  │  New Database │
│  (readers     │   EpochManager defers    │  (active)     │
│   still       │   old pointer for        │               │
│   active)     │   safe reclamation)      │               │
└──────────────┘                           └──────────────┘
```

- Writers call `RcuSwap::store(new_db)` to atomically swap the database pointer
- The old database is deferred via `EpochManager` — it's only freed when no reader holds a reference
- Readers use `EpochGuard` to pin themselves to the current epoch during reads
- This ensures zero downtime and no data races

## NDB Binary Format

The Nocturne Database (NDB) format is a compact binary signature store:

```
┌─────────────────────────────────────────────┐
│ NdbHeader (28 bytes)                         │
│   magic[4]          'NDB1'                   │
│   version           uint32                   │
│   entry_count       uint32                   │
│   bloom_offset      uint64                   │
│   data_offset       uint64                   │
├─────────────────────────────────────────────┤
│ Bloom Filter (reserved, zeroed)              │
├─────────────────────────────────────────────┤
│ NdbEntry[] (entry_count × 42 bytes each)     │
│   hash_type         uint8  (0=SHA-256, 1=M3) │
│   hash[32]          raw bytes                 │
│   signature_offset  uint32                    │
│   signature_len     uint16                    │
├─────────────────────────────────────────────┤
│ Signature Data                                │
│   raw signature bytes                         │
└─────────────────────────────────────────────┘
```

## Thread Safety Model

| Component | Concurrency Model |
|-----------|-------------------|
| StreamReader | Read-only after construction; safe for concurrent reads |
| NdbDatabase | Read-only after construction; safe for concurrent reads |
| RcuSwap | Lock-free atomic swap with epoch-based reclamation |
| DirCrawler | Thread pool with mutex-protected work queue |
| ScanResultWriter | Mutex-protected result accumulation |
| Logger | Recursive mutex singleton |
| SimdMatcher | Stateless static methods; fully concurrent |
| YaraEngine | Stateful but read-only after `parse()`; safe for concurrent `scan()` |

## Performance Considerations

- **Zero-copy I/O** — mmap eliminates read() → kernel → user-space copies
- **Bloom filter pre-filter** — Avoids database lookups for non-matching hashes (typically 99%+ negative rate)
- **SIMD pattern matching** — AVX2 processes 32 bytes per instruction vs. 1 byte scalar
- **Lock-free reads** — No mutex contention during scanning
- **Thread pool** — DirCrawler uses fixed thread count to avoid over-subscription

## Extending Nocturne

See [contributing.md](contributing.md) for the full guide on adding new components. Key principles:

1. New components go in `include/nocturne/<name>.h` (public API) and `src/<category>/<name>.cpp` (implementation)
2. Use `std::span<const uint8_t>` for data input — never copy unless necessary
3. All public methods need Doxygen documentation
4. Write tests in `tests/test_<name>.cpp`
5. Update this file and `api.md` when adding public API

## Further Reading

- [API Reference](api.md) — Complete header-by-header documentation
- [Contributing Guide](contributing.md) — Development workflow and coding standards
