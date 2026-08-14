/// @file yara_engine_example.cpp
/// @brief Example: YARA rule parsing and matching
///
/// Compile: g++ -std=c++20 -msse2 -I include yara_engine_example.cpp src/signatures/simd_matcher.cpp -o yara_engine_example

#include "nocturne/yara_engine.h"
#include <iostream>

int main() {
    nocturne::YaraEngine engine;

    // Parse YARA rules
    bool ok = engine.parse(R"(
        rule detect_malware {
            meta:
                author = "Security Team"
                description = "Detects known malware patterns"
            strings:
                $s1 = "CreateRemoteThread"
                $s2 = "VirtualAllocEx"
                $hex1 = { 55 8B EC 83 EC }
            condition:
                any of them
        }

        rule detect_suspicious {
            meta:
                description = "Detects suspicious byte patterns"
            strings:
                $hex1 = { E8 00 00 00 00 }
                $hex2 = { FF 15 }
            condition:
                any of them
        }
    )");

    if (!ok) {
        std::cerr << "Parse error: " << engine.error() << std::endl;
        return 1;
    }

    std::cout << "Loaded " << engine.rule_count() << " rules" << std::endl;

    // Simulate file content with malware strings
    std::string test_data = "This binary calls CreateRemoteThread to inject code";

    auto results = engine.scan(std::span<const uint8_t>(
        reinterpret_cast<const uint8_t*>(test_data.data()),
        test_data.size()));

    for (const auto& result : results) {
        std::cout << "Rule matched: " << result.rule_name << std::endl;
        for (const auto& match : result.matched_strings) {
            std::cout << "  String: " << match.string_name
                      << " at offset " << match.offset << std::endl;
        }
    }

    if (results.empty()) {
        std::cout << "No rules matched" << std::endl;
    }

    return 0;
}
