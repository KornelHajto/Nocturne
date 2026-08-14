/// @file hash_engine_example.cpp
/// @brief Example: Computing file hashes with HashEngine
///
/// Compile: g++ -std=c++20 -I include hash_engine_example.cpp src/core/hash_engine.cpp -o hash_engine_example

#include "nocturne/hash_engine.h"
#include <iostream>
#include <vector>

int main() {
    // Hash some test data
    std::vector<uint8_t> data = {'H', 'e', 'l', 'l', 'o', ' ', 'W', 'o', 'r', 'l', 'd'};

    // SHA-256
    auto sha_digest = nocturne::sha256(data);
    auto sha_hex = nocturne::sha256_to_hex(sha_digest);
    std::cout << "SHA-256: " << std::string(sha_hex.data(), 64) << std::endl;

    // Murmur3
    uint32_t murmur = nocturne::murmur3_32(data);
    std::cout << "Murmur3: 0x" << std::hex << murmur << std::dec << std::endl;

    // Hash a file directly
    auto file_digest = nocturne::sha256_file("/etc/hostname");
    auto file_hex = nocturne::sha256_to_hex(file_digest);
    std::cout << "File SHA-256: " << std::string(file_hex.data(), 64) << std::endl;

    return 0;
}
