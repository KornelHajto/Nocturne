#include "nocturne/yara_engine.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstring>
#include <sstream>

namespace nocturne {

// ============================================================================
// Utility: trim whitespace and skip comments
// ============================================================================

std::string_view YaraEngine::trim(std::string_view sv) {
    // Strip leading whitespace
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t' ||
                           sv.front() == '\r' || sv.front() == '\n')) {
        sv.remove_prefix(1);
    }
    // Strip trailing whitespace
    while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t' ||
                           sv.back() == '\r' || sv.back() == '\n')) {
        sv.remove_suffix(1);
    }
    return sv;
}

// ============================================================================
// Hex string parsing
// ============================================================================

bool YaraEngine::parse_hex_string(std::string_view hex,
                                   std::vector<uint8_t>& bytes) {
    bytes.clear();
    hex = trim(hex);

    while (!hex.empty()) {
        // Skip whitespace and wildcards
        if (hex.front() == ' ' || hex.front() == '\t') {
            hex.remove_prefix(1);
            continue;
        }

        // Wildcard byte (e.g., "??" or "?") — use 0x00 as placeholder
        if (hex.front() == '?') {
            hex.remove_prefix(1);
            if (!hex.empty() && hex.front() == '?') {
                hex.remove_prefix(1);
            }
            bytes.push_back(0x00);
            continue;
        }

        // Hex digit pair
        if (hex.size() < 2) return false;
        uint8_t hi = 0, lo = 0;

        auto hi_result = std::from_chars(hex.data(), hex.data() + 1, hi, 16);
        if (hi_result.ec != std::errc{}) return false;
        hex.remove_prefix(1);

        auto lo_result = std::from_chars(hex.data(), hex.data() + 1, lo, 16);
        if (lo_result.ec != std::errc{}) return false;
        hex.remove_prefix(1);

        bytes.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }

    return !bytes.empty();
}

// ============================================================================
// String definition parsing
// ============================================================================

bool YaraEngine::parse_string_def(std::string_view line, YaraString& out) {
    line = trim(line);

    // Find the variable name (starts with $)
    if (line.empty() || line.front() != '$') return false;

    auto eq_pos = line.find('=');
    if (eq_pos == std::string_view::npos) return false;

    out.name = std::string(trim(line.substr(0, eq_pos)));
    line = trim(line.substr(eq_pos + 1));

    // Parse modifiers (nocase, wide, ascii, xor)
    // Check for modifiers at the end
    std::string modifiers_str;
    auto last_space = line.rfind(' ');
    if (last_space != std::string_view::npos) {
        auto after_last = line.substr(last_space + 1);
        if (after_last == "nocase") {
            out.modifiers |= static_cast<uint8_t>(StringModifier::NoCase);
            line = trim(line.substr(0, last_space));
        }
    }

    // Determine string type: text or hex
    if (line.empty()) return false;

    if (line.front() == '{' && line.back() == '}') {
        // Hex string
        out.is_hex = true;
        std::string_view hex_body = line.substr(1, line.size() - 2);
        return parse_hex_string(hex_body, out.pattern);
    }

    if (line.front() == '"' && line.back() == '"') {
        // Text string
        out.is_hex = false;
        std::string_view text = line.substr(1, line.size() - 2);
        out.pattern.assign(text.begin(), text.end());

        // For nocase, convert pattern to lowercase
        if (out.modifiers & static_cast<uint8_t>(StringModifier::NoCase)) {
            auto lower = to_lower_pattern(out.pattern);
            out.pattern = std::move(lower);
        }

        return true;
    }

    return false;
}

std::vector<uint8_t> YaraEngine::to_lower_pattern(std::span<const uint8_t> pattern) {
    std::vector<uint8_t> result(pattern.begin(), pattern.end());
    for (auto& b : result) {
        b = static_cast<uint8_t>(std::tolower(b));
    }
    return result;
}

// ============================================================================
// String section parsing
// ============================================================================

