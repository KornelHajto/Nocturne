# Authenticode API Reference

PE Authenticode signature extraction and verification. Parses WIN_CERTIFICATE structures from PE certificate tables.

**Header:** `nocturne/authenticode.h`
**Namespace:** `nocturne`

---

## Struct: `WinCertificate`

WIN_CERTIFICATE header structure (from wintrust.h).

```cpp
#pragma pack(push, 1)
struct WinCertificate {
    uint32_t dw_length{};           // Total length of this certificate entry
    uint16_t w_revision{};          // WIN_CERT_REVISION_1_0 = 0x0100
    uint16_t w_certificate_type{};  // WIN_CERT_TYPE_PKCS_SIGNED_DATA = 0x0002

    static constexpr uint16_t kRevision10        = 0x0100;
    static constexpr uint16_t kTypePkcsSignedData = 0x0002;
    static constexpr std::size_t kHeaderSize = 8;
};
#pragma pack(pop)
```

## Class: `Authenticode`

```cpp
class Authenticode {
public:
    Authenticode() = default;
    Authenticode(const StreamReader& reader, const PeParser& parser);

    [[nodiscard]] bool extract(const StreamReader& reader, const PeParser& parser);
    [[nodiscard]] bool has_signature() const noexcept;

    [[nodiscard]] const PeDataDirectory& security_directory() const noexcept;
    [[nodiscard]] uint32_t certificate_file_offset() const noexcept;
    [[nodiscard]] uint32_t certificate_length() const noexcept;
    [[nodiscard]] uint16_t certificate_revision() const noexcept;
    [[nodiscard]] uint16_t certificate_type() const noexcept;
    [[nodiscard]] std::span<const uint8_t> pkcs7_signed_data() const noexcept;
    [[nodiscard]] bool is_pkcs7() const noexcept;
    [[nodiscard]] uint32_t pkcs7_offset() const noexcept;
    [[nodiscard]] uint32_t pkcs7_size() const noexcept;
};
```

## Methods

### `Authenticode(reader, parser)`
Extract Authenticode signature from a PE file.

**Parameters:**
- `reader` — `const StreamReader&` — Memory-mapped PE file (must outlive this object).
- `parser` — `const PeParser&` — Already-parsed PE structure.

**Throws:** `std::runtime_error` if extraction fails.

### `extract(reader, parser)`
Extract the Authenticode signature. Returns true on success.

### `has_signature()`
Whether a signature was found.

### `certificate_file_offset()`
File offset where the WIN_CERTIFICATE begins.

### `certificate_length()`
Total length of the WIN_CERTIFICATE entry.

### `certificate_revision()`
WIN_CERTIFICATE w_revision field (should be 0x0100).

### `certificate_type()`
WIN_CERTIFICATE w_certificate_type field (0x0002 for PKCS#7).

### `pkcs7_signed_data()`
The raw PKCS#7 signedData blob (everything after the WIN_CERTIFICATE header).

### `is_pkcs7()`
Check if the certificate type is PKCS#7 signed data.

## Usage

```cpp
#include "nocturne/stream_reader.h"
#include "nocturne/pe_parser.h"
#include "nocturne/authenticode.h"

nocturne::StreamReader reader("signed.exe");
nocturne::PeParser parser(reader);
nocturne::Authenticode auth(reader, parser);

if (auth.has_signature() && auth.is_pkcs7()) {
    auto pkcs7 = auth.pkcs7_signed_data();
    std::cout << "PKCS#7 data: " << pkcs7.size() << " bytes" << std::endl;
    std::cout << "Certificate offset: 0x" << std::hex
              << auth.certificate_file_offset() << std::endl;
}
```
