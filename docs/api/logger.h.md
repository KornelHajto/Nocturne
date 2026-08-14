# Logger API Reference

Thread-safe structured logging system with configurable levels. Zero-allocation in hot path using stack buffers for formatted output.

**Header:** `nocturne/logger.h`
**Namespace:** `nocturne`

---

## Enum: `LogLevel`

```cpp
enum class LogLevel : int {
    TRACE = 0,
    DEBUG = 1,
    INFO  = 2,
    WARN  = 3,
    ERROR = 4,
    FATAL = 5
};
```

## Class: `Logger`

Singleton thread-safe logger. Outputs to stderr with format: `[timestamp] LEVEL [component] message`.

```cpp
class Logger {
public:
    static Logger& instance();

    void set_level(LogLevel level) noexcept;
    LogLevel get_level() const noexcept;
    void log(LogLevel level, std::string_view component, std::string_view message);

    template<typename... Args>
    void logf(LogLevel level, std::string_view component, const char* fmt, Args... args);
};
```

## Methods

### `instance()`
Get the singleton logger instance.

### `set_level(level)`
Set minimum log level. Messages below this level are silently dropped.

### `get_level()`
Get current minimum log level.

### `log(level, component, message)`
Log a message at the specified level.

### `logf(level, component, fmt, args...)`
Log with printf-style formatting. Uses a 1024-byte stack buffer (zero-allocation).

## Convenience Macros

### Simple logging
```cpp
NOC_TRACE(component, msg)
NOC_DEBUG(component, msg)
NOC_INFO(component, msg)
NOC_WARN(component, msg)
NOC_ERROR(component, msg)
NOC_FATAL(component, msg)
```

### Formatted logging
```cpp
NOC_TRACE_F(component, fmt, ...)
NOC_DEBUG_F(component, fmt, ...)
NOC_INFO_F(component, fmt, ...)
NOC_WARN_F(component, fmt, ...)
NOC_ERROR_F(component, fmt, ...)
NOC_FATAL_F(component, fmt, ...)
```

## Output Format

```
[2024-01-15 14:30:22] INFO  [scanner] Engine started with 1000 rules
[2024-01-15 14:30:22] WARN  [scanner] File too large: 524288000 bytes
[2024-01-15 14:30:22] ERROR [hasher] Failed to read /path/to/file
```

## Usage

```cpp
#include "nocturne/logger.h"

// Set log level
nocturne::Logger::instance().set_level(nocturne::LogLevel::DEBUG);

// Simple logging
NOC_INFO("main", "Engine started");
NOC_WARN("scanner", "Skipping large file");

// Formatted logging
NOC_INFO_F("main", "Loaded %d rules in %d ms", rule_count, elapsed);
NOC_ERROR_F("hasher", "Failed to hash %s: %s", path, error_msg);
```
