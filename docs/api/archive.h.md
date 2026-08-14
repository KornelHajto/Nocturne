# Archive Extractor API Reference

ZIP archive extraction with optional recursive unwrapping. Supports stream extraction (no temp files) and archive-in-archive detection.

**Header:** `nocturne/archive.h`
**Namespace:** `nocturne`

---

## Enums

### `ArchiveFormat`
```cpp
enum class ArchiveFormat : uint8_t {
    Unknown = 0,
    Zip,
    SevenZip,
};
```

## Structs

### `ArchiveEntry`
Information about a single entry within an archive.

```cpp
struct ArchiveEntry {
    std::string path;              // Path within the archive
    std::size_t uncompressed_size = 0;
    std::size_t compressed_size = 0;
    uint16_t compression_method = 0;
    bool is_directory = false;
};
```

## Callback Type

```cpp
using EntryCallback = std::function<bool(const ArchiveEntry&, std::span<const uint8_t>)>;
```

Return `true` to continue extraction, `false` to stop.

## Class: `ArchiveExtractor`

```cpp
class ArchiveExtractor {
public:
    explicit ArchiveExtractor(std::span<const uint8_t> data);
    explicit ArchiveExtractor(std::string_view filename);
    ~ArchiveExtractor();

    // Non-copyable, movable
    ArchiveExtractor(const ArchiveExtractor&) = delete;
    ArchiveExtractor& operator=(const ArchiveExtractor&) = delete;
    ArchiveExtractor(ArchiveExtractor&&) noexcept;
    ArchiveExtractor& operator=(ArchiveExtractor&&) noexcept;

    [[nodiscard]] ArchiveFormat format() const noexcept;
    [[nodiscard]] std::vector<ArchiveEntry> list_entries() const;
    std::size_t extract(EntryCallback callback, unsigned max_depth = 1);
    [[nodiscard]] std::optional<std::vector<uint8_t>>
    extract_entry(std::string_view entry_path) const;

    [[nodiscard]] static bool is_archive(std::span<const uint8_t> data) noexcept;
    [[nodiscard]] static ArchiveFormat detect_format(std::span<const uint8_t> data) noexcept;
};
```

## Constructors

### `ArchiveExtractor(data)`
Construct from an in-memory buffer.

**Parameters:**
- `data` — `std::span<const uint8_t>` — Archive contents.

**Throws:** `std::runtime_error` if the format cannot be identified.

### `ArchiveExtractor(filename)`
Construct by memory-mapping a file.

**Parameters:**
- `filename` — `std::string_view` — Path to the archive file.

**Throws:** `std::runtime_error` if the file cannot be opened or is not a supported archive.

## Methods

### `format()`
Detect the archive format from the data.

**Returns:** `ArchiveFormat` — Detected format.

### `list_entries()`
List all entries in the archive without extracting.

**Returns:** `std::vector<ArchiveEntry>` — Entry metadata.

### `extract(callback, max_depth)`
Extract all entries, invoking the callback for each.

**Parameters:**
- `callback` — Called per entry with decompressed data.
- `max_depth` — Maximum recursion depth for nested archives (0 = no recursion). Default: 1.

**Returns:** `std::size_t` — Number of entries extracted.

### `extract_entry(entry_path)`
Extract a single entry by path.

**Parameters:**
- `entry_path` — `std::string_view` — Path of the entry.

**Returns:** `std::optional<std::vector<uint8_t>>` — Decompressed data, or `std::nullopt` if not found.

### `is_archive(data)` (static)
Check if data looks like a supported archive.

### `detect_format(data)` (static)
Detect format from magic bytes without full parsing.

## Usage

### List entries
```cpp
nocturne::ArchiveExtractor ext("archive.zip");
for (const auto& entry : ext.list_entries()) {
    std::cout << entry.path << " (" << entry.uncompressed_size << " bytes)" << std::endl;
}
```

### Stream extraction
```cpp
nocturne::ArchiveExtractor ext("archive.zip");
std::size_t count = ext.extract(
    [](const nocturne::ArchiveEntry& e, std::span<const uint8_t> data) {
        std::cout << "Extracted: " << e.path << std::endl;
        return true; // continue
    },
    2  // max recursion depth for nested archives
);
```

### Extract single entry
```cpp
auto data = ext.extract_entry("inner/file.txt");
if (data) {
    // Process data...
}
```
