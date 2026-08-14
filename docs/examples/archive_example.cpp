/// @file archive_example.cpp
/// @brief Example: ZIP archive extraction
///
/// Compile: g++ -std=c++20 -I include archive_example.cpp -o archive_example

#include "nocturne/archive.h"
#include <iostream>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <archive.zip>" << std::endl;
        return 1;
    }

    try {
        nocturne::ArchiveExtractor ext(argv[1]);

        // Detect format
        std::cout << "Format: ";
        switch (ext.format()) {
            case nocturne::ArchiveFormat::Zip: std::cout << "ZIP"; break;
            case nocturne::ArchiveFormat::SevenZip: std::cout << "7-Zip"; break;
            default: std::cout << "Unknown"; break;
        }
        std::cout << std::endl;

        // List entries
        auto entries = ext.list_entries();
        std::cout << "Entries: " << entries.size() << std::endl;
        for (const auto& entry : entries) {
            std::cout << "  " << entry.path
                      << " (" << entry.uncompressed_size << " bytes)"
                      << (entry.is_directory ? " [dir]" : "")
                      << std::endl;
        }

        // Extract with callback
        std::size_t extracted = ext.extract(
            [](const nocturne::ArchiveEntry& e, std::span<const uint8_t> data) {
                std::cout << "Extracting: " << e.path
                          << " (" << data.size() << " bytes)" << std::endl;
                return true;
            },
            2  // max recursion depth
        );

        std::cout << "Extracted " << extracted << " entries" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
