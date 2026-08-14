@echo off
rem ---------------------------------------------------------------------------
rem Convenience wrapper for the Nocturne Windows dev-env setup.
rem
rem Nocturne's Debug build relies on GCC/Clang-only features (ASan/UBSan and
rem -msse2 / -mavx2), so it cannot be built with MSVC. This wrapper launches the
rem PowerShell script that installs MSYS2 + the CLANG64 (Clang/LLD) toolchain and
rem performs a test build. See tools\setup_windows.ps1 for details.
rem ---------------------------------------------------------------------------
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0setup_windows.ps1" %*
