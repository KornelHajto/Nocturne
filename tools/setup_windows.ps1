<#
.SYNOPSIS
    Bootstraps a Windows development environment for the Nocturne project.

.DESCRIPTION
    Nocturne's CMake build uses GCC/Clang-only features:
      * Debug builds add "-fsanitize=address -fsanitize=undefined" (ASan + UBSan),
        which MSVC does not provide.
      * SIMD acceleration uses "-msse2" / "-mavx2", which are GCC/Clang-only flags.
    Therefore this script installs MSYS2 with the CLANG64 environment (Clang + LLD),
    the most robust way to get ASan/UBSan working on Windows while keeping the exact
    flag set the project expects. Everything is installed under a single MSYS2 root
    and exposed on PATH so you can build from a normal PowerShell / cmd prompt.

    The script is idempotent: re-running it skips steps that are already complete.

REQUIREMENTS
    * Windows 10 1809+ (or Windows 11) with PowerShell 5.1+.
    * Internet access on first run to download MSYS2 and its packages.

USAGE
    powershell -ExecutionPolicy Bypass -File tools\setup_windows.ps1
#>

[CmdletBinding()]
param(
    # Where MSYS2 is installed. Change only if you have a custom layout.
    [string] $Msys2Root = 'C:\msys2',
    # Skip the verification build at the end (just install the toolchain).
    [switch] $NoBuild
)

$ErrorActionPreference = 'Stop'

# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------
function Test-OnPath {
    param([string] $Name)
    return ((Get-Command $Name -ErrorAction SilentlyContinue) -ne $null)
}

function Invoke-MsysBash {
    param([string] $Command)
    & "$Msys2Root\usr\bin\bash.exe" -lc $Command
    if ($LASTEXITCODE -ne 0) {
        throw "MSYS2 command failed (exit $LASTEXITCODE): $Command"
    }
}

function Add-ToUserPath {
    param([string] $Directory)
    $current = [Environment]::GetEnvironmentVariable('Path', 'User')
    if ([string]::IsNullOrEmpty($current)) { $current = '' }
    $paths = $current -split ';' | Where-Object { $_ -ne '' }
    if ($paths -notcontains $Directory) {
        [Environment]::SetEnvironmentVariable('Path', "$Directory;$current", 'User')
        Write-Host "    Added '$Directory' to the user PATH." -ForegroundColor Cyan
    } else {
        Write-Host "    '$Directory' already on user PATH." -ForegroundColor DarkGray
    }
    # Make it available for the rest of this session too.
    if (($env:Path -split ';') -notcontains $Directory) {
        $env:Path = "$Directory;$env:Path"
    }
}

# ---------------------------------------------------------------------------
# 1. Install MSYS2 (skipped if already present)
# ---------------------------------------------------------------------------
$installerUrl  = 'https://www.msys2.org/msys2-x86_64-latest.exe'
$installerPath = Join-Path $env:TEMP 'msys2-installer.exe'

if (-not (Test-Path "$Msys2Root\usr\bin\bash.exe")) {
    Write-Host "==> Downloading MSYS2 installer..." -ForegroundColor Cyan
    Invoke-WebRequest -Uri $installerUrl -OutFile $installerPath -UseBasicParsing

    Write-Host "==> Installing MSYS2 to '$Msys2Root' (silent)..." -ForegroundColor Cyan
    $proc = Start-Process -FilePath $installerPath -ArgumentList @('/S', "/D=$Msys2Root") -Wait -PassThru
    if ($proc.ExitCode -ne 0) {
        throw "MSYS2 installer exited with code $($proc.ExitCode)."
    }
    Remove-Item $installerPath -Force -ErrorAction SilentlyContinue
} else {
    Write-Host "==> MSYS2 already installed at '$Msys2Root', skipping install." -ForegroundColor DarkGray
}

# ---------------------------------------------------------------------------
# 2. Update the package database (two passes; the first may update msys2-runtime
#    and requires a fresh process for the second pass).
# ---------------------------------------------------------------------------
Write-Host "==> Updating MSYS2 package database (pass 1/2)..." -ForegroundColor Cyan
Invoke-MsysBash "pacman -Syu --noconfirm"
Write-Host "==> Updating MSYS2 package database (pass 2/2)..." -ForegroundColor Cyan
Invoke-MsysBash "pacman -Syu --noconfirm"

