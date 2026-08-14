<#
.SYNOPSIS
    Bootstrap a Windows development environment for the Nocturne C++20 project.

.DESCRIPTION
    This script installs a GCC/Clang-capable toolchain on a clean Windows machine
    so that a developer can build Nocturne with:

        cmake -B build -DCMAKE_BUILD_TYPE=Debug
        cmake --build build

    WHY MSYS2 + CLANG64 (and not Visual Studio / MSVC):
      Nocturne's CMakeLists.txt uses GCC/Clang-only features that MSVC cannot
      satisfy:
        * Debug builds add -fsanitize=address -fsanitize=undefined (ASan+UBSan).
          MSVC has no UBSan and a different ASan flag set, so the documented
          Debug workflow is not reproducible under MSVC.
        * SIMD acceleration uses -msse2 / -mavx2, which are GCC/Clang-only flags.
        * GoogleTest is fetched via FetchContent from a tarball and expects a
          POSIX-ish toolchain.
      MSYS2's CLANG64 environment ships Clang + compiler-rt (great ASan/UBSan
      support), LLD, CMake, Ninja, Git and Python in one self-contained tree with
      a working POSIX layer. It is the lowest-friction way to get a faithful
      build of this project on Windows, so we use it by default.

    The script is idempotent: re-running it detects an already-installed
    toolchain and skips the heavy install steps.

.PARAMETER Build
    After installing the toolchain, run the CMake configure + build inside the
    CLANG64 shell automatically.

.PARAMETER AddToPath
    Add C:\msys64\clang64\bin to the current user's PATH so the toolchain is
    also usable from a plain Windows terminal (optional; the MSYS2 CLANG64 shell
    already has everything on PATH).

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File tools/windows_setup.ps1
    powershell -ExecutionPolicy Bypass -File tools/windows_setup.ps1 -Build
#>

[CmdletBinding()]
param(
    [switch]$Build,
    [switch]$AddToPath
)

$ErrorActionPreference = 'Stop'

$MSYS_ROOT   = 'C:\msys64'
$CLANG_EXE   = Join-Path $MSYS_ROOT 'clang64\bin\clang.exe'
$MSYS_BASH   = Join-Path $MSYS_ROOT 'usr\bin\bash.exe'
$INSTALLER   = Join-Path $env:TEMP 'msys2-installer.exe'
$INSTALL_URL = 'https://github.com/msys2/msys2-installer/releases/latest/download/msys2-x86_64-latest.exe'

# Packages installed into the CLANG64 environment.
$PACKAGES = @(
    'mingw-w64-clang-x86_64-toolchain'   # clang, lld, compiler-rt (ASan/UBSan)
    'mingw-w64-clang-x86_64-cmake'       # CMake >= 3.20
    'mingw-w64-clang-x86_64-ninja'       # recommended generator
    'mingw-w64-clang-x86_64-python'      # Python 3 (server.py / pipeline.py)
    'git'                               # version control / FetchContent
)

function Write-Step($msg) {
    Write-Host "`n==> $msg" -ForegroundColor Cyan
}

