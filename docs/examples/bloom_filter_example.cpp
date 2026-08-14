/// @file bloom_filter_example.cpp
/// @brief Example: Probabilistic set membership with BloomFilter
///
/// Compile: g++ -std=c++20 -I include bloom_filter_example.cpp src/db/bloom_filter.cpp -o bloom_filter_example

#include "nocturne/bloom_filter.h"
#include <iostream>
#include <string>
#include <vector>

int main() {
    // Create a bloom filter: 1 MB, 7 hash functions
    nocturne::BloomFilter filter(1024 * 1024, 7);

    // Insert some keys
    std::string malware_hash1 = "abc123def456";
    std::string malware_hash2 = "789012345678";
    std::string clean_hash    = "ffffffffffff";

    filter.insert(std::span<const uint8_t>(
        reinterpret_cast<const uint8_t*>(malware_hash1.data()),
        malware_hash1.size()));
    filter.insert(std::span<const uint8_t>(
        reinterpret_cast<const uint8_t*>(malware_hash2.data()),
        malware_hash2.size()));

    // Query
    auto query = [&](const std::string& key, const std::string& label) {
        bool found = filter.might_contain(std::span<const uint8_t>(
            reinterpret_cast<const uint8_t*>(key.data()), key.size()));
        std::cout << label << ": " << (found ? "POSSIBLY PRESENT" : "DEFINITELY ABSENT") << std::endl;
    };

    query(malware_hash1, "Known malware");
    query(malware_hash2, "Known malware 2");
    query(clean_hash,    "Clean file");

    std::cout << "Filter size: " << filter.bit_count() << " bits" << std::endl;
    std::cout << "Hash functions: " << filter.num_hashes() << std::endl;

    return 0;
}
