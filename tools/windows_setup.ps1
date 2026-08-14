<#
.SYNOPSIS
    Bootstraps a Windows build environment for the Nocturne antivirus engine.

.DESCRIPTION
    Nocturne's CMakeLists.txt relies on GCC/Clang-only features:

      * Debug builds add -fsanitize=address -fsanitize=undefined (ASan + UBSan).
        MSVC has no UBSan and a different ASan flag set, so MSVC cannot build the
        project's intended Debug workflow.
      * SIMD acceleration uses -msse2 / -mavx2, which are GCC/Clang-only flags.
      * Tests pull GoogleTest via FetchContent from a tarball expecting a
        POSIX-ish build.

    Therefore this script provisions the MSYS2 "MINGW64" environment with the
    Clang toolchain (Clang has first-class ASan/UBSan support on Windows),
    CMake, Ninja, Git and Python 3 -- NOT Visual Studio's MSVC.

    The script is idempotent and safe to re-run: it skips an existing MSYS2
    install, only installs missing packages, and regenerates the helper env file.

USAGE
    From a PowerShell or cmd prompt in the repo root:

        windows_setup.bat
        # or directly:
        powershell -ExecutionPolicy Bypass -File tools\windows_setup.ps1

    After it finishes, build with either:

      A) Open the "MSYS2 MINGW64" shell (Start Menu) or run:
             C:\msys64\msys2_shell.cmd -mingw64
         then:
             cd /c/path/to/nocturne
             cmake -B build -DCMAKE_BUILD_TYPE=Debug -G Ninja
             cmake --build build

      B) From any cmd/powershell, load the generated environment and build:
             call tools\windows_env.bat
             cmake -B build -DCMAKE_BUILD_TYPE=Debug -G Ninja
             cmake --build build
#>

[CmdletBinding()]
param(
    # Install location for MSYS2. Defaults to C:\msys64.
    [string]$InstallRoot = 'C:\msys64',
    # MSYS2 release tag to download if MSYS2 is not already present.
    [string]$Msys2Version = '2026-06-11'
)

$ErrorActionPreference = 'Stop'

function Write-Step($msg) {
    Write-Host "`n==> $msg" -ForegroundColor Cyan
}