bool YaraEngine::parse_strings(std::string_view& input,
                                std::vector<YaraString>& strings) {
    // Find "strings:" keyword
    auto pos = input.find("strings:");
    if (pos == std::string_view::npos) {
        set_error("Missing 'strings:' section");
        return false;
    }
    input = input.substr(pos + 8);  // skip "strings:"

    // Parse until we hit "condition:"
    while (!input.empty()) {
        auto line_end = input.find('\n');
        std::string_view line = (line_end != std::string_view::npos)
            ? input.substr(0, line_end)
            : input;

        line = trim(line);

        if (line.empty()) {
            if (line_end != std::string_view::npos) {
                input = input.substr(line_end + 1);
            } else {
                input = input.substr(input.size());
            }
            continue;
        }

        // Stop at condition section
        if (line.find("condition:") != std::string_view::npos) {
            return true;
        }

        // Stop at closing brace (end of rule)
        if (line == "}") {
            return true;
        }

        YaraString yara_str;
        if (!parse_string_def(line, yara_str)) {
            set_error("Failed to parse string definition: " + std::string(line));
            return false;
        }

        strings.push_back(std::move(yara_str));

        if (line_end != std::string_view::npos) {
            input = input.substr(line_end + 1);
        } else {
            input = input.substr(input.size());
        }
    }

    return true;
}

// ============================================================================
// Rule parsing
// ============================================================================

bool YaraEngine::parse_rule(std::string_view& input, std::string_view name) {
    CompiledRule rule;
    rule.name = std::string(name);

    // Find opening brace
    auto brace_pos = input.find('{');
    if (brace_pos == std::string_view::npos) {
        set_error("Expected '{' after rule name");
        return false;
    }
    input = input.substr(brace_pos + 1);

    // Find "meta:" section
    auto meta_pos = input.find("meta:");
    auto strings_pos = input.find("strings:");
    auto condition_pos = input.find("condition:");

    // Parse meta section if present
    if (meta_pos != std::string_view::npos &&
        (strings_pos == std::string_view::npos || meta_pos < strings_pos)) {
        std::string_view meta_input = input.substr(meta_pos + 5);
        auto end = (strings_pos != std::string_view::npos)
            ? std::string_view::npos
            : condition_pos;

        while (!meta_input.empty()) {
            auto line_end = meta_input.find('\n');
            std::string_view line = (line_end != std::string_view::npos)
                ? meta_input.substr(0, line_end)
                : meta_input;

            line = trim(line);

            if (line.empty() || line == "}" ||
                line.find("strings:") != std::string_view::npos ||
                line.find("condition:") != std::string_view::npos) {
                break;
            }

            // Parse key = "value" or key = number
            auto eq = line.find('=');
            if (eq != std::string_view::npos) {
                std::string key = std::string(trim(line.substr(0, eq)));
                std::string value = std::string(trim(line.substr(eq + 1)));

                // Strip quotes if present
                if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
                    value = value.substr(1, value.size() - 2);
                }

                rule.meta[key] = value;
            }

            if (line_end != std::string_view::npos) {
                meta_input = meta_input.substr(line_end + 1);
            } else {
                break;
            }
        }
    }

    // Parse strings section
    if (!parse_strings(input, rule.strings)) {
        return false;
    }

    // Parse condition section
    if (!parse_condition(input, rule)) {
        return false;
    }

    rules_.push_back(std::move(rule));
    return true;
}

// ============================================================================
// Condition parsing
// ============================================================================

