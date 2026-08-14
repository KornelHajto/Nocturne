#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "nocturne/stream_reader.h"

namespace nocturne {

// ============================================================================
// PE Format Constants
// ============================================================================

/// DOS magic: 'M', 'Z'
constexpr uint16_t kPeDosMagic = 0x5A4D;

/// PE signature: 'P', 'E', 0, 0
constexpr uint32_t kPeSignature = 0x00004550;

/// COFF machine types
constexpr uint16_t kPeMachineI386   = 0x014C;  // i386 (PE32)
constexpr uint16_t kPeMachineAmd64  = 0x8664;  // AMD64 (PE32+)

/// PE optional header magic values
constexpr uint16_t kPeOptMagicPE32  = 0x010B;  // PE32
constexpr uint16_t kPeOptMagicPE32Plus = 0x020B;  // PE32+

// ============================================================================
// PE Format On-Disk Structures (little-endian, packed)
// ============================================================================

#pragma pack(push, 1)

/// MS-DOS stub header (first 64 bytes of a PE file).
struct PeDosHeader {
    uint16_t e_magic{};      // 0x00: MZ magic
    uint16_t e_cblp{};       // 0x02: Bytes on last page of file
    uint16_t e_cp{};         // 0x04: Pages in file
    uint16_t e_crlc{};       // 0x06: Relocations
    uint16_t e_cparhdr{};    // 0x08: Size of header in paragraphs
    uint16_t e_minalloc{};   // 0x0A: Minimum extra paragraphs needed
    uint16_t e_maxalloc{};   // 0x0C: Maximum extra paragraphs needed
    uint16_t e_ss{};         // 0x0E: Initial (relative) SS value
    uint16_t e_sp{};         // 0x10: Initial SP value
    uint16_t e_csum{};       // 0x12: Checksum
    uint16_t e_ip{};         // 0x14: Initial IP value
    uint16_t e_cs{};         // 0x16: Initial (relative) CS value
    uint16_t e_lfarlc{};     // 0x18: File address of relocation table
    uint16_t e_ovno{};       // 0x1A: Overlay number
    uint16_t e_res[4]{};     // 0x1C: Reserved words
    uint16_t e_oemid{};      // 0x24: OEM identifier
    uint16_t e_oeminfo{};    // 0x26: OEM information
    uint16_t e_res2[10]{};   // 0x28: Reserved words
    int32_t  e_lfanew{};     // 0x3C: File address of new exe header

    /// Verify this is a valid DOS header.
    [[nodiscard]] bool is_valid() const noexcept {
        return e_magic == kPeDosMagic && e_lfanew > 0;
    }
};

/// COFF File Header (20 bytes, starts at PE signature + 4).
struct PeCoffHeader {
    uint16_t machine{};          // 0x00: Machine type
    uint16_t number_of_sections{}; // 0x02: Number of sections
    uint32_t time_date_stamp{};  // 0x04: Timestamp
    uint32_t pointer_to_symbol_table{}; // 0x08: Symbol table offset
    uint32_t number_of_symbols{}; // 0x0C: Number of symbols
    uint16_t size_of_optional_header{}; // 0x10: Optional header size
    uint16_t characteristics{};  // 0x12: Characteristics

    [[nodiscard]] bool is_valid() const noexcept {
        return (machine == kPeMachineI386 || machine == kPeMachineAmd64)
            && size_of_optional_header > 0;
    }
};

/// PE32 Optional Header (224 bytes base, followed by data directories).
struct PeOptionalHeaderPE32 {
    uint16_t magic{};            // 0x00: PE32 magic (0x010B)
    uint8_t  major_linker_version{}; // 0x02
    uint8_t  minor_linker_version{}; // 0x03
    uint32_t size_of_code{};     // 0x04
    uint32_t size_of_initialized_data{}; // 0x08
    uint32_t size_of_uninitialized_data{}; // 0x0C
    uint32_t address_of_entry_point{}; // 0x10
    uint32_t base_of_code{};     // 0x14
    uint32_t base_of_data{};     // 0x18
    uint32_t image_base{};       // 0x1C
    uint32_t section_alignment{}; // 0x20
    uint32_t file_alignment{};   // 0x24
    uint16_t major_operating_system_version{}; // 0x28
    uint16_t minor_operating_system_version{}; // 0x2A
    uint16_t major_image_version{}; // 0x2C
    uint16_t minor_image_version{}; // 0x2E
    uint16_t major_subsystem_version{}; // 0x30
    uint16_t minor_subsystem_version{}; // 0x32
    uint32_t win32_version_value{}; // 0x34
    uint32_t size_of_image{};    // 0x38
    uint32_t size_of_headers{};  // 0x3C
    uint32_t check_sum{};        // 0x40
    uint16_t subsystem{};        // 0x44
    uint16_t dll_characteristics{}; // 0x46
    uint32_t size_of_stack_reserve{}; // 0x48
    uint32_t size_of_stack_commit{}; // 0x4C
    uint32_t size_of_heap_reserve{}; // 0x50
    uint32_t size_of_heap_commit{}; // 0x54
    uint32_t loader_flags{};     // 0x58
    uint32_t number_of_rva_and_sizes{}; // 0x5C