function Test-IsAdmin {
    $principal = [Security.Principal.WindowsPrincipal] [Security.Principal.WindowsIdentity]::GetCurrent()
    return $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

function Install-Msys2 {
    if (Test-Path -LiteralPath $MSYS_BASH) {
        Write-Host "MSYS2 already present at $MSYS_ROOT - skipping installer."
        return
    }

    if (-not (Test-IsAdmin)) {
        throw "Installing MSYS2 to $MSYS_ROOT requires administrator privileges. " +
              "Please re-run this script from an elevated (Run as Administrator) PowerShell."
    }

    Write-Step "Downloading MSYS2 installer"
    Write-Host "  URL : $INSTALL_URL"
    try {
        Invoke-WebRequest -Uri $INSTALL_URL -OutFile $INSTALLER -UseBasicParsing
    } catch {
        throw "Failed to download MSYS2 installer: $($_.Exception.Message). " +
              "Check network connectivity, or install MSYS2 manually from https://www.msys2.org and re-run this script."
    }

    Write-Step "Installing MSYS2 (unattended, default location $MSYS_ROOT)"
    $proc = Start-Process -FilePath $INSTALLER -ArgumentList 'install', '--root', $MSYS_ROOT, '--confirm-command' -Wait -PassThru
    if ($proc.ExitCode -ne 0) {
        throw "MSYS2 installer exited with code $($proc.ExitCode)."
    }
    Remove-Item -LiteralPath $INSTALLER -ErrorAction SilentlyContinue

    if (-not (Test-Path -LiteralPath $MSYS_BASH)) {
        throw "MSYS2 install did not produce $MSYS_BASH. Inspect the installer output above."
    }
}

function Update-Packages {
    Write-Step "Updating MSYS2 package databases (pacman -Syu)"
    & $MSYS_BASH -lc 'pacman -Syu --noconfirm'
    if ($LASTEXITCODE -ne 0) {
        throw "pacman -Syu failed (exit $LASTEXITCODE). Check network and re-run."
    }

    Write-Step "Finalizing update after msys2-runtime refresh (pacman -Su)"
    & $MSYS_BASH -lc 'pacman -Su --noconfirm'
    if ($LASTEXITCODE -ne 0) {
        throw "pacman -Su failed (exit $LASTEXITCODE). Check network and re-run."
    }

    $pkgArg = ($PACKAGES -join ' ')
    Write-Step "Installing toolchain packages: $pkgArg"
    & $MSYS_BASH -lc "pacman -S --needed --noconfirm $pkgArg"
    if ($LASTEXITCODE -ne 0) {
        throw "pacman package install failed (exit $LASTEXITCODE)."
    }
}

function Add-Path {
    if (-not $AddToPath) { return }
    $target = Join-Path $MSYS_ROOT 'clang64\bin'
    $current = [Environment]::GetEnvironmentVariable('Path', 'User')
    if ($current -and $current.Split(';') -contains $target) {
        Write-Host "PATH already contains $target"
        return
    }
    Write-Step "Adding $target to user PATH"
    $new = if ($current) { "$current;$target" } else { $target }
    [Environment]::SetEnvironmentVariable('Path', $new, 'User')
    $env:Path = "$env:Path;$target"
}

function Invoke-Build {
    $repo = $PSScriptRoot | Split-Path -Parent
    Write-Step "Configuring and building Nocturne in the CLANG64 shell"
    $bash = @"
set -e
cd '$(($repo -replace '\\', '/'))'
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
"@
    & $MSYS_BASH -lc $bash
    if ($LASTEXITCODE -ne 0) {
        throw "Build failed inside CLANG64 shell (exit $LASTEXITCODE)."
    }
    Write-Host "`nBuild succeeded. Binaries are in $repo/build." -ForegroundColor Green
}

# ── Main ────────────────────────────────────────────────────────────
try {
    Write-Step "Nocturne Windows dev-env setup (MSYS2 / CLANG64)"
    Install-Msys2
    Update-Packages
    Add-Path

    Write-Host "`nToolchain ready." -ForegroundColor Green

    if ($Build) {
        Invoke-Build
    } else {
        Write-Host @"

Next steps - open the 'MSYS2 CLANG64' shell (Start menu) and run:

    cd /c/path/to/nocturne
    cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Debug
    cmake --build build

Optional tests: add -DNOCTURNE_BUILD_TESTS=ON to the configure line.
Python tooling (server.py / pipeline.py) is available as 'python' in that shell.

To build automatically instead, re-run with:  -Build
"@
    }
    exit 0
} catch {
    Write-Host "`nERROR: $_" -ForegroundColor Red
    Write-Host "The setup did not complete. Resolve the issue above and re-run this script (it is safe and idempotent)." -ForegroundColor Yellow
    exit 1
}
