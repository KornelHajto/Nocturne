# YaraEngine API Reference

YARA rule engine that parses rule files and matches against in-memory buffers. Rules are parsed from a simplified YARA-like text format and executed using the SIMD-accelerated matcher.

**Header:** `nocturne/yara_engine.h`
**Namespace:** `nocturne`

---

## Enums

### `StringModifier`
```cpp
enum class StringModifier : uint8_t {
    None    = 0,
    NoCase  = 1 << 0,  // Case-insensitive matching
    Wide    = 1 << 1,  // UTF-16 LE matching
    Ascii   = 1 << 2,  // ASCII matching
    Xor     = 1 << 3,  // XOR obfuscation
};
```

### `ConditionOp`
```cpp
enum class ConditionOp {
    True,       // Literal true
    AllOf,      // All specified strings match
    AnyOf,      // Any specified string matches
    NoneOf,     // None match
    StringAt,   // String at a specific offset
    And,        // Logical AND
    Or,         // Logical OR
};
```

## Structs

### `YaraString`
A single string definition within a YARA rule.

| Field | Type | Description |
|-------|------|-------------|
| `name` | `std::string` | String name (e.g. "$s1") |
| `pattern` | `std::vector<uint8_t>` | Raw byte pattern |
| `modifiers` | `uint8_t` | Bitmask of StringModifier |
| `is_hex` | `bool` | Whether defined as hex literal |

### `CompiledRule`
A compiled YARA rule ready for execution.

| Field | Type | Description |
|-------|------|-------------|
| `name` | `std::string` | Rule name |
| `meta` | `unordered_map<string, string>` | Key-value metadata |
| `strings` | `std::vector<YaraString>` | String patterns |
| `condition_text` | `std::string` | Original condition text |
| `root_op` | `ConditionOp` | Root condition operator |
| `required_strings` | `std::vector<std::string>` | Strings for AllOf/AnyOf |

### `StringMatch`
```cpp
struct StringMatch {
    std::string string_name;   // e.g. "$s1"
    std::size_t offset = 0;    // Byte offset in buffer
};
```

## Class: `YaraEngine`

```cpp
class YaraEngine {
public:
    [[nodiscard]] bool parse(std::string_view text);
    [[nodiscard]] std::vector<ScanResult>
    scan(std::span<const uint8_t> buffer) const;
    [[nodiscard]] std::optional<ScanResult>
    scan_rule(std::span<const uint8_t> buffer, std::string_view rule_name) const;
    [[nodiscard]] std::size_t rule_count() const noexcept;
    [[nodiscard]] bool has_rules() const noexcept;
    [[nodiscard]] const std::string& error() const noexcept;
    [[nodiscard]] const std::vector<CompiledRule>& rules() const noexcept;
};
```

## Methods

### `parse(text)`
Parse YARA rule text (can contain multiple rules).

**Parameters:**
- `text` — `std::string_view` — Rule text.

**Returns:** `bool` — True on success, false on parse error.

**Error:** Check `error()` for the last parse error message.

### `scan(buffer)`
Scan a buffer against all compiled rules.

**Parameters:**
- `buffer` — `std::span<const uint8_t>` — Data to scan.

**Returns:** `std::vector<ScanResult>` — Results for rules that matched.

### `scan_rule(buffer, rule_name)`
Scan a single buffer against a specific rule by name.

**Returns:** `std::optional<ScanResult>` — Result if matched, `std::nullopt` otherwise.

### `rule_count()`
Number of compiled rules.

### `has_rules()`
Check if any rules are loaded.

### `error()`
Get the last parse error message (empty if no error).

## YARA Rule Syntax (Subset)

```
rule rule_name {
    meta:
        author = "Security Team"
        description = "Detects known malware"
    strings:
        $s1 = "literal string"
        $s2 = "case insensitive" nocase
        $hex1 = { AA BB CC DD }
        $hex2 = { DE AD }
    condition:
        any of them
}
```

## Supported Condition Keywords

| Keyword | Description |
|---------|-------------|
| `any of them` | True if any string matches |
| `all of them` | True if all strings match |
| `none of them` | True if no strings match |
| `X of them` | At least X strings match |
| `true` | Always true |
| `$var` | Single string match |
| `$v1 and $v2` | Logical AND |
| `$v1 or $v2` | Logical OR |
| `filesize > N` | Buffer size check |

## Usage

```cpp
#include "nocturne/yara_engine.h"

nocturne::YaraEngine engine;
engine.parse(R"(
    rule malware_detector {
        meta:
            description = "Detects known malware strings"
        strings:
            $s1 = "CreateRemoteThread"
            $s2 = "VirtualAllocEx"
            $hex1 = { 55 8B EC 83 EC }
        condition:
            any of them
    }
)");

auto results = engine.scan(file_data);
for (const auto& result : results) {
    std::cout << "Matched: " << result.rule_name << std::endl;
    for (const auto& match : result.matched_strings) {
        std::cout << "  " << match.string_name
                  << " at offset " << match.offset << std::endl;
    }
}
```
