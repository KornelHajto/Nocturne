# Nocturne

Open-source antivirus engine built for performance and security.

## Features
- Zero-copy memory-mapped scanning
- Lock-free database with atomic hot-swap
- SIMD-accelerated pattern matching
- YARA rule integration
- PE/PE32+ parsing with Authenticode validation

## Building

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

Debug builds include AddressSanitizer and UndefinedBehaviorSanitizer.

## Windows

Nocturne's Debug build relies on GCC/Clang-only features (ASan/UBSan and
`-msse2`/`-mavx2`), so it **cannot** be built with MSVC. The provided script
installs **MSYS2** with the **CLANG64** (Clang/LLD) toolchain, which provides the
exact sanitizer and SIMD flags the project expects and is the most reliable way
to get ASan/UBSan working on Windows.

1. From a PowerShell prompt in the repo root, run:

   ```powershell
   powershell -ExecutionPolicy Bypass -File tools\setup_windows.ps1
   ```

   The script installs MSYS2 (under `C:\msys2`), the Clang/LLD toolchain, CMake,
   Ninja, Git and Python, adds `C:\msys2\clang64\bin` to your user PATH, and runs
   a smoke-test build. It is idempotent and safe to re-run. A `tools\windows_setup.bat`
   wrapper is also provided if you prefer cmd.

2. Open a **new** terminal (so the updated PATH is picked up) and build:

   ```bash
   cmake -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -B build
   cmake --build build
   ```

   Or simply re-run the setup script, which runs the build for you.

Notes:
- To build the GoogleTest suite, add `-DNOCTURNE_BUILD_TESTS=ON` (requires network
  access to fetch GoogleTest v1.15.2 via FetchContent).
- The sanitizer runtime DLLs ship with the CLANG64 toolchain and are on PATH via
  `clang64\bin`; if you move the built binaries elsewhere, copy those DLLs
  (`libclang_rt.asan*.dll`, `libclang_rt.ubsan*.dll`) alongside them.

## Architecture

See [docs/architecture.md](docs/architecture.md) for detailed design.

## License

MIT
