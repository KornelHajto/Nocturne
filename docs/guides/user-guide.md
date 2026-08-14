# Nocturne User Guide

## Table of Contents

1. [Installation](#installation)
2. [Quick Start](#quick-start)
3. [Building from Source](#building-from-source)
4. [Usage](#usage)
5. [Configuration](#configuration)
6. [Output Formats](#output-formats)
7. [Command-Line Reference](#command-line-reference)
8. [Troubleshooting](#troubleshooting)

---

## Installation

### Prerequisites

- **C++20 compiler** (GCC 10+, Clang 12+, or MSVC 2019+)
- **CMake** 3.20 or later
- **POSIX system** (Linux, macOS) — uses mmap, pthreads

### Building from Source

```bash
# Clone the repository
git clone http://localhost:3000/kornelhajto/nocturne.git
cd nocturne

# Release build
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)

# Debug build (includes ASan + UBSan)
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j$(nproc)
```

The `nocturne` binary will be at `build/nocturne`.

### Installing

```bash
sudo cp build/nocturne /usr/local/bin/
```

---

## Quick Start

```bash
# Scan a single file
./build/nocturne /path/to/file.exe

# Scan a directory
./build/nocturne /path/to/scan/

# Scan with a signature database
./build/nocturne --db signatures.ndb /path/to/scan/

# Output in JSON format
./build/nocturne --format json --db signatures.ndb /path/to/scan/
```

---

## Usage

### Basic Scanning

```bash
nocturne [OPTIONS] <target>
```

**Target** can be a file path or directory path.

### Scanning a Single File

```bash
nocturne sample.exe
```

Nocturne will:
1. Memory-map the file
2. Compute SHA-256 hash
3. Check against the signature database
4. Parse PE structure if applicable
5. Run YARA rules against the content
6. Report results

### Scanning a Directory

```bash
nocturne /path/to/scan/
```

Uses a concurrent thread pool (default: hardware concurrency) to scan all files in the directory tree.

### Scanning with Extensions Filter

```bash
nocturne --ext .exe,.dll /path/to/scan/
```

Only processes files with the specified extensions.

### Using a Signature Database

```bash
nocturne --db signatures.ndb /path/to/scan/
```

The `.ndb` file contains hash signatures for known malware.

### Using YARA Rules

```bash
nocturne --yara rules.yar /path/to/scan/
```

Custom YARA rules are applied during scanning.

---

## Configuration

### Thread Count

```bash
nocturne --threads 8 /path/to/scan/
```

Controls the number of worker threads for directory scanning. Default: `std::thread::hardware_concurrency()`.

### Log Level

```bash
nocturne --log-level debug /path/to/scan/
```

Available levels: `trace`, `debug`, `info`, `warn`, `error`, `fatal`.

### Recursion Depth

```bash
nocturne --max-depth 3 /path/to/scan/
```

Maximum recursion depth for nested archives. Default: 1.

---

## Output Formats

### Text (Default)

Human-readable output with status prefixes:

```
[INFECTED] /path/to/malware.exe (Trojan.Generic)
[CLEAN]    /path/to/good.exe
[ERROR]    /path/to/locked.dll (access denied)
```

### JSON

Machine-readable JSON output:

```bash
nocturne --format json /path/to/scan/
```

```json
{
  "results": [...],
  "summary": {
    "total": 100,
    "clean": 98,
    "infected": 1,
    "errors": 1
  }
}
```

### CSV

Spreadsheet-compatible output:

```bash
nocturne --format csv /path/to/scan/
```

```csv
path,status,hash,signature
/path/to/file.exe,infected,abc123...,Trojan.Generic
```

---

## Command-Line Reference

```
nocturne [OPTIONS] <target>

Options:
  -h, --help              Show help message
  -v, --version           Show version
  --db <path>             Signature database (.ndb file)
  --yara <path>           YARA rules file
  --format <fmt>          Output format: text, json, csv (default: text)
  --threads <N>           Number of worker threads (default: auto)
  --ext <extensions>      File extension filter (comma-separated)
  --max-depth <N>         Max archive recursion depth (default: 1)
  --log-level <level>     Log level: trace, debug, info, warn, error, fatal
  --verbose, -V           Enable verbose output
  --quiet, -q             Suppress non-essential output
```

---

## Troubleshooting

### "Cannot open file" errors

Ensure the file exists and is readable:
```bash
ls -la /path/to/file
```

### "Permission denied" errors

Run with appropriate permissions or use `sudo`:
```bash
sudo nocturne /protected/directory/
```

### High memory usage

Large files are memory-mapped, which may show as high virtual memory. This is normal — the OS manages physical memory. For very large directories, reduce thread count:
```bash
nocturne --threads 2 /path/to/scan/
```

### Slow scanning

- Use extension filtering to skip irrelevant files: `--ext .exe,.dll`
- Increase thread count for multi-core systems: `--threads 16`
- Ensure the signature database is on fast storage (SSD)

### No threats found

- Ensure you have a signature database: `--db signatures.ndb`
- Verify YARA rules parse correctly: check error output
- Not all files are PE executables — Nocturne also does hash-based detection
