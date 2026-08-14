#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "nocturne/pe_parser.h"
#include "nocturne/stream_reader.h"

namespace nocturne {

// ============================================================================
// WIN_CERTIFICATE Structure (from wintrust.h)
// ============================================================================

#pragma pack(push, 1)

/// WIN_CERTIFICATE header — sits at the start of each attribute certificate.
struct WinCertificate {
    uint32_t dw_length{};     // Total length of this certificate entry
    uint16_t w_revision{};    // WIN_CERT_REVISION_1_0 = 0x0100
    uint16_t w_certificate_type{};  // WIN_CERT_TYPE_PKCS_SIGNED_DATA = 0x0002

    static constexpr uint16_t kRevision10    = 0x0100;
    static constexpr uint16_t kTypePkcsSignedData = 0x0002;

    static constexpr std::size_t kHeaderSize = 8;
};

#pragma pack(pop)

// ============================================================================
// Authenticode — PE Authenticode signature extraction and verification
// ============================================================================

class Authenticode {
public:
    Authenticode() = default;

    /// @brief Extract Authenticode signature from a PE file.
    /// @param reader Memory-mapped PE file (must outlive this object).
    /// @param parser Already-parsed PE structure.
    /// @throws std::runtime_error if extraction fails.
    Authenticode(const StreamReader& reader, const PeParser& parser);

    /// Extract the Authenticode signature. Returns true on success.
    [[nodiscard]] bool extract(const StreamReader& reader, const PeParser& parser);

    /// Whether a signature was found.
    [[nodiscard]] bool has_signature() const noexcept { return has_signature_; }

    /// The security directory entry (data directory index 4).
    [[nodiscard]] const PeDataDirectory& security_directory() const noexcept { return security_dir_; }

    /// File offset where the WIN_CERTIFICATE begins.
    [[nodiscard]] uint32_t certificate_file_offset() const noexcept { return cert_offset_; }

    /// Total length of the WIN_CERTIFICATE entry.
    [[nodiscard]] uint32_t certificate_length() const noexcept { return cert_length_; }

    /// WIN_CERTIFICATE w_revision field.
    [[nodiscard]] uint16_t certificate_revision() const noexcept { return cert_revision_; }

    /// WIN_CERTIFICATE w_certificate_type field.
    [[nodiscard]] uint16_t certificate_type() const noexcept { return cert_type_; }

    /// The raw PKCS#7 signedData blob (everything after the WIN_CERTIFICATE header).
    [[nodiscard]] std::span<const uint8_t> pkcs7_signed_data() const noexcept;

    /// Check if the certificate type is PKCS#7 signed data.
    [[nodiscard]] bool is_pkcs7() const noexcept { return cert_type_ == WinCertificate::kTypePkcsSignedData; }

    /// Get the file offset where PKCS#7 data starts.
    [[nodiscard]] uint32_t pkcs7_offset() const noexcept { return pkcs7_offset_; }

    /// Get the size of the PKCS#7 data.
    [[nodiscard]] uint32_t pkcs7_size() const noexcept { return pkcs7_size_; }

private:
    bool has_signature_ = false;

    PeDataDirectory security_dir_{};
    uint32_t cert_offset_ = 0;   // File offset of WIN_CERTIFICATE
    uint32_t cert_length_ = 0;   // dw_length
    uint16_t cert_revision_ = 0; // w_revision
    uint16_t cert_type_ = 0;     // w_certificate_type

    uint32_t pkcs7_offset_ = 0;  // File offset of PKCS#7 data
    uint32_t pkcs7_size_ = 0;    // Size of PKCS#7 data

    // Owned copy of PKCS#7 data (when we need to read from non-contiguous regions)
    std::vector<uint8_t> pkcs7_buf_;

    // Zero-copy span into the mapped file (preferred path)
    std::span<const uint8_t> pkcs7_span_{};

    /// Convert an RVA to a file offset using the section table.
    [[nodiscard]] static std::optional<uint32_t> rva_to_offset(
        uint32_t rva, std::span<const PeSectionHeader> sections) noexcept;
};

}  // namespace nocturne
