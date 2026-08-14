/// @file scan_result_example.cpp
/// @brief Example: Multi-format scan result output
///
/// Compile: g++ -std=c++20 -I include scan_result_example.cpp -o scan_result_example

#include "nocturne/scan_result.h"
#include <iostream>

int main() {
    // Text format
    std::cout << "=== TEXT FORMAT ===" << std::endl;
    nocturne::ScanResultWriter text_writer(nocturne::OutputFormat::TEXT);
    text_writer.begin();
    text_writer.add_result({"/bin/ls", "clean", "abc123...", ""});
    text_writer.add_result({"/tmp/malware.exe", "infected", "def456...", "Trojan.Generic"});
    text_writer.add_result({"/etc/shadow", "error", "", "access denied"});
    text_writer.end();

    // JSON format
    std::cout << "\n=== JSON FORMAT ===" << std::endl;
    nocturne::ScanResultWriter json_writer(nocturne::OutputFormat::JSON);
    json_writer.begin();
    json_writer.add_result({"/bin/ls", "clean", "abc123...", ""});
    json_writer.add_result({"/tmp/malware.exe", "infected", "def456...", "Trojan.Generic"});
    json_writer.end();

    // CSV format
    std::cout << "\n=== CSV FORMAT ===" << std::endl;
    nocturne::ScanResultWriter csv_writer(nocturne::OutputFormat::CSV);
    csv_writer.begin();
    csv_writer.add_result({"/bin/ls", "clean", "abc123...", ""});
    csv_writer.add_result({"/tmp/malware.exe", "infected", "def456...", "Trojan.Generic"});
    csv_writer.end();

    // Access summary
    const auto& summary = json_writer.summary();
    std::cout << "\nSummary: " << summary.total << " files scanned, "
              << summary.infected << " infected" << std::endl;

    return 0;
}
