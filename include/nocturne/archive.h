#pragma once

#include <cstdint>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace nocturne {

/// Archive format types supported by the extractor.
enum class ArchiveFormat : uint8_t {
    Unknown = 0,
    Zip,
    SevenZip,
};

/// Information about a single entry within an archive.
struct ArchiveEntry {
    std::string path;                       ///< Path within the archive
    std::size_t uncompressed_size = 0;
    std::size_t compressed_size = 0;
    uint16_t compression_method = 0;
    bool is_directory = false;
};

/// Callback invoked for each extracted entry. Receives the entry metadata
/// and a span of the decompressed data. Return false to stop extraction.
using EntryCallback = std::function<bool(const ArchiveEntry&, std::span<const uint8_t>)>;

/// Extract files from ZIP archives with optional recursive unwrapping.
/// Supports stream extraction (no temp files) and archive-in-archive detection.
///
/// Usage:
/// @code
///     nocturne::ArchiveExtractor ext(data_span);
///     ext.extract([](const nocturne::ArchiveEntry& e, std::span<const uint8_t> d) {
///         // process entry ...
///         return true;  // continue
///     });
/// @endcode
class ArchiveExtractor {
public:
    /// @brief Construct an extractor from an in-memory buffer.
    /// @param data Span of the archive contents.
    /// @throws std::runtime_error if the format cannot be identified.
    explicit ArchiveExtractor(std::span<const uint8_t> data);

    /// @brief Construct an extractor by memory-mapping a file.
    /// @param filename Path to the archive file.
    /// @throws std::runtime_error if the file cannot be opened or is not a supported archive.
    explicit ArchiveExtractor(std::string_view filename);

    /// @brief RAII: release resources on destruction.
    ~ArchiveExtractor();

    // Non-copyable, movable
    ArchiveExtractor(const ArchiveExtractor&) = delete;
    ArchiveExtractor& operator=(const ArchiveExtractor&) = delete;
    ArchiveExtractor(ArchiveExtractor&&) noexcept;
    ArchiveExtractor& operator=(ArchiveExtractor&&) noexcept;

    /// @brief Detect the archive format from the data.
    [[nodiscard]] ArchiveFormat format() const noexcept;

    /// @brief List all entries in the archive without extracting.
    [[nodiscard]] std::vector<ArchiveEntry> list_entries() const;

    /// @brief Extract all entries, invoking the callback for each.
    /// @param callback Called per entry with decompressed data.
    /// @param max_depth Maximum recursion depth for nested archives (0 = no recursion).
    /// @return Number of entries extracted.
    std::size_t extract(EntryCallback callback, unsigned max_depth = 1);

    /// @brief Extract a single entry by path.
    /// @param entry_path Path of the entry to extract.
    /// @return Decompressed data, or nullopt if not found or unsupported.
    [[nodiscard]] std::optional<std::vector<uint8_t>>
    extract_entry(std::string_view entry_path) const;

    /// @brief Check if data looks like a supported archive (static check).
    [[nodiscard]] static bool is_archive(std::span<const uint8_t> data) noexcept;

    /// @brief Detect format from magic bytes without full parsing.
    [[nodiscard]] static ArchiveFormat detect_format(std::span<const uint8_t> data) noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nocturne
