# StreamReader API Reference

Zero-copy memory-mapped file reader. Provides safe, bounds-checked access to file contents without copying data into user-space buffers.

**Header:** `nocturne/stream_reader.h`
**Namespace:** `nocturne`

---

## Class: `StreamReader`

```cpp
class StreamReader {
public:
    explicit StreamReader(std::string_view filename);
    ~StreamReader();

    // Non-copyable, movable
    StreamReader(const StreamReader&) = delete;
    StreamReader& operator=(const StreamReader&) = delete;
    StreamReader(StreamReader&& other) noexcept;
    StreamReader& operator=(StreamReader&& other) noexcept;

    [[nodiscard]] const uint8_t* data() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::span<const uint8_t> view() const noexcept;

    template<typename T>
    [[nodiscard]] const T& read(std::size_t offset) const;
};
```

## Constructor

### `StreamReader(std::string_view filename)`
Open and memory-map a file for zero-copy reading.

**Parameters:**
- `filename` — Path to the file to open.

**Throws:** `std::runtime_error` if the file cannot be opened or mapped.

**Example:**
```cpp
nocturne::StreamReader reader("/path/to/file.exe");
```

## Methods

### `data()`
Returns a pointer to the beginning of the mapped region.

**Returns:** `const uint8_t*` — Pointer to mapped data.

### `size()`
Returns the size of the mapped region in bytes.

**Returns:** `std::size_t` — File size in bytes.

### `view()`
Returns a `std::span` covering the entire mapped region.

**Returns:** `std::span<const uint8_t>` — Full span of mapped data.

### `read<T>(offset)`
Read a value of type `T` at the given byte offset.

**Template Parameters:**
- `T` — POD type to read.

**Parameters:**
- `offset` — Byte offset from the start of the mapped region.

**Returns:** `const T&` — Reference to the value at the offset.

**Throws:** `std::out_of_range` if the read would exceed the mapped region.

**Example:**
```cpp
// Read a 32-bit integer at offset 0x3C
auto& pe_offset = reader.read<uint32_t>(0x3C);
```

## Usage Patterns

### Basic file reading
```cpp
#include "nocturne/stream_reader.h"

nocturne::StreamReader reader("sample.exe");
std::span<const uint8_t> data = reader.view();

// Access raw bytes
uint8_t first_byte = data[0];
```

### Type-safe structured reads
```cpp
#include "nocturne/stream_reader.h"

nocturne::StreamReader reader("sample.exe");
const auto& dos_signature = reader.read<uint16_t>(0); // Should be 0x5A4D ("MZ")
```

### Move semantics
```cpp
nocturne::StreamReader reader1("file.exe");
nocturne::StreamReader reader2 = std::move(reader1); // Valid, reader1 is moved-from
```
