# TuiMonitor API Reference

ANSI-based terminal UI monitor for real-time scan progress. Displays a progress bar, file count, current file, elapsed time, and scan speed using raw ANSI escape codes.

**Header:** `nocturne/tui_monitor.h`
**Namespace:** `nocturne`

---

## Class: `TuiMonitor`

```cpp
class TuiMonitor {
public:
    TuiMonitor();
    ~TuiMonitor();

    // Non-copyable, non-movable
    TuiMonitor(const TuiMonitor&) = delete;
    TuiMonitor& operator=(const TuiMonitor&) = delete;
    TuiMonitor(TuiMonitor&&) = delete;
    TuiMonitor& operator=(TuiMonitor&&) = delete;

    void start(std::size_t estimated_total = 0);
    void update(std::size_t current_count, std::string_view current_file);
    void finish();

    std::size_t file_count() const noexcept;
    bool is_finished() const noexcept;
};
```

## Methods

### `start(estimated_total)`
Begin monitoring. Pass 0 if total file count is unknown.

**Parameters:**
- `estimated_total` — `std::size_t` — Estimated total files (0 if unknown).

### `update(current_count, current_file)`
Update progress with the current file count and path being scanned.

**Parameters:**
- `current_count` — `std::size_t` — Number of files processed so far.
- `current_file` — `std::string_view` — Path of the file currently being scanned.

### `finish()`
Called when scanning is complete. Prints a final summary line.

### `file_count()`
Returns total files processed so far.

**Returns:** `std::size_t` — File count.

### `is_finished()`
Returns true if `finish()` has been called.

**Returns:** `bool`

## Output Format

```
[████████████████████░░░░░░░░░░░░░░░░░░░░] 150/300 files | 50.0 files/sec | 3.0s elapsed
Current: /path/to/being/scanned/file.exe
```

## Usage

```cpp
#include "nocturne/tui_monitor.h"

nocturne::TuiMonitor monitor;
monitor.start(300);  // estimated 300 files

// During scan:
monitor.update(150, "/path/to/current/file.exe");
monitor.update(151, "/path/to/next/file.exe");

// After scan:
monitor.finish();
// Prints: Total: 151 files scanned in 3.0s (50.3 files/sec)
```

## Thread Safety

- Not thread-safe. Use from a single thread.
- Render rate-limited to 80ms minimum interval.