bool YaraEngine::parse_condition(std::string_view& input,
                                  CompiledRule& rule) {
    auto cond_pos = input.find("condition:");
    if (cond_pos == std::string_view::npos) {
        set_error("Missing 'condition:' section");
        return false;
    }
    input = input.substr(cond_pos + 11);  // skip "condition:"

    // Collect condition text (until closing brace or end)
    std::string cond_text;
    while (!input.empty()) {
        auto line_end = input.find('\n');
        std::string_view line = (line_end != std::string_view::npos)
            ? input.substr(0, line_end)
            : input;

        line = trim(line);

        if (line == "}" || line.find('}') != std::string_view::npos) {
            // Found closing brace — extract text before it
            auto brace = line.find('}');
            std::string_view before = (brace != std::string_view::npos)
                ? line.substr(0, brace) : line;
            before = trim(before);
            if (!before.empty()) {
                if (!cond_text.empty()) cond_text += " ";
                cond_text += std::string(before);
            }
            break;
        }

        if (!line.empty()) {
            if (!cond_text.empty()) cond_text += " ";
            cond_text += std::string(line);
        }

        if (line_end != std::string_view::npos) {
            input = input.substr(line_end + 1);
        } else {
            break;
        }
    }

    if (cond_text.empty()) {
        set_error("Empty condition");
        return false;
    }

    rule.condition_text = cond_text;

    // Pre-compile condition type
    std::string lower_cond = cond_text;
    for (auto& c : lower_cond) c = static_cast<char>(std::tolower(c));

    if (lower_cond == "true" || lower_cond == "1") {
        rule.root_op = ConditionOp::True;
        return true;
    }

    if (lower_cond.find("any of them") != std::string::npos) {
        rule.root_op = ConditionOp::AnyOf;
        for (const auto& s : rule.strings) {
            rule.required_strings.push_back(s.name);
        }
        return true;
    }

    if (lower_cond.find("all of them") != std::string::npos) {
        rule.root_op = ConditionOp::AllOf;
        for (const auto& s : rule.strings) {
            rule.required_strings.push_back(s.name);
        }
        return true;
    }

    if (lower_cond.find("none of them") != std::string::npos) {
        rule.root_op = ConditionOp::NoneOf;
        for (const auto& s : rule.strings) {
            rule.required_strings.push_back(s.name);
        }
        return true;
    }

    // Check for "N of them" pattern
    if (lower_cond.find(" of them") != std::string::npos) {
        auto space_pos = lower_cond.find(' ');
        if (space_pos != std::string::npos) {
            int count = 0;
            auto [ptr, ec] = std::from_chars(
                lower_cond.data(), lower_cond.data() + space_pos, count);
            if (ec == std::errc{} && count > 0) {
                rule.root_op = ConditionOp::AllOf;  // reuse with threshold
                rule.required_strings.clear();
                rule.required_strings.push_back("threshold:" + std::to_string(count));
                for (const auto& s : rule.strings) {
                    rule.required_strings.push_back(s.name);
                }
                return true;
            }
        }
    }

    // Check for "filesize" condition
    if (lower_cond.find("filesize") != std::string::npos) {
        // Parse simple condition: "$var1 and $var2" or single "$var"
        // For now, store the raw condition and evaluate later
        rule.root_op = ConditionOp::And;

        // Extract individual terms
        std::istringstream iss(cond_text);
        std::string token;
        bool has_filesize = false;
        while (iss >> token) {
            if (token == "and" || token == "or") continue;
            if (token == "true") continue;
            if (token == "filesize") { has_filesize = true; continue; }
            if (token == ">" || token == "<" || token == "==" ||
                token == ">=" || token == "<=" || token == "!=") continue;
            if (std::isdigit(token[0])) continue;  // numeric literal

            // Remove trailing semicolons or braces
            while (!token.empty() && (token.back() == ';' || token.back() == '}')) {
                token.pop_back();
            }

            if (!token.empty() && token[0] == '$') {
                rule.required_strings.push_back(token);
            }
        }

        return true;
    }

    // Default: parse as AND/OR expression of $variables
    rule.root_op = ConditionOp::And;
    std::istringstream iss(cond_text);
    std::string token;
    bool has_or = false;
    std::string first_var;

    while (iss >> token) {
        // Remove trailing semicolons or braces
        while (!token.empty() && (token.back() == ';' || token.back() == '}')) {
            token.pop_back();
        }

        if (token == "or") {
            has_or = true;
        } else if (token == "and" || token == "true" || token == "filesize" ||
                   token == ">" || token == "<" || token == "==" ||
                   token == ">=" || token == "<=" || token == "!=" ||
                   std::isdigit(token[0])) {
            continue;
        } else if (!token.empty() && token[0] == '$') {
            rule.required_strings.push_back(token);
        }
    }

    if (has_or) {
        rule.root_op = ConditionOp::Or;
    }

    return true;
}

