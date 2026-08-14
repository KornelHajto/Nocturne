/// @file stream_reader_example.cpp
/// @brief Example: Memory-mapped file reading with StreamReader
///
/// Compile: g++ -std=c++20 -I include stream_reader_example.cpp src/core/stream_reader.cpp -o stream_reader_example

#include "nocturne/stream_reader.h"
#include <iostream>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <file>" << std::endl;
        return 1;
    }

    // Open and memory-map the file
    nocturne::StreamReader reader(argv[1]);

    std::cout << "File size: " << reader.size() << " bytes" << std::endl;

    // Read the first 4 bytes as a magic number
    if (reader.size() >= 4) {
        auto magic = reader.read<uint32_t>(0);
        std::cout << "Magic bytes: 0x" << std::hex << magic << std::dec << std::endl;
    }

    // Access the raw data span
    auto view = reader.view();
    std::cout << "First 16 bytes: ";
    for (std::size_t i = 0; i < std::min<std::size_t>(16, view.size()); ++i) {
        std::cout << std::hex << static_cast<int>(view[i]) << " ";
    }
    std::cout << std::dec << std::endl;

    return 0;
}
