// tests/test_pe_parser.cpp
//
// Integration tests for PeParser — builds a minimal PE32 and PE32+ binary
// in memory, writes them to temp files, and verifies that the parser
// correctly extracts all header fields.
// ---------------------------------------------------------------------------
#include <gtest/gtest.h>
#include "nocturne/pe_parser.h"
#include "nocturne/stream_reader.h"

#include <cstring>
#include <fstream>
#include <vector>

using nocturne::PeParser;
using nocturne::StreamReader;

// ---------------------------------------------------------------------------
// Helpers — build minimal PE images
// ---------------------------------------------------------------------------

/// Write a byte buffer to a temp file and return the path.
static std::string write_temp(const std::vector<uint8_t>& buf) {
    char path[] = "/tmp/nightfall_pe_XXXXXX";
    int fd = mkstemp(path);
    EXPECT_NE(fd, -1);
    ::write(fd, buf.data(), buf.size());
    ::close(fd);
    return std::string(path);
}

/// Build a minimal valid PE32 (i386) file with one .text section.
static std::vector<uint8_t> build_pe32() {
    using namespace nocturne;

    std::vector<uint8_t> buf(512, 0);  // 512 bytes is enough for minimal PE

    // ---- DOS header (64 bytes) ----
    auto* dos = reinterpret_cast<PeDosHeader*>(buf.data());
    dos->e_magic = kPeDosMagic;        // "MZ"
    dos->e_lfanew = 64;                // PE header starts at offset 64

    // ---- PE signature (4 bytes at offset 64) ----
    std::memcpy(buf.data() + 64, &kPeSignature, 4);

    // ---- COFF header (20 bytes at offset 68) ----
    auto* coff = reinterpret_cast<PeCoffHeader*>(buf.data() + 68);
    coff->machine = kPeMachineI386;
    coff->number_of_sections = 1;
    coff->size_of_optional_header = PeOptionalHeaderPE32::kBaseSize + 16; // base + 2 data dirs
    coff->characteristics = 0x0102;  // executable, no relocations

    // ---- Optional header (PE32) ----
    auto* opt = reinterpret_cast<PeOptionalHeaderPE32*>(buf.data() + 88);
    opt->magic = kPeOptMagicPE32;
    opt->major_linker_version = 1;
    opt->minor_linker_version = 0;
    opt->address_of_entry_point = 0x1000;
    opt->base_of_code = 0x1000;
    opt->image_base = 0x00400000;
    opt->section_alignment = 0x1000;
    opt->file_alignment = 0x0200;
    opt->size_of_image = 0x3000;
    opt->size_of_headers = 0x0200;
    opt->subsystem = 3;  // WindowsCui
    opt->number_of_rva_and_sizes = 2;

    // ---- Section header (40 bytes at offset 88 + optional header size) ----
    std::size_t section_offset = 88 + PeOptionalHeaderPE32::kBaseSize + 16;
    auto* sec = reinterpret_cast<PeSectionHeader*>(buf.data() + section_offset);
    std::memcpy(sec->name.data(), ".text", 5);
    sec->virtual_size = 0x100;
    sec->virtual_address = 0x1000;
    sec->size_of_raw_data = 0x0200;
    sec->pointer_to_raw_data = 0x0200;
    sec->characteristics = PeSectionHeader::kCntCode | PeSectionHeader::kMemExecute | PeSectionHeader::kMemRead;

    return buf;
}

/// Build a minimal valid PE32+ (AMD64) file with one .text section.
static std::vector<uint8_t> build_pe32plus() {
    using namespace nocturne;

    std::vector<uint8_t> buf(512, 0);

    // ---- DOS header ----
    auto* dos = reinterpret_cast<PeDosHeader*>(buf.data());
    dos->e_magic = kPeDosMagic;
    dos->e_lfanew = 64;

    // ---- PE signature ----
    std::memcpy(buf.data() + 64, &kPeSignature, 4);

    // ---- COFF header ----
    auto* coff = reinterpret_cast<PeCoffHeader*>(buf.data() + 68);
    coff->machine = kPeMachineAmd64;
    coff->number_of_sections = 1;
    coff->size_of_optional_header = PeOptionalHeaderPE32Plus::kBaseSize + 16;
    coff->characteristics = 0x0022;  // large address aware, executable

    // ---- Optional header (PE32+) ----
    auto* opt = reinterpret_cast<PeOptionalHeaderPE32Plus*>(buf.data() + 88);
    opt->magic = kPeOptMagicPE32Plus;
    opt->major_linker_version = 1;
    opt->minor_linker_version = 0;
    opt->address_of_entry_point = 0x1000;
    opt->base_of_code = 0x1000;
    opt->image_base = 0x0000000140000000ULL;
    opt->section_alignment = 0x1000;
    opt->file_alignment = 0x0200;
    opt->size_of_image = 0x3000;
    opt->size_of_headers = 0x0200;
    opt->subsystem = 3;  // WindowsCui
    opt->number_of_rva_and_sizes = 2;

    // ---- Section header ----
    std::size_t section_offset = 88 + PeOptionalHeaderPE32Plus::kBaseSize + 16;
    auto* sec = reinterpret_cast<PeSectionHeader*>(buf.data() + section_offset);
    std::memcpy(sec->name.data(), ".text", 5);
    sec->virtual_size = 0x100;
    sec->virtual_address = 0x1000;
    sec->size_of_raw_data = 0x0200;
    sec->pointer_to_raw_data = 0x0200;
    sec->characteristics = PeSectionHeader::kCntCode | PeSectionHeader::kMemExecute | PeSectionHeader::kMemRead;

    return buf;
}

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