function Test-IsAdmin {
    $id = [Security.Principal.WindowsIdentity]::GetCurrent()
    $p  = [Security.Principal.WindowsPrincipal]::new($id)
    return $p.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

# --- locate or install MSYS2 -------------------------------------------------
function Get-Msys2Root {
    if ($env:MSYS2_ROOT -and (Test-Path (Join-Path $env:MSYS2_ROOT 'usr\bin\bash.exe'))) {
        return $env:MSYS2_ROOT
    }
    if (Test-Path (Join-Path $InstallRoot 'usr\bin\bash.exe')) {
        return $InstallRoot
    }
    return $null
}

function Install-Msys2 {
    $bash = Join-Path $InstallRoot 'usr\bin\bash.exe'
    if (Test-Path $bash) {
        Write-Step "MSYS2 already present at $InstallRoot -- skipping install."
        return
    }
    Write-Step "Downloading MSYS2 base ($Msys2Version) ..."
    $tmp = Join-Path $env:TEMP ('msys2-base-' + $Msys2Version + '.tar.xz')
    $url = "https://github.com/msys2/msys2-installer/releases/download/$Msys2Version/msys2-base-x86_64-$Msys2Version.tar.xz"
    if (-not (Test-Path $tmp)) {
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        Invoke-WebRequest -Uri $url -OutFile $tmp -UseBasicParsing
    } else {
        Write-Host "  (cached download found: $tmp)"
    }

    Write-Step "Extracting MSYS2 to $InstallRoot ..."
    if (Test-Path $InstallRoot) {
        throw "Install root $InstallRoot already exists but has no bash.exe. Remove it manually and retry."
    }
    # tar.exe (bsdtar, built into Windows) extracts the archive into ./msys64
    $parent = Split-Path $InstallRoot -Parent
    tar.exe -xf $tmp -C $parent
    if (-not (Test-Path $bash)) { throw "MSYS2 extraction failed: $bash not found." }
    Write-Host "  MSYS2 extracted."
}

# --- run a command inside the MSYS2 bash runtime ------------------------------
function Invoke-MsysBash($command) {
    $bash = Join-Path (Get-Msys2Root) 'usr\bin\bash.exe'
    & $bash -lc $command
    if ($LASTEXITCODE -ne 0) { throw "Command failed (exit $LASTEXITCODE): $command" }
}

# --- install the MINGW64 Clang toolchain -------------------------------------
function Install-Toolchain {
    Write-Step "Initialising MSYS2 keyring (first run only) ..."
    try { Invoke-MsysBash "pacman-key --init" } catch { Write-Host "  (pacman-key --init: $($_.Exception.Message))" }
    try { Invoke-MsysBash "pacman-key --populate msys2" } catch { Write-Host "  (pacman-key --populate: $($_.Exception.Message))" }

    Write-Step "Updating MSYS2 packages ..."
    Invoke-MsysBash "pacman -Syu --noconfirm"

    Write-Step "Installing MINGW64 Clang toolchain + CMake + Ninja + Git + Python ..."
    $pkgs = @(
        'mingw-w64-x86_64-clang'
        'mingw-w64-x86_64-cmake'
        'mingw-w64-x86_64-ninja'
        'mingw-w64-x86_64-git'
        'mingw-w64-x86_64-python'
    )
    Invoke-MsysBash ("pacman -S --needed --noconfirm " + ($pkgs -join ' '))
}

# --- verify tools -------------------------------------------------------------
function Test-Tool($name, $relativePath) {
    $root = Get-Msys2Root
    $p = Join-Path $root $relativePath
    if (Test-Path $p) { Write-Host "  [OK] $name -> $p"; return $true }
    Write-Host "  [MISSING] $name (expected $p)"; return $false
}

# --- generate helper env batch file ------------------------------------------
function New-EnvHelper($root) {
    $mingwBin = Join-Path $root 'mingw64\bin'
    $usrBin   = Join-Path $root 'usr\bin'
    $out = Join-Path $PSScriptRoot 'windows_env.bat'
    $content = @"
@echo off
rem Generated by tools/windows_setup.ps1 -- do not edit by hand.
rem Loads the MSYS2 MINGW64 Clang toolchain into the current cmd session.
set "PATH=$mingwBin;$usrBin;%PATH%"
set "CC=clang"
set "CXX=clang++"
echo Nocturne Windows environment loaded. Run:
echo   cmake -B build -DCMAKE_BUILD_TYPE=Debug -G Ninja
echo   cmake --build build
"@
    Set-Content -Path $out -Value $content -Encoding ASCII
    Write-Host "  Wrote helper: $out"
}

# === main ====================================================================
try {
    if (-not (Test-IsAdmin)) {
        Write-Warning "This script does not require admin rights, but writing to $InstallRoot needs write access to C:\. Run from an elevated shell if installation fails with permission errors."
    }

    Install-Msys2
    $root = Get-Msys2Root
    if (-not $root) { throw "Could not locate MSYS2 after install." }

    Install-Toolchain

    Write-Step "Verifying toolchain ..."
    $ok = $true
    $ok = (Test-Tool 'clang'   'mingw64\bin\clang.exe')   -and $ok
    $ok = (Test-Tool 'clang++' 'mingw64\bin\clang++.exe') -and $ok
    $ok = (Test-Tool 'cmake'   'mingw64\bin\cmake.exe')   -and $ok
    $ok = (Test-Tool 'ninja'   'mingw64\bin\ninja.exe')   -and $ok
    $ok = (Test-Tool 'git'     'mingw64\bin\git.exe')     -and $ok
    $ok = (Test-Tool 'python'  'mingw64\bin\python.exe')  -and $ok

    New-EnvHelper $root

    Write-Step "Done."
    if (-not $ok) {
        Write-Warning "One or more tools are missing. Open an elevated shell and re-run the script, or check the errors above."
        exit 1
    }
    Write-Host ""
    Write-Host "To build Nocturne on Windows, choose ONE of the following:" -ForegroundColor Green
    Write-Host ""
    Write-Host "  Option A (recommended): open the 'MSYS2 MINGW64' shell from the Start Menu," -ForegroundColor White
    Write-Host "  then cd to this repo and run:" -ForegroundColor White
    Write-Host "      cmake -B build -DCMAKE_BUILD_TYPE=Debug -G Ninja" -ForegroundColor Yellow
    Write-Host "      cmake --build build" -ForegroundColor Yellow
    Write-Host ""
    Write-Host "  Option B: from any cmd prompt, load the environment and build:" -ForegroundColor White
    Write-Host "      call tools\windows_env.bat" -ForegroundColor Yellow
    Write-Host "      cmake -B build -DCMAKE_BUILD_TYPE=Debug -G Ninja" -ForegroundColor Yellow
    Write-Host "      cmake --build build" -ForegroundColor Yellow
    Write-Host ""
    Write-Host "  Build the tests too with: -DNOCTURNE_BUILD_TESTS=ON" -ForegroundColor White
}
catch {
    Write-Error "Setup failed: $($_.Exception.Message)"
    Write-Host "Tip: ensure you have network access to github.com and write access to $InstallRoot." -ForegroundColor Yellow
    exit 1
}