    static constexpr std::size_t kBaseSize = 0x60;  // 96 bytes
    static constexpr std::size_t kDataDirOffset = 0x60;
    static constexpr std::size_t kDataDirEntrySize = 8;
};

/// PE32+ Optional Header (112 bytes base, followed by data directories).
struct PeOptionalHeaderPE32Plus {
    uint16_t magic{};            // 0x00: PE32+ magic (0x020B)
    uint8_t  major_linker_version{}; // 0x02
    uint8_t  minor_linker_version{}; // 0x03
    uint32_t size_of_code{};     // 0x04
    uint32_t size_of_initialized_data{}; // 0x08
    uint32_t size_of_uninitialized_data{}; // 0x0C
    uint32_t address_of_entry_point{}; // 0x10
    uint32_t base_of_code{};     // 0x14
    uint64_t image_base{};       // 0x18 (64-bit)
    uint32_t section_alignment{}; // 0x20
    uint32_t file_alignment{};   // 0x24
    uint16_t major_operating_system_version{}; // 0x28
    uint16_t minor_operating_system_version{}; // 0x2A
    uint16_t major_image_version{}; // 0x2C
    uint16_t minor_image_version{}; // 0x2E
    uint16_t major_subsystem_version{}; // 0x30
    uint16_t minor_subsystem_version{}; // 0x32
    uint32_t win32_version_value{}; // 0x34
    uint32_t size_of_image{};    // 0x38
    uint32_t size_of_headers{};  // 0x3C
    uint32_t check_sum{};        // 0x40
    uint16_t subsystem{};        // 0x44
    uint16_t dll_characteristics{}; // 0x46
    uint64_t size_of_stack_reserve{}; // 0x48
    uint64_t size_of_stack_commit{}; // 0x50
    uint64_t size_of_heap_reserve{}; // 0x58
    uint64_t size_of_heap_commit{}; // 0x60
    uint32_t loader_flags{};     // 0x68
    uint32_t number_of_rva_and_sizes{}; // 0x6C

    static constexpr std::size_t kBaseSize = 0x70;  // 112 bytes
    static constexpr std::size_t kDataDirOffset = 0x70;
    static constexpr std::size_t kDataDirEntrySize = 8;
};

/// Data directory entry (8 bytes each, present in both PE32 and PE32+).
struct PeDataDirectory {
    uint32_t virtual_address{};  // RVA of the table
    uint32_t size{};             // Size of the table

    static constexpr std::size_t kSize = 8;
};

/// Section header (40 bytes each).
struct PeSectionHeader {
    std::array<uint8_t, 8> name{}; // 0x00: Section name (null-padded)
    uint32_t virtual_size{};       // 0x08: Virtual size (PhysicalAddress in union)
    uint32_t virtual_address{};    // 0x0C: RVA
    uint32_t size_of_raw_data{};   // 0x10: Size of raw data
    uint32_t pointer_to_raw_data{}; // 0x14: File offset of raw data
    uint32_t pointer_to_relocations{}; // 0x18
    uint32_t pointer_to_linenumbers{}; // 0x1C
    uint16_t number_of_relocations{}; // 0x20
    uint16_t number_of_linenumbers{}; // 0x22
    uint32_t characteristics{};    // 0x24: Section flags

    static constexpr std::size_t kSize = 40;

    /// Section contains executable code.
    static constexpr uint32_t kCntCode        = 0x00000020;
    /// Section contains initialized data.
    static constexpr uint32_t kCntInitializedData = 0x00000040;
    /// Section is executable.
    static constexpr uint32_t kMemExecute     = 0x20000000;
    /// Section is readable.
    static constexpr uint32_t kMemRead        = 0x40000000;
    /// Section is writable.
    static constexpr uint32_t kMemWrite       = 0x80000000;
};

#pragma pack(pop)

// ============================================================================
// PE Format Enums
// ============================================================================

/// PE Subsystem values.
enum class PeSubsystem : uint16_t {
    Unknown                  = 0,
    Native                   = 1,
    WindowsGui               = 2,
    WindowsCui               = 3,
    Os2Cui                   = 5,
    PosixCui                 = 7,
    WindowsNacui             = 8,
    WindowsCeGui             = 9,
    EfiApplication           = 10,
    EfiBootServiceDriver     = 11,
    EfiRuntimeDriver         = 12,
    EfiRom                   = 13,
    Xbox                     = 14,
    WindowsBootApplication   = 16,
};

/// PE format variant.
enum class PeFormat : uint8_t {
    Unknown = 0,
    PE32    = 1,  // 32-bit
    PE32Plus = 2, // 64-bit
};

// ============================================================================
// PeParser — Zero-copy PE32/PE32+ parser
// ============================================================================

class PeParser {
public:
    PeParser() = default;

