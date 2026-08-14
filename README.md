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

Nocturne ships a script that bootstraps the required toolchain on Windows. It
installs **MSYS2** with the **MINGW64 Clang** toolchain (Clang + CMake + Ninja +
Git + Python 3) — not Visual Studio/MSVC. MSVC is not viable here because the
project's `CMakeLists.txt` requires GCC/Clang-only features: the Debug build adds
`-fsanitize=address -fsanitize=undefined` (ASan + UBSan, which MSVC lacks), and
the SIMD matcher uses `-msse2`/`-mavx2`.

1. From a PowerShell or cmd prompt in the repo root, run:

   ```bat
   windows_setup.bat
   ```

   (or directly: `powershell -ExecutionPolicy Bypass -File tools\windows_setup.ps1`)

   The script is idempotent and safe to re-run. It downloads MSYS2 (if missing),
   installs the toolchain via `pacman`, and writes `tools\windows_env.bat`.

2. Build using either approach:

   **A. MSYS2 MINGW64 shell** (Start Menu) — `cd` to the repo and run:

   ```bash
   cmake -B build -DCMAKE_BUILD_TYPE=Debug -G Ninja
   cmake --build build
   ```

   **B. Any cmd prompt** — load the environment first:

   ```bat
   call tools\windows_env.bat
   cmake -B build -DCMAKE_BUILD_TYPE=Debug -G Ninja
   cmake --build build
   ```

   To also build the GoogleTest suite, add `-DNOCTURNE_BUILD_TESTS=ON`.

> Note: the default install location is `C:\msys64`. Override it with
> `powershell -ExecutionPolicy Bypass -File tools\windows_setup.ps1 -InstallRoot D:\msys64`.

## Architecture

See [docs/architecture.md](docs/architecture.md) for detailed design.

## License

MIT
