# Nocturne Developer Guide

## Table of Contents

1. [Architecture Overview](#architecture-overview)
2. [Project Structure](#project-structure)
3. [Component Design](#component-design)
4. [Building & Testing](#building--testing)
5. [Contributing](#contributing)
6. [Code Style](#code-style)
7. [Adding New Components](#adding-new-components)
8. [CI/CD](#cicd)

---

## Architecture Overview

Nocturne is a high-performance antivirus engine built on four core principles:

1. **Zero-copy I/O** — Memory-mapped file access eliminates buffer copies
2. **Lock-free databases** — Atomic pointer swaps with epoch-based reclamation
3. **SIMD acceleration** — AVX2/NEON pattern matching for signature scanning
4. **Modular design** — Each component is independently testable and replaceable

### Data Flow

```
Target File
    │
    ▼
┌─────────────┐
│ StreamReader │ ── mmap-based zero-copy file access
└──────┬──────┘
       │
       ▼
┌─────────────┐
│ Hash Engine  │ ── SHA-256 / Murmur3 for identification
└──────┬──────┘
       │
       ├──▶ ┌──────────┐
       │    │ NDB DB   │ ── Bloom filter accelerated lookup
       │    └──────────┘
       │
       ├──▶ ┌──────────┐
       │    │ PE Parser │ ── Executable structure analysis
       │    └────┬─────┘
       │         │
       │    ┌────▼─────────┐
       │    │ Authenticode  │ ── Signature verification
       │    └──────────────┘
       │
       ├──▶ ┌──────────────┐
       │    │ YARA Engine   │ ── Rule-based pattern matching
       │    └──────┬───────┘
       │           │
       │    ┌──────▼───────┐
       │    │ SimdMatcher   │ ── AVX2/NEON accelerated search
       │    └──────────────┘
       │
       ├──▶ ┌──────────────┐
       │    │ Archive       │ ── ZIP extraction with recursion
       │    │ Extractor     │
       │    └──────────────┘
       │
       ▼
┌──────────────┐
│ Scan Result   │ ── JSON/CSV/Text output
│ Writer        │
└──────────────┘
```

### Concurrency Model

```
┌──────────────────────────────────────────────┐
│                  DirCrawler                    │
│  ┌──────┐  ┌──────┐  ┌──────┐  ┌──────┐     │
│  │Thread│  │Thread│  │Thread│  │Thread│     │
│  │  1   │  │  2   │  │  3   │  │  4   │     │
│  └──┬───┘  └──┬───┘  └──┬───┘  └──┬───┘     │
│     │         │         │         │           │
│     └────┬────┴────┬────┴────┬────┘           │
│          │         │         │                 │
│     ┌────▼────┐ ┌──▼───┐ ┌──▼───┐             │
│     │ScanTask│ │Scan  │ │Scan  │  Shared     │
│     │   1    │ │Task 2│ │Task 3│  Queue      │
│     └────────┘ └──────┘ └──────┘             │
└──────────────────────────────────────────────┘
```

---

## Project Structure

```
nocturne/
├── CMakeLists.txt              # Build configuration
├── Makefile                    # Convenience targets (make docs)
├── README.md                   # Project overview
├── include/
│   └── nocturne/
│       ├── archive.h           # ZIP archive extraction
│       ├── authenticode.h      # PE Authenticode signatures
│       ├── bloom_filter.h      # Probabilistic set membership
│       ├── dir_crawler.h       # Concurrent directory walker
│       ├── hash_engine.h       # SHA-256, Murmur3
│       ├── logger.h            # Structured logging
│       ├── ndb.h               # Signature database
│       ├── pe_parser.h         # PE32/PE32+ parser
│       ├── rcu_swap.h          # Lock-free pointer swap
│       ├── scan_result.h       # Output formatting
│       ├── simd_matcher.h      # SIMD pattern matching
│       ├── stream_reader.h     # Memory-mapped file I/O
│       ├── tui_monitor.h       # Terminal progress display
│       ├── version.h           # Version macros
│       └── yara_engine.h       # YARA rule engine
├── src/
│   ├── main.cpp                # Entry point
│   ├── cli/
│   │   ├── arg_parser.cpp      # CLI argument parsing
│   │   └── arg_parser.h
│   ├── core/
│   │   ├── dir_crawler.cpp     # Directory walker implementation
│   │   ├── hash_engine.cpp     # Hash function implementations
│   │   ├── pe_parser.cpp       # PE parser implementation
│   │   └── stream_reader.cpp   # mmap implementation
│   ├── db/
│   │   ├── bloom_filter.cpp    # Bloom filter implementation
│   │   └── ndb.cpp             # NDB database implementation
│   └── signatures/
│       └── simd_matcher.cpp    # SIMD matcher implementation
├── tools/
│   └── corpus_ingest.cpp       # Signature database builder
├── tests/
│   ├── test_arg_parser.cpp     # Argument parser tests
│   └── test_version.cpp        # Version tests
├── docs/                       # Documentation
│   ├── api/                    # API reference per header
│   ├── guides/                 # User and developer guides
│   ├── examples/               # Usage examples
│   ├── architecture.md         # Architecture overview
│   ├── CHANGELOG.md            # Release history
│   └── Makefile                # Documentation build
└── tickets/                    # Issue tracking
```

---

## Component Design

### StreamReader (Phase 1)

**Purpose:** Zero-copy file access via mmap.

**Design decisions:**
- Uses `mmap()` instead of `read()` to avoid buffer copies
- Bounds-checked reads with `std::out_of_range`
- Move-only (non-copyable) to prevent double-unmap
- RAII cleanup on destruction

**Interface pattern:** All components follow this pattern:
```cpp
class Component {
public:
    explicit Component(/* params */);  // May throw
    ~Component();                       // RAII cleanup

    // Non-copyable
    Component(const Component&) = delete;
    Component& operator=(const Component&) = delete;

    // Movable
    Component(Component&&) noexcept;
    Component& operator=(Component&&) noexcept;

    // Query methods
    [[nodiscard]] bool is_valid() const noexcept;
};
```

### Hash Engine (Phase 1)

**Purpose:** Cryptographic and non-cryptographic hashing.

**Design decisions:**
- Stateless free functions (no object overhead)
- Zero-allocation in hot path
- SHA-256 for identification, Murmur3 for bloom filter keys
- Returns `std::array` for stack allocation

### NDB Database (Phase 2)

**Purpose:** Compact binary signature database with Bloom filter.

**Design decisions:**
- Fixed 42-byte entries for O(1) lookup
- Bloom filter pre-filters negative lookups
- Memory-mapped for zero-copy access
- Version field for forward compatibility

### PE Parser (Phase 3)

**Purpose:** Zero-copy PE32/PE32+ executable analysis.

**Design decisions:**
- Pointer arithmetic on mmap'd data (no parsing copies)
- Unified API for PE32 and PE32+
- Section lookup by name via linear scan (typically <20 sections)
- Security directory accessed via data directory index 4

### SIMD Matcher (Phase 4)

**Purpose:** Hardware-accelerated byte pattern matching.

**Design decisions:**
- Runtime CPUID detection (SSE2/AVX2)
- Scalar fallback for unsupported platforms
- AVX2: 32 bytes per iteration, SSE2: 16 bytes
- Static methods (no state needed)

### YARA Engine (Phase 4)

**Purpose:** Rule-based pattern matching with a YARA-like syntax.

**Design decisions:**
- Simplified YARA syntax (subset of full YARA)
- Compiled rule representation for fast evaluation
- Uses SimdMatcher for pattern search
- Supports nocase, wide, hex patterns

### RcuSwap (Phase 5)

**Purpose:** Lock-free atomic pointer swap with epoch-based reclamation.

**Design decisions:**
- Epoch-based reclamation (not hazard pointers)
- 128 max readers (cache-line aligned slots)
- Writers defer deletions, reclaimed after 2 epochs
- Template class for type-safe pointer management

### Archive Extractor (Phase 6)

**Purpose:** ZIP archive extraction with recursive unwrapping.

**Design decisions:**
- Stream extraction (no temp files)
- Archive-in-archive detection
- Callback-based extraction for memory efficiency
- Static format detection via magic bytes

### Scan Result Writer (Phase 7)

**Purpose:** Multi-format output of scan results.

**Design decisions:**
- Thread-safe result accumulation
- Three formats: Text, JSON, CSV
- Begin/end session pattern for structured output
- Summary statistics tracking

---

## Building & Testing

### Standard Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

### Debug Build (with sanitizers)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j$(nproc)
```

Debug builds enable:
- AddressSanitizer (ASan)
- UndefinedBehaviorSanitizer (UBSan)

### Running Tests

```bash
cmake -B build -DNOCTURNE_BUILD_TESTS=ON
cmake --build build -j$(nproc)
cd build && ctest --output-on-failure
```

### Generating Documentation

```bash
make docs
```

---

## Contributing

### Workflow

1. Fork the repository
2. Create a feature branch: `git checkout -b feature/my-feature`
3. Make changes following the code style guide
4. Add tests for new functionality
5. Ensure all tests pass: `ctest --output-on-failure`
6. Submit a pull request

### Commit Messages

Use conventional commits:
```
feat: add new YARA condition type
fix: handle empty archive entries
docs: update API reference for PeParser
test: add edge cases for bloom filter
refactor: extract hash validation to separate function
```

### Pull Request Requirements

- [ ] Code compiles without warnings
- [ ] All existing tests pass
- [ ] New tests added for new functionality
- [ ] Documentation updated
- [ ] No breaking API changes (or clearly documented)

---

## Code Style

### C++ Guidelines

- **C++20 standard** — Use modern features (concepts, ranges, structured bindings)
- **RAII everywhere** — No raw `new`/`delete` in user code
- **`[[nodiscard]]`** — On all pure query methods
- **`noexcept`** — On move operations and simple getters
- **`std::span`** — For non-owning byte buffers
- **`std::string_view`** — For non-owning string parameters

### Naming Conventions

```cpp
// Classes: PascalCase
class StreamReader { };
class BloomFilter { };

// Methods: snake_case
void set_level(LogLevel level);
bool is_valid() const noexcept;

// Member variables: snake_case with trailing underscore
bool valid_ = false;
std::size_t size_ = 0;

// Constants: kPascalCase
constexpr uint32_t kNdbVersion = 1;
static constexpr int kBarWidth = 40;

// Enums: PascalCase values
enum class LogLevel : int { TRACE, DEBUG, INFO };

// Free functions: snake_case
std::array<uint8_t, 32> sha256(std::span<const uint8_t> data);

// Macros: SCREAMING_SNAKE_CASE
#define NOC_LOG_INFO(component, msg)
```

### Header Organization

```cpp
#pragma once

// Standard library includes (alphabetical)
#include <cstdint>
#include <string_view>

// Project includes
#include "nocturne/stream_reader.h"

namespace nocturne {

// Forward declarations (if needed)

// Constants

// Enums

// Structs

// Classes

// Free functions

} // namespace nocturne
```

### Documentation

- Use Doxygen-style `///` comments for public APIs
- Include `@brief`, `@param`, `@return`, `@throws` tags
- Add usage examples in `@code` blocks
- Document thread safety guarantees

```cpp
/// @brief Compute SHA-256 hash of data.
/// @param data Input bytes to hash.
/// @return 32-byte digest.
/// @note Zero-allocation in hot path.
[[nodiscard]] std::array<uint8_t, 32> sha256(std::span<const uint8_t> data);
```

### Error Handling

- Use exceptions for recoverable errors (file not found, parse error)
- Use `std::optional` for "maybe" results
- Use `bool` returns for simple success/failure
- Never use `errno` directly — wrap in exception

---

## Adding New Components

### Step 1: Create Header

```cpp
// include/nocturne/my_component.h
#pragma once

#include <cstdint>
#include <string_view>

namespace nocturne {

/// @brief Description of what this component does.
class MyComponent {
public:
    /// @brief Construct from parameters.
    /// @param input Description of input.
    /// @throws std::runtime_error on failure.
    explicit MyComponent(std::string_view input);

    ~MyComponent();

    // Non-copyable, movable
    MyComponent(const MyComponent&) = delete;
    MyComponent& operator=(const MyComponent&) = delete;
    MyComponent(MyComponent&&) noexcept;
    MyComponent& operator=(MyComponent&&) noexcept;

    /// @brief Check if component is valid.
    [[nodiscard]] bool is_valid() const noexcept;

    /// @brief Perform the main operation.
    [[nodiscard]] ResultType do_work() const;
};

} // namespace nocturne
```

### Step 2: Implement

```cpp
// src/core/my_component.cpp
#include "nocturne/my_component.h"

namespace nocturne {

MyComponent::MyComponent(std::string_view input) {
    // Implementation
}

MyComponent::~MyComponent() = default;

// ... other methods

} // namespace nocturne
```

### Step 3: Add to CMakeLists.txt

```cmake
add_executable(nocturne
    # ... existing sources ...
    src/core/my_component.cpp
)
```

### Step 4: Add Tests

```cpp
// tests/test_my_component.cpp
#include <gtest/gtest.h>
#include "nocturne/my_component.h"

TEST(MyComponentTest, BasicOperation) {
    nocturne::MyComponent comp("test");
    EXPECT_TRUE(comp.is_valid());
}
```

### Step 5: Write API Documentation

Create `docs/api/my_component.h.md` following the existing API doc format.

---

## CI/CD

### Build Pipeline

```
┌─────────┐    ┌──────────┐    ┌─────────┐    ┌─────────┐
│  Lint   │───▶│  Build   │───▶│  Test   │───▶│ Package │
│ (clang) │    │ (cmake)  │    │ (ctest) │    │         │
└─────────┘    └──────────┘    └─────────┘    └─────────┘
```

### Quality Gates

- **Compilation:** Zero warnings with `-Wall -Wextra -Wpedantic`
- **Tests:** 100% pass rate
- **Coverage:** Minimum 80% line coverage
- **Sanitizers:** No ASan/UBSan violations
- **Documentation:** All public APIs documented
