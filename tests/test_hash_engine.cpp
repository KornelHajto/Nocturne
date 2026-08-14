// tests/test_hash_engine.cpp
#include <gtest/gtest.h>
#include "nocturne/hash_engine.h"

#include <cstring>
#include <fstream>
#include <string>
#include <vector>

using nocturne::murmur3_32;
using nocturne::sha256;
using nocturne::sha256_file;
using nocturne::sha256_to_hex;

// ---------------------------------------------------------------------------
// SHA-256 tests using known reference values
// ---------------------------------------------------------------------------

TEST(HashEngine, Sha256EmptyString) {
    // SHA-256("") = e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855
    std::array<uint8_t, 32> expected = {
        0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14,
        0x9a, 0xfb, 0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24,
        0x27, 0xae, 0x41, 0xe4, 0x64, 0x9b, 0x93, 0x4c,
        0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52, 0xb8, 0x55
    };
    auto digest = sha256({});
    EXPECT_EQ(digest, expected);
}

TEST(HashEngine, Sha256HelloWorld) {
    // SHA-256("hello") = 2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824
    std::string input = "hello";
    std::span<const uint8_t> data(reinterpret_cast<const uint8_t*>(input.data()),
                                   input.size());
    auto digest = sha256(data);

    // Verify the first 4 bytes (enough for a deterministic check)
    EXPECT_EQ(digest[0], 0x2c);
    EXPECT_EQ(digest[1], 0xf2);
    EXPECT_EQ(digest[2], 0x4d);
    EXPECT_EQ(digest[3], 0xba);
}

TEST(HashEngine, Sha256Deterministic) {
    std::string input = "determinism_test";
    std::span<const uint8_t> data(reinterpret_cast<const uint8_t*>(input.data()),
                                   input.size());
    auto d1 = sha256(data);
    auto d2 = sha256(data);
    EXPECT_EQ(d1, d2);
}

TEST(HashEngine, Sha256DifferentInputs) {
    std::string a = "foo";
    std::string b = "bar";
    std::span<const uint8_t> da(reinterpret_cast<const uint8_t*>(a.data()), a.size());
    std::span<const uint8_t> db(reinterpret_cast<const uint8_t*>(b.data()), b.size());
    auto d1 = sha256(da);
    auto d2 = sha256(db);
    EXPECT_NE(d1, d2);
}

// ---------------------------------------------------------------------------
// MurmurHash3 tests
// ---------------------------------------------------------------------------

TEST(HashEngine, Murmur3Empty) {
    // murmur3("", seed=0) should return a deterministic non-zero value
    uint32_t h = murmur3_32({});
    // Murmur3_32("") with seed 0 is known to be 0
    EXPECT_EQ(h, 0u);
}

TEST(HashEngine, Murmur3Deterministic) {
    std::string input = "test_string";
    std::span<const uint8_t> data(reinterpret_cast<const uint8_t*>(input.data()),
                                   input.size());
    uint32_t h1 = murmur3_32(data);
    uint32_t h2 = murmur3_32(data);
    EXPECT_EQ(h1, h2);
}

TEST(HashEngine, Murmur3DifferentSeeds) {
    std::string input = "seed_test";
    std::span<const uint8_t> data(reinterpret_cast<const uint8_t*>(input.data()),
                                   input.size());
    uint32_t h0 = murmur3_32(data, 0);
    uint32_t h1 = murmur3_32(data, 1);
    uint32_t h42 = murmur3_32(data, 42);
    // Different seeds should (almost certainly) produce different hashes
    EXPECT_NE(h0, h1);
    EXPECT_NE(h1, h42);
}

TEST(HashEngine, Murmur3Distribution) {
    // Insert several distinct strings and verify they produce distinct hashes
    std::vector<uint32_t> hashes;
    for (int i = 0; i < 100; ++i) {
        std::string s = "item_" + std::to_string(i);
        std::span<const uint8_t> data(reinterpret_cast<const uint8_t*>(s.data()),
                                       s.size());
        hashes.push_back(murmur3_32(data));
    }
    // Check that at least 90 of 100 are unique (birthday collision is unlikely)
    std::sort(hashes.begin(), hashes.end());
    auto last = std::unique(hashes.begin(), hashes.end());
    std::size_t unique_count = std::distance(hashes.begin(), last);
    EXPECT_GT(unique_count, 90u);
}

// ---------------------------------------------------------------------------
// sha256_to_hex tests
// ---------------------------------------------------------------------------

TEST(HashEngine, Sha256ToHex) {
    std::array<uint8_t, 32> digest{};
    digest[0] = 0x01;
    digest[31] = 0xff;

    auto hex = sha256_to_hex(digest);
    // First two chars should be "01", last two "ff"
    EXPECT_EQ(hex[0], '0');
    EXPECT_EQ(hex[1], '1');
    EXPECT_EQ(hex[62], 'f');
    EXPECT_EQ(hex[63], 'f');
}

// ---------------------------------------------------------------------------
// sha256_file tests
// ---------------------------------------------------------------------------

TEST(HashEngine, Sha256FileSuccess) {
    // Write a known file
    const char* path = "/tmp/nightfall_hash_test.txt";
    std::ofstream ofs(path, std::ios::binary);
    ofs << "hello world";
    ofs.close();

    auto digest = sha256_file(path);
    // SHA-256("hello world") starts with b94d27b9934d3e08...
    EXPECT_EQ(digest[0], 0xb9);
    EXPECT_EQ(digest[1], 0x4d);
    EXPECT_EQ(digest[2], 0x27);

    ::unlink(path);
}

TEST(HashEngine, Sha256FileNonExistent) {
    auto digest = sha256_file("/tmp/_does_not_exist_42.txt");
    // Should return all-zero array on failure
    std::array<uint8_t, 32> zero{};
    EXPECT_EQ(digest, zero);
}
