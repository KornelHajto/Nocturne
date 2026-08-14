# PE Parser API Reference

Zero-copy PE32/PE32+ parser using pointer arithmetic on memory-mapped data. Supports both 32-bit and 64-bit Windows executables.

**Header:** `nocturne/pe_parser.h`
**Namespace:** `nocturne`

---

## Enums

### `PeFormat`
```cpp
enum class PeFormat : uint8_t {
    Unknown = 0,
    PE32    = 1,  // 32-bit
    PE32Plus = 2, // 64-bit
};
```

### `PeSubsystem`
```cpp
enum class PeSubsystem : uint16_t {
    Unknown                = 0,
    Native                 = 1,
    WindowsGui             = 2,
    WindowsCui             = 3,
    // ... (see header for full list)
};
```

## Structs

### `PeDosHeader`
DOS MZ header (at file offset 0).

| Field | Type | Description |
|-------|------|-------------|
| `e_magic` | `uint16_t` | Magic number (0x5A4D = "MZ") |
| `e_lfanew` | `uint32_t` | File offset to PE signature |

### `PeCoffHeader`
COFF file header (20 bytes).

| Field | Type | Description |
|-------|------|-------------|
| `machine` | `uint16_t` | Target machine type |
| `number_of_sections` | `uint16_t` | Number of sections |
| `time_date_stamp` | `uint32_t` | Linker timestamp |
| `characteristics` | `uint16_t` | File characteristics flags |

### `PeDataDirectory`
Data directory entry (8 bytes each).

| Field | Type | Description |
|-------|------|-------------|
| `virtual_address` | `uint32_t` | RVA of the table |
| `size` | `uint32_t` | Size of the table |

### `PeSectionHeader`
Section header (40 bytes each).

| Field | Type | Description |
|-------|------|-------------|
| `name` | `std::array<uint8_t, 8>` | Section name (null-padded) |
| `virtual_size` | `uint32_t` | Virtual size |
| `virtual_address` | `uint32_t` | RVA |
| `size_of_raw_data` | `uint32_t` | Size of raw data |
| `pointer_to_raw_data` | `uint32_t` | File offset of raw data |
| `characteristics` | `uint32_t` | Section flags |

**Section Flag Constants:**
- `PeSectionHeader::kCntCode` — Contains executable code
- `PeSectionHeader::kCntInitializedData` — Contains initialized data
- `PeSectionHeader::kMemExecute` — Executable section
- `PeSectionHeader::kMemRead` — Readable section
- `PeSectionHeader::kMemWrite` — Writable section

## Class: `PeParser`

```cpp
class PeParser {
public:
    PeParser() = default;
    explicit PeParser(const StreamReader& reader);
    [[nodiscard]] bool parse(const StreamReader& reader);

    [[nodiscard]] bool is_valid() const noexcept;
    [[nodiscard]] PeFormat format() const noexcept;
    [[nodiscard]] bool is_pe32plus() const noexcept;

    // DOS Header
    [[nodiscard]] const PeDosHeader& dos_header() const noexcept;

    // COFF Header
    [[nodiscard]] const PeCoffHeader& coff_header() const noexcept;
    [[nodiscard]] uint16_t machine() const noexcept;
    [[nodiscard]] uint16_t number_of_sections() const noexcept;

    // Key Fields
    [[nodiscard]] uint64_t image_base() const noexcept;
    [[nodiscard]] uint32_t entry_point() const noexcept;
    [[nodiscard]] uint32_t size_of_image() const noexcept;
    [[nodiscard]] uint16_t subsystem() const noexcept;
    [[nodiscard]] uint32_t section_alignment() const noexcept;
    [[nodiscard]] uint32_t file_alignment() const noexcept;

    // Data Directories and Sections
    [[nodiscard]] std::span<const PeDataDirectory> data_directories() const noexcept;
    [[nodiscard]] std::span<const PeSectionHeader> sections() const noexcept;
    [[nodiscard]] const PeSectionHeader* find_section(std::string_view name) const noexcept;
};
```

## Usage

### Parse a PE file
```cpp
#include "nocturne/stream_reader.h"
#include "nocturne/pe_parser.h"

nocturne::StreamReader reader("sample.exe");
nocturne::PeParser parser(reader);

if (parser.is_valid()) {
    std::cout << "Format: " << (parser.is_pe32plus() ? "PE32+" : "PE32") << std::endl;
    std::cout << "Entry point: 0x" << std::hex << parser.entry_point() << std::endl;
    std::cout << "Sections: " << parser.number_of_sections() << std::endl;
}
```

### Find a specific section
```cpp
auto* text = parser.find_section(".text");
if (text) {
    std::cout << ".text section at offset 0x" << std::hex
              << text->pointer_to_raw_data << std::endl;
}
```