// ============================================================================
// Condition evaluation
// ============================================================================

bool YaraEngine::evaluate_condition(
    const CompiledRule& rule,
    const std::unordered_map<std::string, std::vector<std::size_t>>& matched,
    std::size_t filesize) const {

    // Handle "N of them" threshold
    if (!rule.required_strings.empty() &&
        rule.required_strings[0].substr(0, 10) == "threshold:") {

        int threshold = 0;
        std::from_chars(rule.required_strings[0].data() + 10,
                       rule.required_strings[0].data() + rule.required_strings[0].size(),
                       threshold);

        int count = 0;
        for (std::size_t i = 1; i < rule.required_strings.size(); ++i) {
            auto it = matched.find(rule.required_strings[i]);
            if (it != matched.end() && !it->second.empty()) {
                count++;
            }
        }
        return count >= threshold;
    }

    switch (rule.root_op) {
        case ConditionOp::True:
            return true;

        case ConditionOp::AllOf:
            return std::all_of(rule.required_strings.begin(),
                              rule.required_strings.end(),
                              [&matched](const std::string& name) {
                                  auto it = matched.find(name);
                                  return it != matched.end() && !it->second.empty();
                              });

        case ConditionOp::AnyOf:
            return std::any_of(rule.required_strings.begin(),
                              rule.required_strings.end(),
                              [&matched](const std::string& name) {
                                  auto it = matched.find(name);
                                  return it != matched.end() && !it->second.empty();
                              });

        case ConditionOp::NoneOf:
            return std::all_of(rule.required_strings.begin(),
                              rule.required_strings.end(),
                              [&matched](const std::string& name) {
                                  auto it = matched.find(name);
                                  return it == matched.end() || it->second.empty();
                              });

        case ConditionOp::And:
            return std::all_of(rule.required_strings.begin(),
                              rule.required_strings.end(),
                              [&matched](const std::string& name) {
                                  auto it = matched.find(name);
                                  return it != matched.end() && !it->second.empty();
                              });

        case ConditionOp::Or:
            return std::any_of(rule.required_strings.begin(),
                              rule.required_strings.end(),
                              [&matched](const std::string& name) {
                                  auto it = matched.find(name);
                                  return it != matched.end() && !it->second.empty();
                              });

        default:
            return false;
    }
}

// ============================================================================
// Pattern matching (SIMD-accelerated)
// ============================================================================

void YaraEngine::find_matching_strings(
    std::span<const uint8_t> buffer,
    const std::vector<YaraString>& strings,
    std::unordered_map<std::string, std::vector<std::size_t>>& matched) const {

    for (const auto& ys : strings) {
        std::vector<uint8_t> search_pattern;
        std::span<const uint8_t> haystack = buffer;
        std::span<const uint8_t>* needle = nullptr;

        if (ys.modifiers & static_cast<uint8_t>(StringModifier::NoCase)) {
            // Convert buffer to lowercase for nocase matching
            std::vector<uint8_t> lower_buf(buffer.begin(), buffer.end());
            for (auto& b : lower_buf) {
                b = static_cast<uint8_t>(std::tolower(b));
            }

            auto result = SimdMatcher::find_pattern(
                std::span<const uint8_t>(lower_buf),
                ys.pattern);

            if (result.has_value()) {
                matched[ys.name].push_back(*result);
            }
            continue;
        }

        // Standard case-sensitive matching
        auto result = SimdMatcher::find_pattern(buffer, ys.pattern);
        if (result.has_value()) {
            matched[ys.name].push_back(*result);
        }
    }
}

