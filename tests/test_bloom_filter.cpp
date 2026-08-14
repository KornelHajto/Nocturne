// tests/test_bloom_filter.cpp
//
// Integration tests for BloomFilter — verifies insert, false-positive
// rate, and clear semantics.
// ---------------------------------------------------------------------------
#include <gtest/gtest.h>
#include "nocturne/bloom_filter.h"

#include <cmath>
#include <string>
#include <vector>

using nocturne::BloomFilter;

// ---------------------------------------------------------------------------
// Helper: convert a std::string to span<const uint8_t>
// ---------------------------------------------------------------------------
static std::span<const uint8_t> to_span(const std::string& s) {
    return {reinterpret_cast<const uint8_t*>(s.data()), s.size()};
}

// ---------------------------------------------------------------------------
// Basic tests
// ---------------------------------------------------------------------------

TEST(BloomFilter, ConstructorSetsBitCount) {
    BloomFilter bf(1024, 4);
    EXPECT_EQ(bf.bit_count(), 1024u * 8);
    EXPECT_EQ(bf.num_hashes(), 4u);
}

TEST(BloomFilter, InsertAndQuery) {
    BloomFilter bf(4096, 4);
    std::string key = "hello";
    bf.insert(to_span(key));
    EXPECT_TRUE(bf.might_contain(to_span(key)));
}

TEST(BloomFilter, NotPresentReturnsFalse) {
    BloomFilter bf(4096, 4);
    // Empty filter — nothing should be found
    std::string key = "missing";
    EXPECT_FALSE(bf.might_contain(to_span(key)));
}

TEST(BloomFilter, MultipleInserts) {
    BloomFilter bf(8192, 5);
    std::vector<std::string> items = {"alpha", "bravo", "charlie", "delta", "echo"};
    for (auto& s : items) {
        bf.insert(to_span(s));
    }
    for (auto& s : items) {
        EXPECT_TRUE(bf.might_contain(to_span(s)));
    }
}

TEST(BloomFilter, ClearRemovesAll) {
    BloomFilter bf(4096, 4);
    std::string key = "to_be_cleared";
    bf.insert(to_span(key));
    EXPECT_TRUE(bf.might_contain(to_span(key)));

    bf.clear();
    EXPECT_FALSE(bf.might_contain(to_span(key)));
}

TEST(BloomFilter, ClearResetsBitCount) {
    BloomFilter bf(4096, 4);
    bf.insert(to_span(std::string("something")));
    bf.clear();
    // Bit count should remain unchanged after clear
    EXPECT_EQ(bf.bit_count(), 4096u * 8);
}

// ---------------------------------------------------------------------------
// False-positive rate tests
// ---------------------------------------------------------------------------

TEST(BloomFilter, FalsePositiveRate) {
    // With 100k bits and 7 hashes, the theoretical FP rate for 1000 items
    // is ~0.02%. We insert 1000 items and query 1000 absent keys.
    // Expect fewer than ~50 false positives (generous margin).
    const std::size_t bits = 100'000;
    const std::uint32_t k = 7;
    const int inserted = 1000;
    const int queried = 1000;

    BloomFilter bf(bits, k);

    for (int i = 0; i < inserted; ++i) {
        std::string s = "item_" + std::to_string(i);
        bf.insert(to_span(s));
    }

    int false_positives = 0;
    for (int i = inserted; i < inserted + queried; ++i) {
        std::string s = "item_" + std::to_string(i);
        if (bf.might_contain(to_span(s))) {
            ++false_positives;
        }
    }

    // Allow up to 5% false positive rate to keep tests flake-free
    double fp_rate = static_cast<double>(false_positives) / queried;
    EXPECT_LT(fp_rate, 0.05)
        << "False positive rate " << fp_rate << " exceeds 5% threshold";
}

TEST(BloomFilter, TruePositivesAfterHeavyInsert) {
    BloomFilter bf(65'536, 6);
    const int N = 5000;
    for (int i = 0; i < N; ++i) {
        std::string s = "heavy_" + std::to_string(i);
        bf.insert(to_span(s));
    }
    // Every inserted item must be reported
    for (int i = 0; i < N; ++i) {
        std::string s = "heavy_" + std::to_string(i);
        EXPECT_TRUE(bf.might_contain(to_span(s)))
            << "False negative at index " << i;
    }
}

TEST(BloomFilter, Movable) {
    BloomFilter a(4096, 4);
    a.insert(to_span(std::string("movable_test")));

    BloomFilter b = std::move(a);
    EXPECT_TRUE(b.might_contain(to_span(std::string("movable_test"))));
}

TEST(BloomFilter, EmptyKey) {
    BloomFilter bf(4096, 3);
    bf.insert(std::span<const uint8_t>{});
    EXPECT_TRUE(bf.might_contain(std::span<const uint8_t>{}));
}
