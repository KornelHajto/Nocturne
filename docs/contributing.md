# Contributing to Nocturne

Thank you for your interest in contributing to Nocturne! This guide covers the development workflow, coding standards, and architecture conventions.

## Table of Contents

- [Getting Started](#getting-started)
- [Development Setup](#development-setup)
- [Project Structure](#project-structure)
- [Coding Standards](#coding-standards)
- [Architecture Principles](#architecture-principles)
- [Adding a New Component](#adding-a-new-component)
- [Testing](#testing)
- [Building](#building)
- [Submitting Changes](#submitting-changes)

---

## Getting Started

1. **Fork** the repository on Forgejo/GitHub
2. **Clone** your fork:
   ```bash
   git clone http://localhost:3000/<your-user>/nocturne.git
   cd nocturne
   ```
3. **Create a feature branch**:
   ```bash
   git checkout -b feature/my-feature
   ```
4. **Build and test** (see [Building](#building) below)

---

## Development Setup

### Prerequisites

- **C++20** compiler (GCC 12+ or Clang 16+)
- **CMake** 3.20+
- **POSIX system** (Linux or macOS) — `mmap` and POSIX threads are required

### Build Commands

```bash
# Debug build with sanitizers
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel $(nproc)

# Release build
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel $(nproc)
```

### Sanitizers

Debug builds enable AddressSanitizer and UndefinedBehaviorSanitizer. If you see sanitizer warnings, they are treated as bugs — fix them before submitting.

---

## Project Structure

```
nocturne/
├── include/nocturne/         # Public API headers (the stable interface)
│   ├── stream_reader.h       # Zero-copy memory-mapped I/O
│   ├── hash_engine.h         # SHA-256 and Murmur3 hashing
│   ├── bloom_filter.h        # Probabilistic set membership
│   ├── ndb.h                 # NDB signature database
│   ├── pe_parser.h           # PE32/PE32+ parser
│   ├── authenticode.h        # Authenticode signature extraction
│   ├── simd_matcher.h        # SIMD-accelerated pattern matching
│   ├── yara_engine.h         # YARA rule engine
│   ├── dir_crawler.h         # Concurrent directory traversal
│   ├── archive.h             # ZIP archive extraction
│   ├── rcu_swap.h            # Lock-free atomic pointer swap
│   ├── scan_result.h         # Multi-format result output
│   ├── tui_monitor.h         # Terminal progress display
│   ├── logger.h              # Structured logging
│   └── version.h             # Build version macros
├── src/                      # Implementation files
│   ├── core/                 # Core components (stream_reader, hash_engine, etc.)
│   ├── db/                   # Database layer (ndb, bloom_filter, rcu_swap)
│   ├── cli/                  # Command-line interface
│   ├── signatures/           # Signature engines (simd_matcher, yara_engine)
│   ├── tui/                  # Terminal UI
│   └── main.cpp              # Entry point
├── tests/                    # Unit and integration tests
├── rules/                    # YARA rule files
├── tools/                    # Benchmarking and utilities
├── docs/                     # Documentation
├── include/                  # Public headers
├── CMakeLists.txt            # Build configuration
└── dashboard.html            # Agent coordination dashboard
```

### Key Boundaries

- **`include/nocturne/`** — Public API headers. Changes here affect all consumers.
- **`src/`** — Private implementation. Safe to refactor without breaking the API.
- **`tests/`** — All tests go here. Each component should have corresponding tests.

---

## Coding Standards

### C++ Style

- **C++20** — Use modern features (`std::span`, `std::string_view`, structured bindings, `constexpr` where possible)
- **RAII everywhere** — No raw `new`/`delete` in application code; use smart pointers and RAII wrappers
- **Zero-copy preferred** — Use `std::span` and pointer arithmetic over copies
- **No allocations in hot paths** — Hashing, pattern matching, and database lookup must not allocate

### Naming Conventions

| Element | Convention | Example |
|---------|-----------|---------|
| Classes | `PascalCase` | `StreamReader`, `PeParser` |
| Functions | `snake_case` | `find_pattern()`, `sha256()` |
| Member variables | `snake_case_` (trailing underscore) | `valid_`, `data_` |
| Constants | `kPascalCase` | `kNdbMagic`, `kMaxReaders` |
| Enums | `PascalCase` with `PascalCase` values | `LogLevel::INFO` |
| Macros | `NOC_UPPER_SNAKE` | `NOC_LOG_INFO`, `NOC_TRACE` |
| File names | `snake_case.h` / `snake_case.cpp` | `stream_reader.h` |

### Header Guards

Use `#pragma once` — no `#ifndef` guards.

### Documentation

- All public API functions must have `/// @brief` Doxygen comments
- Include `@param`, `@return`, `@throws` where applicable
- Use `@code` / `@endcode` blocks for usage examples in headers

### Error Handling

- **Constructors:** Throw `std::runtime_error` for recoverable failures
- **Query methods:** Return `std::optional` or `bool` for "not found" cases
- **Assertions:** Use `assert()` only for internal invariants (debug-only checks)

---

## Architecture Principles

### 1. Zero-Copy I/O

All file reading goes through `StreamReader` (mmap). Components accept `std::span<const uint8_t>` for data, never copying unless necessary.

### 2. Lock-Free Hot Path

Database reads use `RcuSwap<T>` with epoch-based reclamation. Writers can hot-swap the database atomically while readers continue scanning without locks.

### 3. SIMD Acceleration

Pattern matching uses `SimdMatcher` with runtime CPUID detection. AVX2 (32-byte vectors) is preferred; SSE2 (16-byte) is the fallback. Scalar code is the last resort.

### 4. Modular Components

Each component lives in its own header with a minimal dependency graph. Components communicate through well-defined interfaces, not shared state.

### 5. Thread Safety by Design

- `ScanResultWriter` — thread-safe result accumulation
- `DirCrawler` — concurrent directory traversal with thread pool
- `Logger` — recursive-mutex-protected singleton
- `RcuSwap` — lock-free reader/writer coordination

---

## Adding a New Component

1. **Create the header** in `include/nocturne/<component>.h`
   - Follow the naming conventions above
   - Add Doxygen documentation to all public methods
   - Keep the header self-contained (include only what you need)

2. **Create the implementation** in `src/<category>/<component>.cpp`
   - Choose the appropriate category: `core/`, `db/`, `signatures/`, `tui/`, `cli/`

3. **Add to CMakeLists.txt** — add your `.cpp` to the appropriate `target_sources()` call

4. **Write tests** in `tests/test_<component>.cpp`

5. **Update docs/api.md** — document the new public API

6. **Update docs/architecture.md** — add the component to the architecture overview

### Example: Adding a New Scanner Module

```
include/nocturne/pe_validator.h    # Public API
src/core/pe_validator.cpp          # Implementation
tests/test_pe_validator.cpp        # Tests
```

Header template:
```cpp
#pragma once

#include <cstdint>
#include <span>

namespace nocturne {

/// Brief description of what this component does.
class PeValidator {
public:
    /// @brief Brief constructor description.
    /// @param reader Memory-mapped PE file.
    /// @throws std::runtime_error if validation fails.
    explicit PeValidator(const StreamReader& reader);

    /// @brief Whether the PE file passes validation.
    [[nodiscard]] bool is_valid() const noexcept;

    // ... more methods
};

} // namespace nocturne
```

---

## Testing

### Running Tests

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel $(nproc)
cd build && ctest --output-on-failure
```

### Test Conventions

- Test files go in `tests/` with the prefix `test_`
- Use descriptive test names: `TEST(StreamReader, OpensValidFile)`
- Test both success and error paths
- Test edge cases: empty input, maximum size, boundary conditions
- Each public method should have at least one test

### What to Test

| Component | Key Tests |
|-----------|-----------|
| StreamReader | Valid file, missing file, empty file, large file |
| HashEngine | Known SHA-256 hashes, Murmur3 reference values |
| BloomFilter | Insert/lookup, false positive rate, clear |
| NdbDatabase | Valid/invalid NDB files, lookup, batch lookup |
| PeParser | PE32 and PE32+, invalid files, section lookup |
| Authenticode | Signed/unsigned executables, PKCS#7 extraction |
| SimdMatcher | Pattern found/not found, multiple patterns |
| YaraEngine | Rule parsing, condition evaluation, SIMD vs scalar |
| DirCrawler | Single/multi-thread, extension filtering, empty dirs |
| ArchiveExtractor | ZIP extraction, nested archives, single entry |
| RcuSwap | Concurrent read/write, epoch reclamation |
| ScanResultWriter | JSON/CSV/TEXT output, concurrent access |

---

## Building

### Build Types

| Type | Command | Notes |
|------|---------|-------|
| Debug | `cmake -B build -DCMAKE_BUILD_TYPE=Debug` | Sanitizers enabled |
| Release | `cmake -B build -DCMAKE_BUILD_TYPE=Release` | Optimized, no sanitizers |
| RelWithDebInfo | `cmake -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo` | Optimized with debug info |

### Pre-Flight Check

Always verify the build passes before pushing:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel $(nproc)
cd build && ctest --output-on-failure
```

---

## Submitting Changes

### Commit Messages

Use the format:

```
<type>: <description> (#issue)

<body>
```

Types:
- `feat` — New feature
- `fix` — Bug fix
- `docs` — Documentation only
- `test` — Adding or updating tests
- `refactor` — Code restructuring (no feature change)
- `perf` — Performance improvement
- `chore` — Build/tooling changes

Examples:
```
feat: Add PE resource table parsing (#12)
fix: Correct bloom filter hash collision handling (#8)
docs: API documentation for Nocturne (#40)
test: Add edge case tests for NDB batch lookup (#6)
```

### Pull Request Process

1. **Branch** from `master`:
   ```bash
   git checkout -b feature/my-feature master
   ```
2. **Implement** with tests
3. **Build** with debug sanitizers — must pass cleanly
4. **Push** and open a pull request
5. **Describe** what changed and why in the PR body
6. **Link** the issue being addressed

### Review Checklist

Before requesting review, verify:

- [ ] Build passes with `Debug` profile (sanitizers clean)
- [ ] All existing tests pass
- [ ] New code has tests
- [ ] Public API methods have Doxygen comments
- [ ] No raw `new`/`delete` outside of smart pointer internals
- [ ] No allocations in hot paths (hashing, matching, lookup)
- [ ] Thread safety verified for concurrent access
- [ ] `docs/api.md` updated if public API changed
- [ ] `docs/architecture.md` updated if architecture changed

---

## Code of Conduct

- Be respectful and constructive
- Focus on the code, not the person
- Accept feedback gracefully
- Help others learn and grow

---

## Questions?

Open an issue with the `question` label or reach out to the maintainers.
