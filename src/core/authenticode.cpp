#include "nocturne/authenticode.h"

#include <cstring>
#include <stdexcept>

namespace nocturne {

// ============================================================================
// Authenticode
// ============================================================================

Authenticode::Authenticode(const StreamReader& reader, const PeParser& parser) {
    (void)extract(reader, parser);
}

bool Authenticode::extract(const StreamReader& reader, const PeParser& parser) {
    // Reset state
    has_signature_ = false;
    security_dir_ = {};
    cert_offset_ = 0;
    cert_length_ = 0;
    cert_revision_ = 0;
    cert_type_ = 0;
    pkcs7_offset_ = 0;
    pkcs7_size_ = 0;
    pkcs7_buf_.clear();
    pkcs7_span_ = {};

    if (!parser.is_valid()) {
        return false;
    }

    // --- Locate the Security Directory (index 4) ---
    const auto data_dirs = parser.data_directories();

    // Need at least 5 data directories (index 4 = Security)
    if (data_dirs.size() < 5) {
        return false;
    }

    security_dir_ = data_dirs[4];

    // Empty security directory means no Authenticode signature
    if (security_dir_.virtual_address == 0 || security_dir_.size == 0) {
        return false;
    }

    // --- Convert RVA to file offset ---
    const auto sections = parser.sections();

    auto file_offset = rva_to_offset(security_dir_.virtual_address, sections);
    if (!file_offset.has_value()) {
        return false;
    }

    cert_offset_ = file_offset.value();
    cert_length_ = security_dir_.size;

    // Validate bounds
    if (cert_offset_ + WinCertificate::kHeaderSize > reader.size()) {
        return false;
    }
    if (cert_offset_ + cert_length_ > reader.size()) {
        return false;
    }

    // --- Parse WIN_CERTIFICATE header ---
    const auto& cert_header = reader.read<WinCertificate>(cert_offset_);
    cert_revision_ = cert_header.w_revision;
    cert_type_ = cert_header.w_certificate_type;

    // The actual dw_length from the header may differ from the data directory size;
    // use the smaller of the two for safety
    if (cert_header.dw_length > 0 && cert_header.dw_length <= cert_length_) {
        cert_length_ = cert_header.dw_length;
    }

    // --- Extract PKCS#7 signed data ---
    // PKCS#7 data starts right after the WIN_CERTIFICATE header
    const uint32_t pkcs7_start = cert_offset_ + WinCertificate::kHeaderSize;
    const uint32_t pkcs7_len = cert_length_ - WinCertificate::kHeaderSize;

    if (pkcs7_len == 0) {
        return false;
    }

    if (pkcs7_start + pkcs7_len > reader.size()) {
        return false;
    }

    pkcs7_offset_ = pkcs7_start;
    pkcs7_size_ = pkcs7_len;

    // Zero-copy: point directly into the mapped region
    pkcs7_span_ = std::span<const uint8_t>(
        static_cast<const uint8_t*>(reader.data()) + pkcs7_start,
        pkcs7_len);

    has_signature_ = true;
    return true;
}

std::span<const uint8_t> Authenticode::pkcs7_signed_data() const noexcept {
    // Return the zero-copy span if available, otherwise the buffer
    if (!pkcs7_span_.empty()) {
        return pkcs7_span_;
    }
    if (!pkcs7_buf_.empty()) {
        return std::span<const uint8_t>(pkcs7_buf_.data(), pkcs7_buf_.size());
    }
    return {};
}

std::optional<uint32_t> Authenticode::rva_to_offset(
    uint32_t rva, std::span<const PeSectionHeader> sections) noexcept
{
    for (const auto& section : sections) {
        // Skip sections with zero raw data (e.g., BSS)
        if (section.size_of_raw_data == 0) {
            continue;
        }

        const uint32_t sec_start = section.virtual_address;
        const uint32_t sec_end = sec_start + section.size_of_raw_data;

        if (rva >= sec_start && rva < sec_end) {
            const uint32_t offset_in_section = rva - sec_start;
            // Sanity check: the offset within the section must not exceed raw data size
            if (offset_in_section >= section.size_of_raw_data) {
                return std::nullopt;
            }
            return section.pointer_to_raw_data + offset_in_section;
        }
    }
    return std::nullopt;
}

}  // namespace nocturne
