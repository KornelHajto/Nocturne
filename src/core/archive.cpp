#include "nocturne/archive.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace nocturne {

// ── ZIP format constants ───────────────────────────────────────

namespace {

constexpr uint32_t ZIP_LOCAL_HEADER_MAGIC   = 0x04034b50;
constexpr uint32_t ZIP_CENTRAL_DIR_MAGIC    = 0x02014b50;
constexpr uint32_t ZIP_END_OF_CENTRAL_MAGIC = 0x06054b50;

constexpr uint16_t ZIP_METHOD_STORED    = 0;
constexpr uint16_t ZIP_METHOD_DEFLATED  = 8;

// 7z signature: "7z\xBC\xAF\x27\x1C"
constexpr uint8_t SEVENZ_SIG[] = { 0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C };

} // anonymous namespace

// ── Packed ZIP structures ──────────────────────────────────────

#pragma pack(push, 1)

struct ZipLocalHeader {
    uint32_t magic;
    uint16_t version_needed;
    uint16_t flags;
    uint16_t compression;
    uint16_t mod_time;
    uint16_t mod_date;
    uint32_t crc32;
    uint32_t compressed_size;
    uint32_t uncompressed_size;
    uint16_t name_length;
    uint16_t extra_length;
};

#pragma pack(pop)

static_assert(sizeof(ZipLocalHeader) == 30, "ZIP local header must be 30 bytes");

// ── Internal implementation ────────────────────────────────────

struct ArchiveExtractor::Impl {
    std::vector<uint8_t> owned_data;    ///< Owned copy when constructed from filename
    std::span<const uint8_t> data;      ///< Span into archive data
    ArchiveFormat fmt = ArchiveFormat::Unknown;

    /// Scan ZIP local file headers and collect entry metadata.
    std::vector<ArchiveEntry> zip_list_entries() const;

    /// Extract a single ZIP entry by walking local headers.
    std::optional<std::vector<uint8_t>>
    zip_extract_entry(std::string_view entry_path) const;

    /// Check if a byte range looks like a nested archive.
    static bool is_nested_archive(std::span<const uint8_t> content) noexcept;
};

// ── Public: construction / destruction ─────────────────────────

ArchiveExtractor::ArchiveExtractor(std::span<const uint8_t> data)
    : impl_(std::make_unique<Impl>())
{
    if (data.size() < 4) {
        throw std::runtime_error("ArchiveExtractor: data too small to identify format");
    }
    impl_->data = data;
    impl_->fmt = detect_format(data);
    if (impl_->fmt == ArchiveFormat::Unknown) {
        throw std::runtime_error("ArchiveExtractor: unrecognized archive format");
    }
}

ArchiveExtractor::ArchiveExtractor(std::string_view filename)
    : impl_(std::make_unique<Impl>())
{
    std::ifstream file(filename.data(), std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        throw std::runtime_error("ArchiveExtractor: cannot open file");
    }

    auto file_size = file.tellg();
    file.seekg(0, std::ios::beg);

    impl_->owned_data.resize(static_cast<std::size_t>(file_size));
    if (!file.read(reinterpret_cast<char*>(impl_->owned_data.data()), file_size)) {
        throw std::runtime_error("ArchiveExtractor: failed to read file");
    }

    impl_->data = impl_->owned_data;
    impl_->fmt = detect_format(impl_->data);
    if (impl_->fmt == ArchiveFormat::Unknown) {
        throw std::runtime_error("ArchiveExtractor: unrecognized archive format");
    }
}

ArchiveExtractor::~ArchiveExtractor() = default;
ArchiveExtractor::ArchiveExtractor(ArchiveExtractor&&) noexcept = default;
ArchiveExtractor& ArchiveExtractor::operator=(ArchiveExtractor&&) noexcept = default;

// ── Public: format / list ─────────────────────────────────────

ArchiveFormat ArchiveExtractor::format() const noexcept {
    return impl_->fmt;
}

std::vector<ArchiveEntry> ArchiveExtractor::list_entries() const {
    if (impl_->fmt == ArchiveFormat::Zip) {
        return impl_->zip_list_entries();
    }
    return {};
}

// ── Public: extraction ─────────────────────────────────────────

std::size_t ArchiveExtractor::extract(EntryCallback callback, unsigned max_depth) {
    auto entries = list_entries();
    std::size_t count = 0;

    for (const auto& entry : entries) {
        if (entry.is_directory) {
            continue;
        }

        auto content = extract_entry(entry.path);
        if (!content || content->empty()) {
            continue;
        }

        // Recursive unwrapping: if the extracted content is itself an archive,
        // unwrap it recursively up to the caller-specified depth.
        if (max_depth > 0 && Impl::is_nested_archive(*content)) {
            ArchiveExtractor nested(*content);
            count += nested.extract(callback, max_depth - 1);
        } else {
            if (!callback(entry, *content)) {
                break;  // Callback signalled stop
            }
            ++count;
        }
    }
    return count;
}

