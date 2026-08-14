#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "nocturne/simd_matcher.h"

namespace nocturne {

// ============================================================================
// YARA Rule Structures
// ============================================================================

/// Modifier flags for YARA string patterns.
enum class StringModifier : uint8_t {
    None      = 0,
    NoCase    = 1 << 0,  // Case-insensitive matching
    Wide      = 1 << 1,  // UTF-16 LE matching
    Ascii     = 1 << 2,  // ASCII matching
    Xor       = 1 << 3,  // XOR obfuscation
};

/// A single string definition within a YARA rule.
struct YaraString {
    std::string name;                       // e.g. "$s1", "$hex1"
    std::vector<uint8_t> pattern;           // Raw byte pattern
    uint8_t modifiers = 0;                  // Bitmask of StringModifier

    /// Whether this string was defined with a hex literal (e.g. { AA BB CC }).
    bool is_hex = false;
};

/// Logical operators for condition expressions.
enum class ConditionOp {
    True,           // Literal true
    AllOf,          // All specified strings match
    AnyOf,          // Any specified string matches
    NoneOf,         // None of the specified strings match
    StringAt,       // String at a specific offset
    And,            // Logical AND of two conditions
    Or,             // Logical OR of two conditions
};

/// A compiled YARA rule ready for execution.
struct CompiledRule {
    std::string name;
    std::unordered_map<std::string, std::string> meta;   // key-value metadata
    std::vector<YaraString> strings;
    std::string condition_text;                            // Original condition text

    // Compiled condition (simplified: AND/OR/ALL/ANY of matched strings).
    ConditionOp root_op = ConditionOp::True;
    std::vector<std::string> required_strings;  // For AllOf / AnyOf
};

// ============================================================================
// Match Results
// ============================================================================

/// Result of matching a single YARA string pattern.
struct StringMatch {
    std::string string_name;     // e.g. "$s1"
    std::size_t offset = 0;      // Byte offset in the buffer
};

/// Result of scanning a buffer against all compiled rules.
struct ScanResult {
    std::string rule_name;                          // Name of the matched rule
    std::unordered_map<std::string, std::string> meta;  // Rule metadata
    std::vector<StringMatch> matched_strings;       // Individual string matches
    std::size_t filesize = 0;                       // Size of scanned buffer
};

// ============================================================================
// YaraEngine — Parse and Execute YARA Rules
// ============================================================================

/// YARA rule engine that parses rule files and matches against in-memory buffers.
///
/// Rules are parsed from a simplified YARA-like text format, compiled to an
/// internal representation, and executed using the SIMD-accelerated matcher.
///
/// Usage:
/// @code
///     YaraEngine engine;
///     engine.parse(rule_text);
///     auto results = engine.scan(buffer_span);
///     for (const auto& result : results) {
///         std::cout << result.rule_name << " matched!\n";
///     }
/// @endcode
///
/// YARA Rule Syntax (subset):
/// @code
///     rule rule_name {
///         meta:
///             author = "..."
///             description = "..."
///         strings:
///             $s1 = "literal string"
///             $s2 = "case insensitive" nocase
///             $hex1 = { AA BB CC DD }
///             $hex2 = { DE AD }
///         condition:
///             any of them
///     }
/// @endcode
///
/// Supported condition keywords:
///   - "any of them"     — true if any string matches
///   - "all of them"     — true if all strings match
///   - "none of them"    — true if no strings match
///   - "true"            — always true
///   - "$var"            — single string match
///   - "$var1 and $var2" — logical AND
///   - "$var1 or $var2"  — logical OR
///   - "X of them"       — at least X strings match
///   - "filesize > N"    — buffer size check
class YaraEngine {
public:
    YaraEngine() = default;

    /// Parse a YARA rule text (can contain multiple rules).
    /// Returns true on success, false on parse error.
    /// Error message is available via error().
    [[nodiscard]] bool parse(std::string_view text);

    /// Scan a buffer against all compiled rules.
    /// Returns vector of results for rules that matched.
    /// Uses SIMD-accelerated matching when available.
    [[nodiscard]] std::vector<ScanResult>
    scan(std::span<const uint8_t> buffer) const;

    /// Scan a single buffer against a specific rule (by name).
    /// Returns the ScanResult if the rule matched, std::nullopt otherwise.
    [[nodiscard]] std::optional<ScanResult>
    scan_rule(std::span<const uint8_t> buffer, std::string_view rule_name) const;

    /// Number of compiled rules.
    [[nodiscard]] std::size_t rule_count() const noexcept { return rules_.size(); }

    /// Check if any rules are loaded.
    [[nodiscard]] bool has_rules() const noexcept { return !rules_.empty(); }

    /// Get the last parse error message (empty if no error).
    [[nodiscard]] const std::string& error() const noexcept { return error_; }

    /// Get all compiled rules (read-only).
    [[nodiscard]] const std::vector<CompiledRule>& rules() const noexcept {
        return rules_;
    }

private:
    std::vector<CompiledRule> rules_;
    std::string error_;

    // --- Internal parsing helpers ---

    /// Skip whitespace and comments.
    static std::string_view trim(std::string_view sv);

    /// Parse a single rule block starting after "rule <name> {".
    [[nodiscard]] bool parse_rule(std::string_view& input, std::string_view name);

    /// Parse the strings section.
    [[nodiscard]] bool parse_strings(std::string_view& input,
                                      std::vector<YaraString>& strings);

    /// Parse a single string definition (hex or text pattern).
    [[nodiscard]] bool parse_string_def(std::string_view line,
                                         YaraString& out);

    /// Parse hex string like { AA BB CC DD }.
    [[nodiscard]] bool parse_hex_string(std::string_view hex,
                                         std::vector<uint8_t>& bytes);

    /// Parse the condition section.
    [[nodiscard]] bool parse_condition(std::string_view& input,
                                        CompiledRule& rule);

    // --- Condition evaluation ---

    /// Evaluate a compiled rule's condition against matched strings.
    [[nodiscard]] bool evaluate_condition(
        const CompiledRule& rule,
        const std::unordered_map<std::string, std::vector<std::size_t>>& matched,
        std::size_t filesize) const;

    /// Parse and evaluate a simple condition expression.
    /// Supports: "true", "$var", "$v1 and $v2", "$v1 or $v2",
    ///           "N of them", "any of them", "all of them", "none of them",
    ///           "filesize > N", "filesize < N", "filesize == N"
    [[nodiscard]] bool eval_expr(
        std::string_view expr,
        const CompiledRule& rule,
        const std::unordered_map<std::string, std::vector<std::size_t>>& matched,
        std::size_t filesize) const;

    /// Find matching strings using SimdMatcher.
    void find_matching_strings(
        std::span<const uint8_t> buffer,
        const std::vector<YaraString>& strings,
        std::unordered_map<std::string, std::vector<std::size_t>>& matched) const;

    /// Create a case-insensitive copy of a pattern.
    static std::vector<uint8_t> to_lower_pattern(std::span<const uint8_t> pattern);

    /// Set an error message.
    void set_error(std::string_view msg) { error_ = std::string(msg); }
};

}  // namespace nocturne
