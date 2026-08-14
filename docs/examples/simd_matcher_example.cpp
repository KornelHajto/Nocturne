/// @file simd_matcher_example.cpp
/// @brief Example: SIMD-accelerated pattern matching
///
/// Compile: g++ -std=c++20 -msse2 -mavx2 -I include simd_matcher_example.cpp src/signatures/simd_matcher.cpp -o simd_matcher_example

#include "nocturne/simd_matcher.h"
#include <iostream>
#include <vector>

int main() {
    // Data to search in
    std::vector<uint8_t> haystack = {
        0x48, 0x65, 0x6C, 0x6C, 0x6F,  // "Hello"
        0xDE, 0xAD, 0xBE, 0xEF,        // target pattern
        0x20, 0x57, 0x6F, 0x72, 0x6C, 0x64  // " World"
    };

    // Single pattern search
    std::vector<uint8_t> needle = {0xDE, 0xAD, 0xBE, 0xEF};
    auto offset = nocturne::SimdMatcher::find_pattern(haystack, needle);

    if (offset) {
        std::cout << "Found pattern at offset: " << *offset << std::endl;
    } else {
        std::cout << "Pattern not found" << std::endl;
    }

    // Multi-pattern search
    std::vector<uint8_t> pattern1 = {0x48, 0x65};  // "He"
    std::vector<uint8_t> pattern2 = {0xEF, 0x20};  // not found
    std::vector<std::span<const uint8_t>> patterns = {pattern1, pattern2};

    auto matches = nocturne::SimdMatcher::find_all_patterns(haystack, patterns);
    for (const auto& [offset, idx] : matches) {
        std::cout << "Pattern " << idx << " found at offset " << offset << std::endl;
    }

    return 0;
}