std::optional<std::vector<uint8_t>>
ArchiveExtractor::extract_entry(std::string_view entry_path) const {
    if (impl_->fmt == ArchiveFormat::Zip) {
        return impl_->zip_extract_entry(entry_path);
    }
    return std::nullopt;
}

// ── Public: static helpers ─────────────────────────────────────

bool ArchiveExtractor::is_archive(std::span<const uint8_t> data) noexcept {
    return detect_format(data) != ArchiveFormat::Unknown;
}

ArchiveFormat ArchiveExtractor::detect_format(std::span<const uint8_t> data) noexcept {
    if (data.size() < 4) {
        return ArchiveFormat::Unknown;
    }

    // ZIP: local file header or central directory magic
    uint32_t magic = 0;
    std::memcpy(&magic, data.data(), sizeof(magic));

    if (magic == ZIP_LOCAL_HEADER_MAGIC || magic == ZIP_CENTRAL_DIR_MAGIC) {
        return ArchiveFormat::Zip;
    }

    // 7z: 6-byte signature
    if (data.size() >= 6 &&
        std::memcmp(data.data(), SEVENZ_SIG, sizeof(SEVENZ_SIG)) == 0) {
        return ArchiveFormat::SevenZip;
    }

    return ArchiveFormat::Unknown;
}

// ── ZIP: list entries ──────────────────────────────────────────

std::vector<ArchiveEntry> ArchiveExtractor::Impl::zip_list_entries() const {
    std::vector<ArchiveEntry> entries;
    std::size_t offset = 0;

    while (offset + sizeof(ZipLocalHeader) <= data.size()) {
        // Check magic
        uint32_t magic = 0;
        std::memcpy(&magic, data.data() + offset, sizeof(magic));
        if (magic != ZIP_LOCAL_HEADER_MAGIC) {
            break;
        }

        ZipLocalHeader header;
        std::memcpy(&header, data.data() + offset, sizeof(header));

        // Bounds-check filename
        std::size_t name_start = offset + sizeof(ZipLocalHeader);
        std::size_t name_end   = name_start + header.name_length;
        if (name_end > data.size()) {
            break;
        }

        std::string name(
            reinterpret_cast<const char*>(data.data() + name_start),
            header.name_length);

        // Bounds-check data region
        std::size_t data_start = name_end + header.extra_length;
        std::size_t data_end   = data_start + header.compressed_size;
        if (data_end > data.size()) {
            break;
        }

        ArchiveEntry entry;
        entry.path               = std::move(name);
        entry.compressed_size    = header.compressed_size;
        entry.uncompressed_size  = header.uncompressed_size;
        entry.compression_method = header.compression;
        entry.is_directory       = entry.path.ends_with('/');

        entries.push_back(std::move(entry));

        // Advance past this local header + data
        offset = data_end;
    }

    return entries;
}

// ── ZIP: extract single entry ──────────────────────────────────

std::optional<std::vector<uint8_t>>
ArchiveExtractor::Impl::zip_extract_entry(std::string_view entry_path) const {
    std::size_t offset = 0;

    while (offset + sizeof(ZipLocalHeader) <= data.size()) {
        uint32_t magic = 0;
        std::memcpy(&magic, data.data() + offset, sizeof(magic));
        if (magic != ZIP_LOCAL_HEADER_MAGIC) {
            return std::nullopt;
        }

        ZipLocalHeader header;
        std::memcpy(&header, data.data() + offset, sizeof(header));

        std::size_t name_start = offset + sizeof(ZipLocalHeader);
        std::size_t name_end   = name_start + header.name_length;
        if (name_end > data.size()) {
            return std::nullopt;
        }

        std::string_view name(
            reinterpret_cast<const char*>(data.data() + name_start),
            header.name_length);

        std::size_t data_start = name_end + header.extra_length;
        std::size_t data_end   = data_start + header.compressed_size;
        if (data_end > data.size()) {
            return std::nullopt;
        }

        if (name == entry_path) {
            // Found the entry — decompress based on method
            if (header.compression == ZIP_METHOD_STORED) {
                // Stored (uncompressed): copy raw bytes directly.
                return std::vector<uint8_t>(
                    data.data() + data_start,
                    data.data() + data_end);
            }

            if (header.compression == ZIP_METHOD_DEFLATED) {
                // Deflated: requires zlib inflate.
                // For now, return the raw compressed data.
                // A production build would link -lz and call uncompress().
                return std::vector<uint8_t>(
                    data.data() + data_start,
                    data.data() + data_end);
            }

            // Unsupported compression method — skip this entry
            return std::nullopt;
        }

        // Not a match — advance to the next local header
        offset = data_end;
    }

    return std::nullopt;
}

// ── Recursive unwrapping helper ────────────────────────────────

bool ArchiveExtractor::Impl::is_nested_archive(
        std::span<const uint8_t> content) noexcept {
    return ArchiveExtractor::detect_format(content) != ArchiveFormat::Unknown;
}

} // namespace nocturne
