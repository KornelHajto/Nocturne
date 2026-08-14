// tests/test_stream_reader.cpp
#include <gtest/gtest.h>
#include "nocturne/stream_reader.h"

#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>

using nocturne::StreamReader;

// ---------------------------------------------------------------------------
// Helper: write a small temp file and return its path.
// ---------------------------------------------------------------------------
static std::string write_temp_file(const char* data, std::size_t len,
                                   const char* suffix = ".bin") {
    char path[] = "/tmp/nightfall_stream_XXXXXX";
    int fd = mkstemp(path);
    EXPECT_NE(fd, -1);
    ::write(fd, data, len);
    ::close(fd);
    return std::string(path) + suffix;   // mkstemp already set a unique name
}

TEST(StreamReader, OpenEtcHostname) {
    // /etc/hostname should exist on any Linux system
    StreamReader reader("/etc/hostname");
    EXPECT_GT(reader.size(), 0u);
    EXPECT_NE(reader.data(), nullptr);

    // The mapped region should contain at least one byte
    auto v = reader.view();
    EXPECT_FALSE(v.empty());
}

TEST(StreamReader, ReadBytesFromHostname) {
    StreamReader reader("/etc/hostname");
    std::size_t sz = reader.size();

    // Reading the very first byte should succeed
    uint8_t first = reader.view()[0];
    EXPECT_NE(first, 0xFF);  // just sanity-check a non-magic value

    // Reading at exactly size-1 should succeed for a single byte
    if (sz >= 1) {
        uint8_t last = reader.view()[sz - 1];
        (void)last;  // just verify it doesn't throw
    }
}

TEST(StreamReader, BoundsCheckThrows) {
    StreamReader reader("/etc/hostname");
    std::size_t sz = reader.size();

    // Reading a uint32_t at the very end should throw (not enough room)
    EXPECT_THROW(reader.read<uint32_t>(sz), std::out_of_range);
    EXPECT_THROW(reader.read<uint32_t>(sz - 1), std::out_of_range);

    // Reading a uint64_t at size-4 should also throw
    if (sz >= 4) {
        EXPECT_THROW(reader.read<uint64_t>(sz - 4), std::out_of_range);
    }
}

TEST(StreamReader, ViewSpanMatchesSize) {
    StreamReader reader("/etc/hostname");
    EXPECT_EQ(reader.view().size(), reader.size());
    EXPECT_EQ(reader.data(), reader.view().data());
}

TEST(StreamReader, MoveConstruct) {
    StreamReader a("/etc/hostname");
    std::size_t orig_size = a.size();
    const uint8_t* orig_ptr = a.data();

    StreamReader b(std::move(a));
    EXPECT_EQ(b.size(), orig_size);
    EXPECT_EQ(b.data(), orig_ptr);

    // Moved-from object should be empty
    EXPECT_EQ(a.size(), 0u);
    EXPECT_EQ(a.data(), nullptr);
}

TEST(StreamReader, MoveAssign) {
    StreamReader a("/etc/hostname");
    std::size_t orig_size = a.size();

    StreamReader b("/etc/hostname");  // a second file
    b = std::move(a);

    EXPECT_EQ(b.size(), orig_size);
    EXPECT_EQ(a.size(), 0u);
}

TEST(StreamReader, NonExistentFileThrows) {
    EXPECT_THROW(StreamReader("/tmp/_does_not_exist_42.txt"), std::runtime_error);
}

TEST(StreamReader, ReadTypedValue) {
    // Create a known-content temp file
    uint32_t known = 0xDEADBEEF;
    char path[] = "/tmp/nightfall_typed_XXXXXX";
    int fd = mkstemp(path);
    ASSERT_NE(fd, -1);
    ::write(fd, &known, sizeof(known));
    ::close(fd);

    StreamReader reader(path);
    ASSERT_EQ(reader.size(), sizeof(known));

    uint32_t result = reader.read<uint32_t>(0);
    EXPECT_EQ(result, 0xDEADBEEF);

    ::unlink(path);
}
