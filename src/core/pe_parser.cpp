#include "nocturne/pe_parser.h"

#include <cstring>
#include <stdexcept>

namespace nocturne {

// ============================================================================
// PeParser
// ============================================================================

PeParser::PeParser(const StreamReader& reader) {
    (void)parse(reader);
}

bool PeParser::parse(const StreamReader& reader) {
    valid_ = false;
    format_ = PeFormat::Unknown;
    dos_header_ = {};
    pe_offset_ = 0;
    coff_header_ = {};
    opt32_ = {};
    opt64_ = {};
    image_base_ = 0;
    entry_point_ = 0;
    size_of_image_ = 0;
    subsystem_ = 0;
    section_alignment_ = 0;
    file_alignment_ = 0;
    sections_ptr_ = nullptr;
    sections_count_ = 0;
    data_dirs_ptr_ = nullptr;
    data_dirs_count_ = 0;
    sections_buf_.clear();
    data_dirs_buf_.clear();

    if (!do_parse(reader)) {
        return false;
    }
    valid_ = true;
    return true;
}

bool PeParser::do_parse(const StreamReader& reader) {
    const std::size_t file_size = reader.size();

    // Minimum PE file: DOS header (64 bytes) + PE signature + COFF header (20 bytes)
    if (file_size < sizeof(PeDosHeader) + 4 + sizeof(PeCoffHeader)) {
        return false;
    }

    // --- Parse DOS Header (at offset 0) ---
    dos_header_ = reader.read<PeDosHeader>(0);
    if (!dos_header_.is_valid()) {
        return false;
    }

    pe_offset_ = static_cast<uint32_t>(dos_header_.e_lfanew);

    // Validate PE signature offset is within bounds
    if (pe_offset_ + 4 + sizeof(PeCoffHeader) > file_size) {
        return false;
    }

    // --- Verify PE Signature ---
    const auto pe_sig = reader.read<uint32_t>(pe_offset_);
    if (pe_sig != kPeSignature) {
        return false;
    }

    // --- Parse COFF Header (at PE offset + 4) ---
    const std::size_t coff_offset = pe_offset_ + 4;
    coff_header_ = reader.read<PeCoffHeader>(coff_offset);
    if (!coff_header_.is_valid()) {
        return false;
    }

    // --- Parse Optional Header ---
    const std::size_t opt_offset = coff_offset + sizeof(PeCoffHeader);
    const std::size_t opt_size = coff_header_.size_of_optional_header;

    if (opt_size < 2) {
        return false;
    }
    if (opt_offset + opt_size > file_size) {
        return false;
    }

    // Read the magic to determine PE32 vs PE32+
    const uint16_t opt_magic = reader.read<uint16_t>(opt_offset);

    if (opt_magic == kPeOptMagicPE32Plus) {
        format_ = PeFormat::PE32Plus;

        if (opt_size < PeOptionalHeaderPE32Plus::kBaseSize) {
            return false;
        }

        opt64_ = reader.read<PeOptionalHeaderPE32Plus>(opt_offset);
        image_base_ = opt64_.image_base;
        entry_point_ = opt64_.address_of_entry_point;
        size_of_image_ = opt64_.size_of_image;
        subsystem_ = opt64_.subsystem;
        section_alignment_ = opt64_.section_alignment;
        file_alignment_ = opt64_.file_alignment;

        // Parse data directories (starts after the base optional header)
        const std::size_t dirs_offset = opt_offset + PeOptionalHeaderPE32Plus::kDataDirOffset;
        data_dirs_count_ = opt64_.number_of_rva_and_sizes;

    } else if (opt_magic == kPeOptMagicPE32) {
        format_ = PeFormat::PE32;

        if (opt_size < PeOptionalHeaderPE32::kBaseSize) {
            return false;
        }

        opt32_ = reader.read<PeOptionalHeaderPE32>(opt_offset);
        image_base_ = opt32_.image_base;
        entry_point_ = opt32_.address_of_entry_point;
        size_of_image_ = opt32_.size_of_image;
        subsystem_ = opt32_.subsystem;
        section_alignment_ = opt32_.section_alignment;
        file_alignment_ = opt32_.file_alignment;

        const std::size_t dirs_offset = opt_offset + PeOptionalHeaderPE32::kDataDirOffset;
        data_dirs_count_ = opt32_.number_of_rva_and_sizes;

    } else {
        return false;
    }

    // --- Validate data directories ---
    if (data_dirs_count_ > 0) {
        const std::size_t data_dirs_bytes = data_dirs_count_ * PeDataDirectory::kSize;
        const std::size_t data_dirs_offset = (opt_magic == kPeOptMagicPE32Plus)
            ? (opt_offset + PeOptionalHeaderPE32Plus::kDataDirOffset)
            : (opt_offset + PeOptionalHeaderPE32::kDataDirOffset);

        if (data_dirs_offset + data_dirs_bytes > file_size) {
            return false;
        }

        // Zero-copy: point directly into the mapped region
        data_dirs_ptr_ = reinterpret_cast<const PeDataDirectory*>(
            static_cast<const uint8_t*>(reader.data()) + data_dirs_offset);
    }

    // --- Parse Section Headers ---
    // Sections start right after the optional header
    const std::size_t sections_offset = opt_offset + opt_size;
    const std::size_t sections_bytes = static_cast<std::size_t>(coff_header_.number_of_sections)
                                     * PeSectionHeader::kSize;

    if (sections_offset + sections_bytes > file_size) {
        return false;
    }

    sections_count_ = coff_header_.number_of_sections;

    if (sections_count_ > 0) {
        // Zero-copy: point directly into the mapped region
        sections_ptr_ = reinterpret_cast<const PeSectionHeader*>(
            static_cast<const uint8_t*>(reader.data()) + sections_offset);
    }

    return true;
}

std::span<const PeDataDirectory> PeParser::data_directories() const noexcept {
    if (data_dirs_ptr_ && data_dirs_count_ > 0) {
        return std::span<const PeDataDirectory>(data_dirs_ptr_, data_dirs_count_);
    }
    return {};
}

std::span<const PeSectionHeader> PeParser::sections() const noexcept {
    if (sections_ptr_ && sections_count_ > 0) {
        return std::span<const PeSectionHeader>(sections_ptr_, sections_count_);
    }
    return {};
}

const PeSectionHeader* PeParser::find_section(std::string_view name) const noexcept {
    if (!sections_ptr_ || sections_count_ == 0 || name.empty() || name.size() > 8) {
        return nullptr;
    }

    for (uint16_t i = 0; i < sections_count_; ++i) {
        // Section name is 8 bytes, null-padded, not necessarily null-terminated
        const char* sec_name = reinterpret_cast<const char*>(sections_ptr_[i].name.data());

        // Compare up to the length of the target name
        bool match = true;
        for (std::size_t j = 0; j < name.size(); ++j) {
            if (sec_name[j] != name[j]) {
                match = false;
                break;
            }
        }
        // Also ensure the section name doesn't have extra characters beyond `name`
        if (match && name.size() < 8) {
            if (sec_name[name.size()] != '\0' && sec_name[name.size()] != '\0') {
                // Allow null terminator at the position of name.size()
                // But the section name could be exactly 8 chars (no null terminator)
                // So we only reject if there's a non-null char immediately after `name`
                // in the original section name that isn't part of a longer name
            }
        }

        if (match) {
            // Additional validation: the section name bytes after `name` must be null
            // (unless `name` is exactly 8 chars, in which case the whole 8 bytes are used)
            if (name.size() < 8) {
                bool extra_null = true;
                for (std::size_t j = name.size(); j < 8; ++j) {
                    if (sec_name[j] != '\0') {
                        extra_null = false;
                        break;
                    }
                }
                if (!extra_null) {
                    continue;
                }
            }
            return &sections_ptr_[i];
        }
    }
    return nullptr;
}

}  // namespace nocturne