// ============================================================================
// Public API: parse
// ============================================================================

bool YaraEngine::parse(std::string_view text) {
    error_.clear();
    rules_.clear();

    std::string_view remaining = text;

    while (!remaining.empty()) {
        remaining = trim(remaining);
        if (remaining.empty()) break;

        // Look for "rule" keyword
        auto rule_pos = remaining.find("rule ");
        if (rule_pos == std::string_view::npos) break;

        remaining = remaining.substr(rule_pos + 5);  // skip "rule "

        // Extract rule name
        auto name_end = remaining.find('{');
        if (name_end == std::string_view::npos) {
            set_error("Expected '{' after rule name");
            return false;
        }

        std::string_view rule_name = trim(remaining.substr(0, name_end));
        if (rule_name.empty()) {
            set_error("Empty rule name");
            return false;
        }

        remaining = remaining.substr(name_end);

        // Find the closing brace (skip nested braces)
        int depth = 0;
        std::size_t end_pos = 0;
        for (std::size_t i = 0; i < remaining.size(); ++i) {
            if (remaining[i] == '{') depth++;
            if (remaining[i] == '}') {
                depth--;
                if (depth == 0) {
                    end_pos = i + 1;
                    break;
                }
            }
        }

        if (end_pos == 0) {
            set_error("Unclosed rule block");
            return false;
        }

        std::string_view rule_block = remaining.substr(0, end_pos);
        remaining = remaining.substr(end_pos);

        // Parse the rule
        std::string_view block_copy = rule_block;
        if (!parse_rule(block_copy, rule_name)) {
            return false;
        }
    }

    return true;
}

// ============================================================================
// Public API: scan
// ============================================================================

std::vector<ScanResult>
YaraEngine::scan(std::span<const uint8_t> buffer) const {
    std::vector<ScanResult> results;
    std::size_t filesize = buffer.size();

    for (const auto& rule : rules_) {
        std::unordered_map<std::string, std::vector<std::size_t>> matched;

        // Use SIMD matcher to find all string patterns
        find_matching_strings(buffer, rule.strings, matched);

        // Evaluate condition
        if (evaluate_condition(rule, matched, filesize)) {
            ScanResult result;
            result.rule_name = rule.name;
            result.meta = rule.meta;
            result.filesize = filesize;

            for (const auto& [name, offsets] : matched) {
                for (auto offset : offsets) {
                    result.matched_strings.push_back({name, offset});
                }
            }

            // Sort matched strings by offset
            std::sort(result.matched_strings.begin(),
                     result.matched_strings.end(),
                     [](const StringMatch& a, const StringMatch& b) {
                         return a.offset < b.offset;
                     });

            results.push_back(std::move(result));
        }
    }

    return results;
}

// ============================================================================
// Public API: scan_rule
// ============================================================================

std::optional<ScanResult>
YaraEngine::scan_rule(std::span<const uint8_t> buffer,
                       std::string_view rule_name) const {
    const CompiledRule* target = nullptr;
    for (const auto& rule : rules_) {
        if (rule.name == rule_name) {
            target = &rule;
            break;
        }
    }

    if (!target) return std::nullopt;

    std::unordered_map<std::string, std::vector<std::size_t>> matched;
    find_matching_strings(buffer, target->strings, matched);

    if (evaluate_condition(*target, matched, buffer.size())) {
        ScanResult result;
        result.rule_name = target->name;
        result.meta = target->meta;
        result.filesize = buffer.size();

        for (const auto& [name, offsets] : matched) {
            for (auto offset : offsets) {
                result.matched_strings.push_back({name, offset});
            }
        }

        std::sort(result.matched_strings.begin(),
                 result.matched_strings.end(),
                 [](const StringMatch& a, const StringMatch& b) {
                     return a.offset < b.offset;
                 });

        return result;
    }

    return std::nullopt;
}

}  // namespace nocturne
