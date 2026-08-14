# Cross-Platform Build Support

Nocturne targets Linux, macOS, and Windows. This document describes
platform-specific build requirements, known differences, and CI
integration notes.

## Supported Platforms

| Platform | Compiler | Minimum CMake | Notes |
|----------|----------|---------------|-------|
| **Linux** (x86-64) | GCC 11+ / Clang 14+ | 3.20 | Primary target; full SIMD support |
| **macOS** (Apple Silicon / Intel) | Apple Clang 14+ / Xcode 14+ | 3.20 | NEON on ARM; SSE/AVX on Intel |
| **Windows** (x86-64) | MSVC 19.34+ (VS 2022) | 3.20 | SIMD via intrinsics; requires CRT |

## Prerequisites

### Linux

```bash
# Debian / Ubuntu
sudo apt-get install build-essential cmake pkg-config

# Fedora / RHEL
sudo dnf install gcc-c++ cmake make
```

### macOS

```bash
# Xcode Command Line Tools
xcode-select --install

# Or via Homebrew
brew install cmake
```

### Windows

1. Install **Visual Studio 2022** (or Build Tools) with the "Desktop
   development with C++" workload.
2. Install **CMake** (bundled with VS or via `winget install cmake`).
3. Open a **Developer Command Prompt** or **PowerShell** (from Start Menu
   → "Developer PowerShell for VS 2022").

## Build Commands

All platforms use the same CMake flow:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel $(nproc)   # Linux / macOS
cmake --build build --parallel %NUMBER_OF_PROCESSORS%  # Windows (cmd)
cmake --build build --parallel $env:NUMBER_OF_PROCESSORS  # Windows (PS)
```

## Platform-Specific Differences

### File I/O

| Feature | Linux | macOS | Windows |
|---------|-------|-------|---------|
| `mmap()` | Native | Native | Emulated via `MapViewOfFile` |
| `stat()` st_mtime | `timespec` (ns) | `timespec` (ns) | `_stat64` (1-sec granularity) |
| Path separator | `/` | `/` | `\` (accepts `/`) |
| Max path | 4096 | 1024 | 260 (long paths optional) |

> Nocturne uses `std::filesystem` for path handling, which normalises
> separators on all platforms.

### SIMD Acceleration

Nocturne's `SIMDMatcher` uses architecture-specific intrinsics:

| Arch | ISA | Compiler Flag | Header |
|------|-----|---------------|--------|
| x86-64 | SSE2 + AVX2 | `-msse2 -mavx2` | `<immintrin.h>` |
| ARM64 | NEON | (auto) | `<arm_neon.h>` |
| Fallback | None | (scalar) | — |

The CMake build auto-detects available ISA extensions and compiles the
matching code path. No manual flags are required.

### Threading

| Aspect | Linux | macOS | Windows |
|--------|-------|-------|---------|
| Backend | pthreads | pthreads | Win32 threads via `Threads::Threads` |
| `std::thread` | ✓ | ✓ | ✓ |
| Default thread count | `std::thread::hardware_concurrency()` | same | same |

### Debug Build & Sanitizers

| Tool | Linux | macOS | Windows |
|------|-------|-------|---------|
| AddressSanitizer | `-fsanitize=address` | `-fsanitize=address` | `/fsanitize=address` (MSVC 19.28+) |
| UndefinedBehaviorSanitizer | `-fsanitize=undefined` | Not supported | Not supported |

> On macOS and Windows, sanitizers are only enabled when the compiler
> supports them. The CMake build guards with `CheckCXXCompilerFlag`.

### NDB Database

The `.ndb` binary format uses fixed-width fields and is **platform-
independent** (little-endian only). A database built on Linux works
identically on macOS and Windows.

### YARA Rules

YARA rule compilation produces platform-independent `.ndb` files.
Rule parsing (`YaraEngine`) is pure C++ with no OS-specific calls.

## Cross-Compilation

### Linux → ARM64

```bash
cmake -B build-arm64 \
  -DCMAKE_SYSTEM_NAME=Linux \
  -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
  -DCMAKE_CXX_COMPILER=aarch64-linux-gnu-g++
cmake --build build-arm64
```

### Windows (MinGW cross-compile from Linux)

```bash
cmake -B build-win64 \
  -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++
cmake --build build-win64
```

## CI Matrix

The current Forgejo CI (`ci.yml`) runs on `ubuntu-latest`. To extend
with a cross-platform matrix, add macOS and Windows runners:

```yaml
strategy:
  matrix:
    os: [ubuntu-latest, macos-latest, windows-latest]
runs-on: ${{ matrix.os }}
steps:
  - uses: actions/checkout@v4
  - name: Configure
    run: cmake -B build -DCMAKE_BUILD_TYPE=Debug
  - name: Build
    run: cmake --build build --parallel
```

> Windows runners use MSVC by default. For MinGW, pin the runner to
> `windows-latest` and add `environment: MSYS2_PATH_TYPE: inherit`.

## Troubleshooting

| Symptom | Platform | Fix |
|---------|----------|-----|
| `pthread` not found | Windows | Use MSVC; pthreads is Linux/macOS only |
| `mmap` undefined | Windows | Expected; Nocturne uses `MapViewOfFile` internally |
| CMake < 3.20 | Any | Upgrade: `brew upgrade cmake` / `apt install cmake` |
| AVX2 not detected | Any | CPU must support it; check with `lscpu` / `sysctl -a \| grep avx2` |
| Long path errors | Windows | Enable long paths: `reg add HKLM\SYSTEM\CurrentControlSet\Control\FileSystem /v LongPathsEnabled /t REG_DWORD /d 1 /f` |
