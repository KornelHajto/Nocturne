// tests/test_simd_matcher.cpp
//
// Integration tests for SimdMatcher — verifies pattern search correctness,
// boundary conditions, and multi-pattern search.
// ---------------------------------------------------------------------------
#include <gtest/gtest.h>
#include "nocturne/simd_matcher.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

using nocturne::SimdMatcher;

// ---------------------------------------------------------------------------
// Helper
// ---------------------------------------------------------------------------
static std::span<const uint8_t> to_span(const std::string& s) {
    return {reinterpret_cast<const uint8_t*>(s.data()), s.size()};
}

// ---------------------------------------------------------------------------
// Single-pattern search
// ---------------------------------------------------------------------------

TEST(SimdMatcher, FindPatternAtStart) {
    std::string haystack = "HELLOworld";
    std::string needle = "HELLO";
    auto result = SimdMatcher::find_pattern(to_span(haystack), to_span(needle));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 0u);
}

TEST(SimdMatcher, FindPatternAtEnd) {
    std::string haystack = "abcdefXYZ";
    std::string needle = "XYZ";
    auto result = SimdMatcher::find_pattern(to_span(haystack), to_span(needle));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 6u);
}

TEST(SimdMatcher, FindPatternInMiddle) {
    std::string haystack = "aaaBBBccc";
    std::string needle = "BBB";
    auto result = SimdMatcher::find_pattern(to_span(haystack), to_span(needle));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 3u);
}

TEST(SimdMatcher, FindPatternNotPresent) {
    std::string haystack = "abcdefghij";
    std::string needle = "XYZ";
    auto result = SimdMatcher::find_pattern(to_span(haystack), to_span(needle));
    EXPECT_FALSE(result.has_value());
}

TEST(SimdMatcher, NeedleLongerThanHaystack) {
    std::string haystack = "ab";
    std::string needle = "abcdefgh";
    auto result = SimdMatcher::find_pattern(to_span(haystack), to_span(needle));
    EXPECT_FALSE(result.has_value());
}

TEST(SimdMatcher, NeedleEqualsHaystack) {
    std::string haystack = "exact";
    std::string needle = "exact";
    auto result = SimdMatcher::find_pattern(to_span(haystack), to_span(needle));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 0u);
}

TEST(SimdMatcher, SingleByteNeedle) {
    std::string haystack = "abcdef";
    std::string needle = "d";
    auto result = SimdMatcher::find_pattern(to_span(haystack), to_span(needle));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 3u);
}

TEST(SimdMatcher, EmptyHaystack) {
    std::string haystack;
    std::string needle = "abc";
    auto result = SimdMatcher::find_pattern(to_span(haystack), to_span(needle));
    EXPECT_FALSE(result.has_value());
}

TEST(SimdMatcher, EmptyNeedle) {
    std::string haystack = "abcdef";
    std::string needle;
    // An empty needle is either undefined or returns 0; just ensure no crash
    auto result = SimdMatcher::find_pattern(to_span(haystack), to_span(needle));
    // Accept either result — the point is no crash
    (void)result;
}

// ---------------------------------------------------------------------------
// Binary / byte-level search (exercises SIMD paths for non-ASCII data)
// ---------------------------------------------------------------------------

TEST(SimdMatcher, BinaryPattern) {
    uint8_t haystack[] = {0x00, 0x01, 0x02, 0xDE, 0xAD, 0xBE, 0xEF, 0x03, 0x04};
    uint8_t needle[] = {0xDE, 0xAD, 0xBE, 0xEF};
    auto result = SimdMatcher::find_pattern(
        {haystack, sizeof(haystack)}, {needle, sizeof(needle)});
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 3u);
}

TEST(SimdMatcher, MultipleOccurrencesFindsFirst) {
    std::string haystack = "ABABAB";
    std::string needle = "AB";
    auto result = SimdMatcher::find_pattern(to_span(haystack), to_span(needle));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 0u);  // first occurrence
}

// ---------------------------------------------------------------------------
// Large-buffer tests (exercises vectorised loops)
// ---------------------------------------------------------------------------

TEST(SimdMatcher, LargeBufferSearch) {
    // 1 KB buffer filled with 'A', with "NEEDLE" at offset 900
    std::vector<uint8_t> buf(1024, 'A');
    std::string needle_s = "NEEDLE";
    std::copy(needle_s.begin(), needle_s.end(), buf.begin() + 900);

    auto result = SimdMatcher::find_pattern(
        buf, {reinterpret_cast<const uint8_t*>(needle_s.data()), needle_s.size()});
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(*result, 900u);
}

TEST(SimdMatcher, LargeBufferNotFound) {
    std::vector<uint8_t> buf(4096, 0x55);
    uint8_t needle[] = {0xFF, 0xFE, 0xFD};
    auto result = SimdMatcher::find_pattern(buf, {needle, sizeof(needle)});
    EXPECT_FALSE(result.has_value());
}

// ---------------------------------------------------------------------------
// find_all_patterns
// ---------------------------------------------------------------------------

TEST(SimdMatcher, FindAllPatternsSingle) {
    std::string haystack = "the quick brown fox";
    std::string p1 = "fox";
    std::vector<std::span<const uint8_t>> patterns = {to_span(p1)};
    auto results = SimdMatcher::find_all_patterns(to_span(haystack), patterns);

    ASSERT_EQ(results.size(), 1u);
    EXPECT_EQ(results[0].first, 16u);   // offset
    EXPECT_EQ(results[0].second, 0u);   // pattern index
}

TEST(SimdMatcher, FindAllPatternsMultiple) {
    std::string haystack = "aaaBBBaaaCCCaaa";
    std::string p1 = "BBB";
    std::string p2 = "CCC";
    std::vector<std::span<const uint8_t>> patterns = {to_span(p1), to_span(p2)};
    auto results = SimdMatcher::find_all_patterns(to_span(haystack), patterns);

    ASSERT_EQ(results.size(), 2u);
    // Results should be sorted by offset
    EXPECT_EQ(results[0].first, 3u);
    EXPECT_EQ(results[0].second, 0u);  // "BBB" was pattern 0
    EXPECT_EQ(results[1].first, 9u);
    EXPECT_EQ(results[1].second, 1u);  // "CCC" was pattern 1
}

TEST(SimdMatcher, FindAllPatternsNone) {
    std::string haystack = "hello";
    std::string p1 = "XYZ";
    std::string p2 = "QRS";
    std::vector<std::span<const uint8_t>> patterns = {to_span(p1), to_span(p2)};
    auto results = SimdMatcher::find_all_patterns(to_span(haystack), patterns);
    EXPECT_TRUE(results.empty());
}

TEST(SimdMatcher, FindAllPatternsOverlap) {
    std::string haystack = "ABABC";
    std::string p1 = "AB";
    std::string p2 = "ABC";
    std::vector<std::span<const uint8_t>> patterns = {to_span(p1), to_span(p2)};
    auto results = SimdMatcher::find_all_patterns(to_span(haystack), patterns);

    // Should find "AB" at 0 and 2, and "ABC" at 2
    EXPECT_GE(results.size(), 2u);
    EXPECT_EQ(results[0].first, 0u);
    EXPECT_EQ(results[0].second, 0u);  // "AB"
}
