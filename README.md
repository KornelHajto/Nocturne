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

The project relies on GCC/Clang-only features (ASan + UBSan in Debug, `-msse2` /
`-mavx2` SIMD flags, POSIX-ish GoogleTest fetch), so **Visual Studio / MSVC is
not supported**. The supported Windows path is [MSYS2](https://www.msys2.org)
with its **CLANG64** environment (Clang + compiler-rt for sanitizers, CMake,
Ninja, Git, Python).

A bootstrap script is provided that installs MSYS2 and the toolchain
non-interactively and is safe to re-run:

```powershell
# from the repo root, in an elevated PowerShell
powershell -ExecutionPolicy Bypass -File tools/windows_setup.ps1
# or, to also configure + build immediately:
powershell -ExecutionPolicy Bypass -File tools/windows_setup.ps1 -Build
```

A `tools/windows_setup.bat` launcher is also provided (double-click or run from
cmd). After the script finishes, open the **MSYS2 CLANG64** shell from the Start
menu and build:

```bash
cd /c/path/to/nocturne
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

Add `-DNOCTURNE_BUILD_TESTS=ON` to the configure step to build the GoogleTest
suite. Python tooling (`server.py`, `pipeline.py`) is available as `python` in
that shell.

## Architecture

See [docs/architecture.md](docs/architecture.md) for detailed design.

## License

MIT
