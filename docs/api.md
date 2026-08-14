# Nocturne API Reference

Complete reference for all public headers in the `nocturne` namespace.

## Table of Contents

- [StreamReader](#streamreader) — Zero-copy memory-mapped file I/O
- [HashEngine](#hashengine) — SHA-256 and Murmur3 hashing
- [BloomFilter](#bloomfilter) — Probabilistic set membership
- [NdbDatabase / NdbWriter](#ndb-database) — Lock-free signature database
- [PeParser](#peparser) — PE32/PE32+ executable parser
- [Authenticode](#authenticode) — PE Authenticode signature extraction
- [SimdMatcher](#simdmatcher) — SIMD-accelerated byte pattern matching
- [YaraEngine](#yaraengine) — YARA rule parsing and evaluation
- [DirCrawler](#dircrawler) — Concurrent directory traversal
- [ArchiveExtractor](#archiveextractor) — ZIP archive extraction
- [RcuSwap / EpochManager](#rcuswap--epochmanager) — Lock-free atomic pointer swap
- [ScanResultWriter](#scanresultwriter) — Multi-format result output
- [TuiMonitor](#tuimonitor) — Terminal progress display
- [Logger](#logger) — Thread-safe structured logging
- [Version](#version) — Build-time version macros

---

## StreamReader

**Header:** `nocturne/stream_reader.h`

Memory-mapped file reader providing zero-copy access to file contents. Uses `mmap()` under the hood for efficient large-file handling.

### Class: `StreamReader`

```cpp
explicit StreamReader(std::string_view filename);
```

Opens and memory-maps a file. Throws `std::runtime_error` if the file cannot be opened or mapped.

| Method | Returns | Description |
|--------|---------|-------------|
| `data()` | `const uint8_t*` | Pointer to the beginning of the mapped region |
| `size()` | `std::size_t` | Size of the mapped region in bytes |
| `view()` | `std::span<const uint8_t>` | Full span of the mapped region |
| `read<T>(offset)` | `const T&` | Read a value of type `T` at the given byte offset |

**Thread Safety:** Read-only after construction; safe for concurrent reads from multiple threads.

**Example:**
```cpp
#include <nocturne/stream_reader.h>

nocturne::StreamReader reader("/path/to/file.bin");
auto data = reader.view();  // std::span<const uint8_t>

// Read a struct at a specific offset
const auto& header = reader.read<SomeStruct>(0);
```

---

## HashEngine

**Header:** `nocturne/hash_engine.h`

Free functions for cryptographic and non-cryptographic hashing. All functions are zero-allocation in the hot path.

| Function | Returns | Description |
|----------|---------|-------------|
| `sha256(data)` | `std::array<uint8_t, 32>` | SHA-256 hash of arbitrary-length data |
| `murmur3_32(data, seed)` | `uint32_t` | MurmurHash3 32-bit hash (default seed = 0) |
| `sha256_file(path)` | `std::array<uint8_t, 32>` | SHA-256 hash of a file at the given path |
| `sha256_to_hex(digest)` | `std::array<char, 64>` | Convert a SHA-256 digest to lowercase hex string |

**Example:**
```cpp
#include <nocturne/hash_engine.h>

auto digest = nocturne::sha256(file_span);
auto hex = nocturne::sha256_to_hex(digest);
// hex.data() -> "a1b2c3d4..."
```

---

## BloomFilter

**Header:** `nocturne/bloom_filter.h`

Probabilistic set membership filter using MurmurHash3 with *k* independent seeds. Zero-allocation in the insert/query hot path.

### Class: `BloomFilter`

```cpp
BloomFilter(std::size_t bit_size_bytes, std::uint32_t num_hashes);
```

| Parameter | Description |
|-----------|-------------|
| `bit_size_bytes` | Size of the internal bit array in bytes |
| `num_hashes` | Number of hash functions (k) to use |

| Method | Returns | Description |
|--------|---------|-------------|
| `insert(key)` | `void` | Insert a key into the filter |
| `might_contain(key)` | `bool` | True if the key *might* be in the set (false positive possible); false if *definitely not* |
| `bit_count()` | `std::size_t` | Total number of bits in the filter |
| `num_hashes()` | `std::uint32_t` | Number of hash functions |
| `clear()` | `void` | Reset all bits to zero |

**Example:**
```cpp
#include <nocturne/bloom_filter.h>

nocturne::BloomFilter filter(1024, 7);  // 8192 bits, 7 hash functions
filter.insert(key_span);
if (filter.might_contain(query_span)) {
    // Might be present — check the actual database
}
```

---

## NDB Database

**Header:** `nocturne/ndb.h`

Nocturne Database (NDB) — a binary format for hash-based malware signatures with Bloom filter acceleration.

### Binary Format

```
NdbHeader (28 bytes)
  magic[4]        'NDB1'
  version         uint32
  entry_count     uint32
  bloom_offset    uint64
  data_offset     uint64

Bloom Filter (reserved, zeroed)

NdbEntry[] (entry_count × 42 bytes each)
  hash_type       uint8  (0=SHA-256, 1=Murmur3)
  hash[32]        raw bytes
  signature_offset uint32 (offset from data_offset)
  signature_len   uint16

Signature Data
  raw signature bytes
```

### Constants

| Constant | Value | Description |
|----------|-------|-------------|
| `kNdbMagic` | `{'N','D','B','1'}` | Magic bytes identifying an NDB file |
| `kNdbVersion` | `1` | Current NDB format version |
| `kNdbMaxHashLen` | `32` | Maximum hash length (SHA-256) |

### Structs

**`NdbHeader`** — 28-byte file header with magic, version, entry count, and offsets.

**`NdbEntry`** — 42-byte per-signature entry containing hash type, hash value, and signature data offset/length.

### Classes

#### `NdbDatabase`

Read-only NDB file accessor with zero-copy memory mapping.

```cpp
explicit NdbDatabase(const StreamReader& reader);
```

| Method | Returns | Description |
|--------|---------|-------------|
| `is_valid()` | `bool` | Whether the database was loaded successfully |
| `entry_count()` | `uint32_t` | Number of signature entries |
| `lookup(hash)` | `std::optional<NdbEntry>` | Look up a hash in the database |
| `lookup_batch(hashes)` | `std::vector<std::optional<NdbEntry>>` | Batch lookup |

#### `NdbWriter`

Builds and serializes NDB files.

```cpp
NdbWriter();
```

| Method | Returns | Description |
|--------|---------|-------------|
| `add_entry(hash_type, hash, signature)` | `void` | Add a signature entry |
| `write(filename)` | `bool` | Serialize the database to a file |
| `serialize()` | `std::vector<uint8_t>` | Serialize to an in-memory buffer |

**Example:**
```cpp
#include <nocturne/ndb.h>
#include <nocturne/stream_reader.h>

// Reading
nocturne::StreamReader reader("signatures.ndb");
nocturne::NdbDatabase db(reader);
auto entry = db.lookup(sha256_hash);

// Writing
nocturne::NdbWriter writer;
writer.add_entry(0, hash_bytes, signature_bytes);
writer.write("output.ndb");
```

---

## PeParser

**Header:** `nocturne/pe_parser.h`

Zero-copy PE32/PE32+ executable parser. Uses pointer arithmetic over memory-mapped files.

### Enums

**`PeFormat`** — `Unknown`, `PE32` (32-bit), `PE32Plus` (64-bit)

**`PeSubsystem`** — Windows subsystem types (Native, GUI, CUI, EFI, Xbox, etc.)

### Structs

**`PeDosHeader`** — MS-DOS stub header (MAGIC = `0x5A4D`).

**`PeCoffHeader`** — COFF file header with machine type, section count, and characteristics.

**`PeOptionalHeaderPE32`** — 32-bit optional header (224 bytes).

**`PeOptionalHeaderPE32Plus`** — 64-bit optional header (240 bytes).

**`PeDataDirectory`** — 8-byte data directory entry (RVA + size). Data directory index 4 = Certificate Table (Authenticode).

**`PeSectionHeader`** — 40-byte section header with name, virtual address, raw data pointer, and characteristics flags (`kCntCode`, `kMemExecute`, `kMemRead`, `kMemWrite`, etc.).

### Class: `PeParser`

```cpp
explicit PeParser(const StreamReader& reader);
bool parse(const StreamReader& reader);
```

| Method | Returns | Description |
|--------|---------|-------------|
| `is_valid()` | `bool` | Whether `parse()` succeeded |
| `format()` | `PeFormat` | PE32 or PE32Plus |
| `is_pe32plus()` | `bool` | True if 64-bit PE |
| `machine()` | `uint16_t` | Machine type from COFF header |
| `number_of_sections()` | `uint16_t` | Number of sections |
| `image_base()` | `uint64_t` | Image base address |
| `entry_point()` | `uint32_t` | Entry point RVA |
| `size_of_image()` | `uint32_t` | Size of the image in memory |
| `subsystem()` | `uint16_t` | Windows subsystem type |
| `section_alignment()` | `uint32_t` | Section alignment |
| `file_alignment()` | `uint32_t` | File alignment |
| `data_directories()` | `std::span<const PeDataDirectory>` | All data directory entries |
| `sections()` | `std::span<const PeSectionHeader>` | All section headers |
| `find_section(name)` | `const PeSectionHeader*` | Find section by name (returns `nullptr` if not found) |

**Example:**
```cpp
#include <nocturne/stream_reader.h>
#include <nocturne/pe_parser.h>

nocturne::StreamReader reader("malware.exe");
nocturne::PeParser parser(reader);

if (parser.is_valid() && parser.is_pe32plus()) {
    std::cout << "64-bit PE, entry: 0x"
              << std::hex << parser.entry_point() << "\n";

    auto sections = parser.sections();
    for (auto& sec : sections) {
        // sec.name, sec.virtual_address, sec.size_of_raw_data
    }
}
```

---

## Authenticode

**Header:** `nocturne/authenticode.h`

Extracts Authenticode digital signatures from PE files. Reads the WIN_CERTIFICATE structure from the PE security data directory.

### Structs

**`WinCertificate`** — 8-byte WIN_CERTIFICATE header:
- `dw_length` — Total certificate entry length
- `w_revision` — Revision (0x0100 = 1.0)
- `w_certificate_type` — Type (0x0002 = PKCS#7 signed data)

### Class: `Authenticode`

```cpp
Authenticode(const StreamReader& reader, const PeParser& parser);
bool extract(const StreamReader& reader, const PeParser& parser);
```

| Method | Returns | Description |
|--------|---------|-------------|
| `has_signature()` | `bool` | Whether a signature was found |
| `security_directory()` | `const PeDataDirectory&` | Security data directory entry |
| `certificate_file_offset()` | `uint32_t` | File offset of WIN_CERTIFICATE |
| `certificate_length()` | `uint32_t` | Total WIN_CERTIFICATE length |
| `certificate_revision()` | `uint16_t` | WIN_CERTIFICATE revision |
| `certificate_type()` | `uint16_t` | WIN_CERTIFICATE type |
| `pkcs7_signed_data()` | `std::span<const uint8_t>` | Raw PKCS#7 signedData blob |
| `is_pkcs7()` | `bool` | True if certificate type is PKCS#7 |
| `pkcs7_offset()` | `uint32_t` | File offset of PKCS#7 data |
| `pkcs7_size()` | `uint32_t` | Size of PKCS#7 data |

**Example:**
```cpp
#include <nocturne/stream_reader.h>
#include <nocturne/pe_parser.h>
#include <nocturne/authenticode.h>

nocturne::StreamReader reader("signed.exe");
nocturne::PeParser parser(reader);
nocturne::Authenticode auth(reader, parser);

if (auth.has_signature() && auth.is_pkcs7()) {
    auto pkcs7 = auth.pkcs7_signed_data();
    // Process PKCS#7 signed data...
}
```

---

## SimdMatcher

**Header:** `nocturne/simd_matcher.h`

SIMD-accelerated byte pattern matcher with automatic runtime feature detection and scalar fallback.

Supports SSE2 (16-byte) and AVX2 (32-byte) vectorized search paths, detected at startup via CPUID.

### Static Methods

| Method | Returns | Description |
|--------|---------|-------------|
| `find_pattern(haystack, needle)` | `std::optional<std::size_t>` | Find first occurrence; `nullopt` if not found |
| `find_all_patterns(haystack, patterns)` | `std::vector<pair<size_t, size_t>>` | Find all occurrences of any pattern; returns `(offset, pattern_index)` pairs sorted by offset |

**Example:**
```cpp
#include <nocturne/simd_matcher.h>

std::vector<uint8_t> needle = {0xDE, 0xAD, 0xBE, 0xEF};
auto pos = nocturne::SimdMatcher::find_pattern(file_span, needle);
if (pos) {
    std::cout << "Found at offset " << *pos << "\n";
}
```

---

## YaraEngine

**Header:** `nocturne/yara_engine.h`

Parses and evaluates YARA rules against in-memory buffers. Uses SIMD-accelerated matching internally.

### Supported Rule Syntax

```yara
rule rule_name {
    meta:
        author = "Researcher"
        description = "Detects X"
    strings:
        $s1 = "literal string"
        $s2 = "case insensitive" nocase
        $hex1 = { AA BB CC DD }
        $hex2 = { DE AD }
    condition:
        any of them
}
```

**Condition keywords:** `any of them`, `all of them`, `none of them`, `true`, `$var`, `$v1 and $v2`, `$v1 or $v2`, `N of them`, `filesize > N`

### Enums

**`StringModifier`** — `None`, `NoCase` (case-insensitive), `Wide` (UTF-16 LE), `Ascii`, `Xor` (XOR obfuscation)

**`ConditionOp`** — `True`, `AllOf`, `AnyOf`, `NoneOf`, `StringAt`, `And`, `Or`

### Structs

**`YaraString`** — Compiled string pattern with name, raw bytes, modifiers, and hex flag.

**`CompiledRule`** — Parsed rule with name, metadata, strings, and compiled condition.

**`ScanResult`** (YaraEngine) — Match result with rule name, metadata, matched string offsets, and file size.

**`StringMatch`** — Individual string match with name and byte offset.

### Class: `YaraEngine`

```cpp
bool parse(std::string_view text);
std::vector<ScanResult> scan(std::span<const uint8_t> buffer) const;
std::optional<ScanResult> scan_rule(std::span<const uint8_t> buffer, std::string_view rule_name) const;
```

| Method | Returns | Description |
|--------|---------|-------------|
| `parse(text)` | `bool` | Parse YARA rule text; false on error |
| `scan(buffer)` | `std::vector<ScanResult>` | Scan buffer against all compiled rules |
| `scan_rule(buffer, name)` | `std::optional<ScanResult>` | Scan against a specific rule by name |
| `rule_count()` | `std::size_t` | Number of compiled rules |
| `has_rules()` | `bool` | Whether any rules are loaded |
| `error()` | `const std::string&` | Last parse error message |
| `rules()` | `const std::vector<CompiledRule>&` | All compiled rules (read-only) |

**Example:**
```cpp
#include <nocturne/yara_engine.h>

nocturne::YaraEngine engine;
engine.parse(R"(
    rule detect_malware {
        strings:
            $s1 = "malicious_code"
            $hex1 = { 4D 5A 90 00 }
        condition:
            any of them
    }
)");

auto results = engine.scan(file_span);
for (const auto& r : results) {
    std::cout << "Matched: " << r.rule_name << "\n";
}
```

---

## DirCrawler

**Header:** `nocturne/dir_crawler.h`

Concurrent directory crawler with a fixed-size thread pool.

### Class: `DirCrawler`

```cpp
explicit DirCrawler(unsigned int thread_count = 0);
```

If `thread_count` is 0, uses `std::thread::hardware_concurrency()`.

| Method | Returns | Description |
|--------|---------|-------------|
| `crawl(root, callback, extensions)` | `void` | Crawl directory tree and invoke callback for each file |

| Parameter | Description |
|-----------|-------------|
| `root` | Root directory path |
| `callback` | `std::function<void(const std::filesystem::path&)>` called per file |
| `extensions` | Optional filter — only visit files matching these extensions (e.g. `{".exe", ".dll"}`) |

**Example:**
```cpp
#include <nocturne/dir_crawler.h>
#include <atomic>

nocturne::DirCrawler crawler(4);
std::atomic_size_t count{0};

crawler.crawl("/path/to/scan", [&](const std::filesystem::path& p) {
    ++count;
    // scan file...
}, {".exe", ".dll"});
```

---

## ArchiveExtractor

**Header:** `nocturne/archive.h`

Extract files from ZIP archives with optional recursive unwrapping (archive-in-archive detection). Supports stream extraction without temp files.

### Enums

**`ArchiveFormat`** — `Unknown`, `Zip`, `SevenZip`

### Structs

**`ArchiveEntry`** — Entry metadata: `path`, `uncompressed_size`, `compressed_size`, `compression_method`, `is_directory`.

### Class: `ArchiveExtractor`

```cpp
explicit ArchiveExtractor(std::span<const uint8_t> data);
explicit ArchiveExtractor(std::string_view filename);
```

| Method | Returns | Description |
|--------|---------|-------------|
| `format()` | `ArchiveFormat` | Detected archive format |
| `list_entries()` | `std::vector<ArchiveEntry>` | List all entries without extracting |
| `extract(callback, max_depth)` | `std::size_t` | Extract all entries, invoking callback per entry |
| `extract_entry(path)` | `std::optional<std::vector<uint8_t>>` | Extract a single entry by path |
| `is_archive(data)` | `bool` | Static: check if data looks like a supported archive |
| `detect_format(data)` | `ArchiveFormat` | Static: detect format from magic bytes |

The `extract()` callback receives `(const ArchiveEntry&, std::span<const uint8_t>)` and returns `bool` — return `false` to stop extraction early.

**Example:**
```cpp
#include <nocturne/archive.h>

nocturne::ArchiveExtractor ext(data_span);
auto entries = ext.list_entries();

ext.extract([](const nocturne::ArchiveEntry& e, std::span<const uint8_t> data) {
    std::cout << e.path << " (" << e.uncompressed_size << " bytes)\n";
    return true;  // continue
}, 3);  // max_depth = 3 for nested archives
```

---

## RcuSwap / EpochManager

**Header:** `nocturne/rcu_swap.h`

Lock-free atomic pointer swap with epoch-based reclamation (EBR) for safe concurrent reads during database hot-swap.

### Class: `EpochManager`

Manages deferred deletions and reader epochs. Supports up to 128 concurrent readers.

| Method | Returns | Description |
|--------|---------|-------------|
| `defer<T>(ptr)` | `void` | Defer deletion of `ptr` until safe |
| `defer<T>(ptr, deleter)` | `void` | Defer with custom deleter |
| `try_advance()` | `void` | Advance global epoch and reclaim old objects |

### Class: `EpochGuard`

RAII guard that pins the calling thread to the current epoch. While alive, deferred deletions from the current and previous epoch are not reclaimed.

```cpp
EpochGuard guard(epoch_manager);
// Safe to read data pointed to by RcuSwap
```

### Template: `RcuSwap<T>`

```cpp
RcuSwap(T* initial = nullptr);
```

| Method | Returns | Description |
|--------|---------|-------------|
| `load()` | `T*` | Atomically load the current pointer |
| `store(new_ptr)` | `void` | Atomically replace; old pointer deferred |
| `exchange(new_ptr)` | `T*` | Replace and return old pointer (caller owns it) |
| `compare_exchange_strong(expected, new_ptr)` | `bool` | CAS operation |
| `epoch_manager()` | `EpochManager&` | Access the shared epoch manager |

**Example:**
```cpp
#include <nocturne/rcu_swap.h>

nocturne::RcuSwap<std::vector<int>> db(new std::vector<int>{1, 2, 3});

// Writer thread
db.store(new std::vector<int>{4, 5, 6});

// Reader thread (inside EpochGuard scope)
nocturne::EpochGuard guard(db.epoch_manager());
auto* current = db.load();
if (current) {
    // Use *current safely — won't be deleted while guard is alive
}
```

---

## ScanResultWriter

**Header:** `nocturne/scan_result.h`

Thread-safe multi-format scan result output. Accumulates results and writes them in TEXT, JSON, or CSV format.

### Enums

**`OutputFormat`** — `TEXT` (human-readable), `JSON`, `CSV`

### Structs

**`ScanResult`** — Single result: `file_path`, `status` ("clean"/"infected"/"unknown"/"error"), `hash`, `signature`.

**`ScanSummary`** — Statistics: `total`, `clean`, `infected`, `unknown`, `errors`.

### Class: `ScanResultWriter`

```cpp
explicit ScanResultWriter(OutputFormat format = OutputFormat::TEXT);
```

| Method | Returns | Description |
|--------|---------|-------------|
| `begin()` | `void` | Write format-specific headers; call before `add_result()` |
| `add_result(result)` | `void` | Thread-safe: add a scan result |
| `end()` | `void` | Write footer and summary |
| `summary()` | `const ScanSummary&` | Current statistics |
| `format()` | `OutputFormat` | Current output format |

**Example:**
```cpp
#include <nocturne/scan_result.h>

nocturne::ScanResultWriter writer(nocturne::OutputFormat::JSON);
writer.begin();

// From multiple scanner threads:
writer.add_result({"/path/file.exe", "infected", "abc123...", "Trojan.Generic"});
writer.add_result({"/path/file.dll", "clean", "def456...", ""});

writer.end();
// Outputs JSON array with summary
```

---

## TuiMonitor

**Header:** `nocturne/tui_monitor.h`

ANSI-based terminal progress display showing a progress bar, file count, current file, elapsed time, and scan speed (files/sec).

### Class: `TuiMonitor`

| Method | Returns | Description |
|--------|---------|-------------|
| `start(estimated_total)` | `void` | Begin monitoring (pass 0 if total unknown) |
| `update(current_count, current_file)` | `void` | Update progress |
| `finish()` | `void` | Print final summary line |
| `file_count()` | `std::size_t` | Total files processed so far |
| `is_finished()` | `bool` | Whether `finish()` has been called |

**Example:**
```cpp
#include <nocturne/tui_monitor.h>

nocturne::TuiMonitor monitor;
monitor.start(10000);

for (auto& file : files) {
    scan(file);
    monitor.update(count++, file.string());
}

monitor.finish();
```

---

## Logger

**Header:** `nocturne/logger.h`

Thread-safe structured logging with configurable levels. Output format: `[TIMESTAMP] LEVEL [component] message`

### Enums

**`LogLevel`** — `TRACE`, `DEBUG`, `INFO`, `WARN`, `ERROR`, `FATAL`

### Class: `Logger`

Singleton instance accessed via `Logger::instance()`.

| Method | Returns | Description |
|--------|---------|-------------|
| `set_level(level)` | `void` | Set minimum log level |
| `get_level()` | `LogLevel` | Get current minimum log level |
| `log(level, component, message)` | `void` | Log a message |
| `logf(level, component, fmt, ...)` | `void` | Log with printf-style formatting |

### Convenience Macros

| Macro | Level |
|-------|-------|
| `NOC_TRACE(component, msg)` | TRACE |
| `NOC_DEBUG(component, msg)` | DEBUG |
| `NOC_INFO(component, msg)` | INFO |
| `NOC_WARN(component, msg)` | WARN |
| `NOC_ERROR(component, msg)` | ERROR |
| `NOC_FATAL(component, msg)` | FATAL |

Formatted variants append `_F`: `NOC_INFO_F("scanner", "Scanned %zu files", count)`

**Example:**
```cpp
#include <nocturne/logger.h>

nocturne::Logger::instance().set_level(nocturne::LogLevel::DEBUG);
NOC_INFO("main", "Engine started");
NOC_WARN_F("scanner", "File too large: %zu bytes", file_size);
```

---

## Version

**Header:** `nocturne/version.h`

Build-time version macros.

| Macro | Current Value |
|-------|---------------|
| `NOCTURNE_VERSION_MAJOR` | `0` |
| `NOCTURNE_VERSION_MINOR` | `1` |
| `NOCTURNE_VERSION_PATCH` | `0` |
