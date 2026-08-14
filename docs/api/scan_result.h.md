# ScanResult API Reference

Structured output of scan results in JSON, CSV, and human-readable text formats. Thread-safe result accumulation.

**Header:** `nocturne/scan_result.h`
**Namespace:** `nocturne`

---

## Enum: `OutputFormat`

```cpp
enum class OutputFormat : int {
    TEXT = 0,   // Human-readable text output (default)
    JSON = 1,   // JSON output for programmatic use
    CSV  = 2    // CSV output for spreadsheet import
};
```

## Structs

### `ScanResult`
Single scan result entry.

```cpp
struct ScanResult {
    std::string file_path;    // Path to the scanned file
    std::string status;       // "clean", "infected", "unknown", "error"
    std::string hash;         // SHA-256 hex string
    std::string signature;    // Signature name if matched, empty otherwise
};
```

### `ScanSummary`
Scan summary statistics.

```cpp
struct ScanSummary {
    std::size_t total = 0;
    std::size_t clean = 0;
    std::size_t infected = 0;
    std::size_t unknown = 0;
    std::size_t errors = 0;
};
```

## Free Functions

### `parse_output_format(s)`
Parse OutputFormat from string.

**Parameters:**
- `s` — `std::string_view` — "json", "text", or "csv".

**Returns:** `OutputFormat` — Parsed format, defaults to TEXT if unrecognized.

### `output_format_str(fmt)`
Convert OutputFormat enum to string representation.

## Class: `ScanResultWriter`

Thread-safe scan result writer. Accumulates scan results and outputs them in the specified format.

```cpp
class ScanResultWriter {
public:
    explicit ScanResultWriter(OutputFormat format = OutputFormat::TEXT);

    void begin();
    void add_result(const ScanResult& result);
    void end();

    [[nodiscard]] const ScanSummary& summary() const noexcept;
    [[nodiscard]] OutputFormat format() const noexcept;
};
```

## Methods

### `ScanResultWriter(format)`
Construct writer for the specified output format.

### `begin()`
Begin output session. Writes format-specific headers. Must be called before `add_result()`.

### `add_result(result)`
Add a single scan result. Thread-safe. For TEXT format, writes immediately. For JSON/CSV, accumulates for batch output at `end()`.

### `end()`
End output session and write summary.

### `summary()`
Get the current summary statistics.

## Output Formats

### TEXT
```
=== Nocturne Scan Results ===
[INFECTED] /path/to/malware.exe (signature: Trojan.Generic)
[CLEAN]    /path/to/good.exe
[ERROR]    /path/to/locked.dll (access denied)

--- Summary ---
Total: 3 | Clean: 1 | Infected: 1 | Errors: 1
```

### JSON
```json
{
  "results": [
    {
      "path": "/path/to/malware.exe",
      "status": "infected",
      "hash": "abc123...",
      "signature": "Trojan.Generic"
    }
  ],
  "summary": {
    "total": 3,
    "clean": 1,
    "infected": 1,
    "errors": 1
  }
}
```

### CSV
```
path,status,hash,signature
/path/to/malware.exe,infected,abc123...,Trojan.Generic
/path/to/good.exe,clean,def456...,
```

## Usage

```cpp
#include "nocturne/scan_result.h"

nocturne::ScanResultWriter writer(nocturne::OutputFormat::JSON);
writer.begin();

writer.add_result({"/path/to/file1.exe", "infected", "abc123...", "Trojan.Generic"});
writer.add_result({"/path/to/file2.exe", "clean", "def456...", ""});

writer.end();

// Access summary
const auto& s = writer.summary();
std::cout << "Scanned: " << s.total << " files" << std::endl;
std::cout << "Infected: " << s.infected << std::endl;
```