TEST(PeParser, InvalidFile) {
    // Random garbage — not a PE file
    std::vector<uint8_t> garbage(256, 0x42);
    std::string path = write_temp(garbage);

    StreamReader reader(path.c_str());
    PeParser parser;
    EXPECT_FALSE(parser.parse(reader));
    EXPECT_FALSE(parser.is_valid());

    ::unlink(path.c_str());
}

TEST(PeParser, NoMzMagic) {
    std::vector<uint8_t> buf(256, 0);
    buf[0] = 'E'; buf[1] = 'L';  // "EL" — not "MZ"
    std::string path = write_temp(buf);

    StreamReader reader(path.c_str());
    PeParser parser;
    EXPECT_FALSE(parser.parse(reader));

    ::unlink(path.c_str());
}

TEST(PeParser, ParsePe32) {
    auto pe = build_pe32();
    std::string path = write_temp(pe);

    StreamReader reader(path.c_str());
    PeParser parser;
    ASSERT_TRUE(parser.parse(reader));
    EXPECT_TRUE(parser.is_valid());

    EXPECT_EQ(parser.format(), nocturne::PeFormat::PE32);
    EXPECT_FALSE(parser.is_pe32plus());
    EXPECT_EQ(parser.machine(), nocturne::kPeMachineI386);
    EXPECT_EQ(parser.number_of_sections(), 1);
    EXPECT_EQ(parser.entry_point(), 0x1000u);
    EXPECT_EQ(parser.image_base(), 0x00400000u);
    EXPECT_EQ(parser.section_alignment(), 0x1000u);
    EXPECT_EQ(parser.file_alignment(), 0x0200u);
    EXPECT_EQ(parser.size_of_image(), 0x3000u);

    // Section
    auto secs = parser.sections();
    ASSERT_EQ(secs.size(), 1u);
    EXPECT_EQ(secs[0].virtual_address, 0x1000u);

    // find_section
    auto* sec = parser.find_section(".text");
    ASSERT_NE(sec, nullptr);
    EXPECT_EQ(sec->virtual_address, 0x1000u);

    // Non-existent section
    EXPECT_EQ(parser.find_section(".data"), nullptr);

    ::unlink(path.c_str());
}

TEST(PeParser, ParsePe32Plus) {
    auto pe = build_pe32plus();
    std::string path = write_temp(pe);

    StreamReader reader(path.c_str());
    PeParser parser;
    ASSERT_TRUE(parser.parse(reader));
    EXPECT_TRUE(parser.is_valid());

    EXPECT_EQ(parser.format(), nocturne::PeFormat::PE32Plus);
    EXPECT_TRUE(parser.is_pe32plus());
    EXPECT_EQ(parser.machine(), nocturne::kPeMachineAmd64);
    EXPECT_EQ(parser.number_of_sections(), 1);
    EXPECT_EQ(parser.entry_point(), 0x1000u);
    EXPECT_EQ(parser.image_base(), 0x0000000140000000ULL);

    auto* sec = parser.find_section(".text");
    ASSERT_NE(sec, nullptr);

    ::unlink(path.c_str());
}

TEST(PeParser, ConstructFromReader) {
    auto pe = build_pe32();
    std::string path = write_temp(pe);

    StreamReader reader(path.c_str());
    PeParser parser(reader);  // constructor calls parse()
    EXPECT_TRUE(parser.is_valid());
    EXPECT_EQ(parser.format(), nocturne::PeFormat::PE32);

    ::unlink(path.c_str());
}

TEST(PeParser, ConstructFromReaderThrowsOnInvalid) {
    std::vector<uint8_t> garbage(128, 0x00);
    std::string path = write_temp(garbage);

    StreamReader reader(path.c_str());
    EXPECT_THROW(PeParser(reader), std::runtime_error);

    ::unlink(path.c_str());
}