    /// @brief Parse a PE file from a StreamReader (zero-copy).
    /// @param reader Memory-mapped PE file.
    /// @throws std::runtime_error if the file is not a valid PE.
    explicit PeParser(const StreamReader& reader);

    /// Parse the PE structure from the reader. Returns true on success.
    [[nodiscard]] bool parse(const StreamReader& reader);

    /// Whether parse() has been called successfully.
    [[nodiscard]] bool is_valid() const noexcept { return valid_; }

    // --- DOS Header Accessors ---
    [[nodiscard]] const PeDosHeader& dos_header() const noexcept { return dos_header_; }

    // --- PE Signature Offset ---
    [[nodiscard]] uint32_t pe_offset() const noexcept { return pe_offset_; }

    // --- COFF Header Accessors ---
    [[nodiscard]] const PeCoffHeader& coff_header() const noexcept { return coff_header_; }
    [[nodiscard]] uint16_t machine() const noexcept { return coff_header_.machine; }
    [[nodiscard]] uint16_t number_of_sections() const noexcept { return coff_header_.number_of_sections; }

    // --- Format ---
    [[nodiscard]] PeFormat format() const noexcept { return format_; }
    [[nodiscard]] bool is_pe32plus() const noexcept { return format_ == PeFormat::PE32Plus; }

    // --- Key Fields (unified access for both PE32 and PE32+) ---
    [[nodiscard]] uint64_t image_base() const noexcept { return image_base_; }
    [[nodiscard]] uint32_t entry_point() const noexcept { return entry_point_; }
    [[nodiscard]] uint32_t size_of_image() const noexcept { return size_of_image_; }
    [[nodiscard]] uint16_t subsystem() const noexcept { return subsystem_; }
    [[nodiscard]] uint32_t section_alignment() const noexcept { return section_alignment_; }
    [[nodiscard]] uint32_t file_alignment() const noexcept { return file_alignment_; }

    // --- Data Directories ---
    [[nodiscard]] std::span<const PeDataDirectory> data_directories() const noexcept;

    // --- Sections ---
    [[nodiscard]] std::span<const PeSectionHeader> sections() const noexcept;

    // --- Find Section by Name ---
    /// Find a section by name (null-terminated, up to 8 chars).
    /// Returns nullptr if not found.
    [[nodiscard]] const PeSectionHeader* find_section(std::string_view name) const noexcept;

    // --- Access Raw Optional Header ---
    [[nodiscard]] const PeOptionalHeaderPE32& optional_header_pe32() const noexcept { return opt32_; }
    [[nodiscard]] const PeOptionalHeaderPE32Plus& optional_header_pe32plus() const noexcept { return opt64_; }

private:
    bool valid_ = false;
    PeFormat format_ = PeFormat::Unknown;

    PeDosHeader dos_header_{};
    uint32_t pe_offset_ = 0;

    PeCoffHeader coff_header_{};

    // One of these is populated based on format_
    PeOptionalHeaderPE32 opt32_{};
    PeOptionalHeaderPE32Plus opt64_{};

    // Unified fields
    uint64_t image_base_ = 0;
    uint32_t entry_point_ = 0;
    uint32_t size_of_image_ = 0;
    uint16_t subsystem_ = 0;

    uint32_t section_alignment_ = 0;
    uint32_t file_alignment_ = 0;

    // Pointer to sections in the mapped region (zero-copy)
    const PeSectionHeader* sections_ptr_ = nullptr;
    uint16_t sections_count_ = 0;

    // Data directories (pointer into mapped region)
    const PeDataDirectory* data_dirs_ptr_ = nullptr;
    uint32_t data_dirs_count_ = 0;

    // Section storage for when we parse sections into a contiguous array
    std::vector<PeSectionHeader> sections_buf_;
    std::vector<PeDataDirectory> data_dirs_buf_;

    /// Internal parse implementation.
    [[nodiscard]] bool do_parse(const StreamReader& reader);
};

}  // namespace nocturne