# ---------------------------------------------------------------------------
# 3. Install the CLANG64 toolchain (Clang, LLD, CMake, Ninja, Git, Python).
# ---------------------------------------------------------------------------
$packages = @(
    'mingw-w64-clang-x86_64-clang',   # C/C++ compiler (supports ASan/UBSan + -mavx2)
    'mingw-w64-clang-x86_64-lld',     # linker that pairs well with Clang sanitizers
    'mingw-w64-clang-x86_64-cmake',   # build system (>= 3.20)
    'mingw-w64-clang-x86_64-ninja',   # recommended generator
    'mingw-w64-clang-x86_64-git',     # version control
    'mingw-w64-clang-x86_64-python'   # repo ships server.py / pipeline.py etc.
)
$pkgArg = $packages -join ' '
Write-Host "==> Installing CLANG64 toolchain: $pkgArg" -ForegroundColor Cyan
Invoke-MsysBash "pacman -S --needed --noconfirm $pkgArg"

# ---------------------------------------------------------------------------
# 4. Expose the toolchain on PATH.
# ---------------------------------------------------------------------------
$clang64Bin = Join-Path $Msys2Root 'clang64\bin'
Write-Host "==> Registering toolchain on PATH..." -ForegroundColor Cyan
Add-ToUserPath -Directory $clang64Bin

# ---------------------------------------------------------------------------
# 5. Sanity-check that the tools are reachable.
# ---------------------------------------------------------------------------
Write-Host "==> Verifying toolchain..." -ForegroundColor Cyan
foreach ($tool in @('clang', 'clang++', 'cmake', 'ninja', 'git', 'python')) {
    if (Test-OnPath $tool) {
        $version = & $tool --version 2>&1 | Select-Object -First 1
        Write-Host "    [ok] $tool : $version" -ForegroundColor Green
    } else {
        Write-Warning "    [missing] $tool not found on PATH. Restart your terminal and re-run."
    }
}

# ---------------------------------------------------------------------------
# 6. Optional verification build of the Nocturne repo.
# ---------------------------------------------------------------------------
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$RepoRoot  = Split-Path -Parent $ScriptDir
$buildOk   = $false

if (-not $NoBuild) {
    if (Test-Path (Join-Path $RepoRoot 'CMakeLists.txt')) {
        Write-Host "==> Building Nocturne (Debug) as a smoke test..." -ForegroundColor Cyan
        Push-Location $RepoRoot
        try {
            cmake -G Ninja `
                -DCMAKE_BUILD_TYPE=Debug `
                -DCMAKE_C_COMPILER=clang `
                -DCMAKE_CXX_COMPILER=clang++ `
                -B build
            if ($LASTEXITCODE -ne 0) { throw "cmake configure failed." }

            cmake --build build
            if ($LASTEXITCODE -ne 0) { throw "cmake build failed." }

            $buildOk = $true
            Write-Host "==> Build succeeded. Binaries are in 'build/'." -ForegroundColor Green
        } catch {
            Write-Warning "Build step did not complete: $_"
            Write-Host "    The toolchain is installed; to build manually open a NEW terminal and run:" -ForegroundColor Yellow
            Write-Host "      cmake -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -B build" -ForegroundColor Yellow
            Write-Host "      cmake --build build" -ForegroundColor Yellow
            Write-Host "    If ASan/UBSan errors appear at runtime, ensure 'C:\msys2\clang64\bin' is on PATH (the sanitizer DLLs live there)." -ForegroundColor Yellow
        } finally {
            Pop-Location
        }
    } else {
        Write-Host "==> No CMakeLists.txt found next to the repo; skipping build." -ForegroundColor DarkGray
    }
}

# ---------------------------------------------------------------------------
# 7. Final instructions.
# ---------------------------------------------------------------------------
Write-Host ""
Write-Host "====================  SETUP COMPLETE  ====================" -ForegroundColor Green
if (-not $buildOk -and -not $NoBuild) {
    Write-Host "Toolchain installed, but the smoke-test build did not finish." -ForegroundColor Yellow
    Write-Host "Open a NEW terminal (to pick up the updated PATH) and run:" -ForegroundColor Yellow
} else {
    Write-Host "Your Windows toolchain for Nocturne is ready." -ForegroundColor Green
    Write-Host "To build (from a NEW terminal so PATH updates apply):" -ForegroundColor Cyan
}
Write-Host ""
Write-Host "    cmake -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -B build" -ForegroundColor White
Write-Host "    cmake --build build" -ForegroundColor White
Write-Host ""
Write-Host "Optional: build the GoogleTest suite (needs network to fetch GoogleTest):" -ForegroundColor Cyan
Write-Host "    cmake -G Ninja -DCMAKE_BUILD_TYPE=Debug -DNOCTURNE_BUILD_TESTS=ON -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -B build" -ForegroundColor White
Write-Host "    cmake --build build" -ForegroundColor White
Write-Host ""
Write-Host "Re-run this script any time; it is idempotent." -ForegroundColor DarkGray
