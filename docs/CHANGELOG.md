# Changelog

All notable changes to Nocturne will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- Complete API documentation for all public headers
- User guide with installation, usage, and configuration instructions
- Developer guide with architecture, contributing, and code style guidelines
- Example code for every component
- `make docs` target for documentation generation

## [0.1.0] - 2024-01-15

### Phase 1 — Core Infrastructure
- **StreamReader**: Memory-mapped zero-copy file I/O
- **HashEngine**: SHA-256 and Murmur3 hash functions
- **CLI**: Command-line argument parser
- **Version**: Semantic versioning macros

### Phase 2 — Signature Database
- **NDB Database**: Binary hash signature format (NDB1)
- **Bloom Filter**: Probabilistic pre-filter for fast lookups
- **Corpus Ingest Tool**: CLI tool for building .ndb databases

### Phase 3 — PE Analysis
- **PE Parser**: Zero-copy PE32/PE32+ executable parser
  - DOS header, COFF header, Optional header parsing
  - Section table and data directory access
  - Section lookup by name
- **Authenticode**: WIN_CERTIFICATE extraction and PKCS#7 blob access

### Phase 4 — Pattern Matching
- **SIMD Matcher**: AVX2/NEON-accelerated byte pattern search
  - Runtime CPUID feature detection
  - Scalar fallback for unsupported platforms
  - Multi-pattern search with offset sorting
- **YARA Engine**: Rule parser and executor
  - String patterns (literal, hex, nocase)
  - Condition evaluation (any/all/none of them, and/or, filesize)
  - Rule metadata extraction

### Phase 5 — Concurrency & Live Updates
- **RCU Swap**: Lock-free atomic pointer swap
  - Epoch-based reclamation (EBR) for safe memory management
  - RAII EpochGuard for reader-side pinning
  - Template-based type-safe pointer management
- **DirCrawler**: Concurrent directory walker
  - Fixed-size thread pool
  - File extension filtering
  - Recursive traversal

### Phase 6 — Archive Handling
- **Archive Extractor**: ZIP archive support
  - Stream extraction (no temp files)
  - Archive-in-archive detection
  - Recursive unwrapping with configurable depth
  - Format detection via magic bytes

### Phase 7 — Output & Monitoring
- **Scan Result Writer**: Multi-format output
  - TEXT, JSON, CSV formats
  - Thread-safe result accumulation
  - Summary statistics tracking
- **TUI Monitor**: Terminal progress display
  - ANSI-based progress bar
  - Real-time file count and speed
  - Estimated time remaining

### Phase 8 — Documentation & Developer Experience
- API reference for all 15 public headers
- User guide (installation, usage, configuration)
- Developer guide (architecture, contributing, code style)
- Example code for every component
- Changelog and release notes
- `make docs` build target
