/**
 * @file scan_result.cpp
 * @brief Scan results output formatting implementation
 *
 * #34: Real-time scan results output with JSON/CSV/text formats
 */

#include "nocturne/scan_result.h"

#include <algorithm>
#include <charconv>

namespace nocturne {

// ── OutputFormat parsing ──────────────────────────────────────

OutputFormat parse_output_format(std::string_view s) noexcept {
    if (s == "json") return OutputFormat::JSON;
    if (s == "csv")  return OutputFormat::CSV;
    return OutputFormat::TEXT;  // Default for unrecognized or "text"
}

// ── ScanResultWriter ──────────────────────────────────────────

ScanResultWriter::ScanResultWriter(OutputFormat format)
    : format_(format) {}

void ScanResultWriter::begin() {
    switch (format_) {
        case OutputFormat::JSON:
            // JSON: write opening bracket for array of results
            std::fputs("[\n", stdout);
            break;

        case OutputFormat::CSV:
            // CSV: write header row
            std::fputs("file_path,status,hash,signature\n", stdout);
            break;

        case OutputFormat::TEXT:
        default:
            // Text: no header needed, results are written inline
            break;
    }
    std::fflush(stdout);
}

void ScanResultWriter::add_result(const ScanResult& result) {
    std::lock_guard lock(mutex_);

    // Update summary counts
    ++summary_.total;
    if (result.status == "clean") {
        ++summary_.clean;
    } else if (result.status == "infected") {
        ++summary_.infected;
    } else if (result.status == "unknown") {
        ++summary_.unknown;
    } else if (result.status == "error") {
        ++summary_.errors;
    }

    switch (format_) {
        case OutputFormat::TEXT:
            write_text_result(result);
            break;

        case OutputFormat::JSON:
        case OutputFormat::CSV:
            // Accumulate for batch output
            results_.push_back(result);
            break;
    }
}

void ScanResultWriter::end() {
    std::lock_guard lock(mutex_);

    switch (format_) {
        case OutputFormat::JSON:
            write_json_results();
            write_json_summary();
            break;

        case OutputFormat::CSV:
            write_csv_results();
            write_csv_summary();
            break;

        case OutputFormat::TEXT:
        default:
            write_text_summary();
            break;
    }
    std::fflush(stdout);
}

// ── Text output ───────────────────────────────────────────────

void ScanResultWriter::write_text_result(const ScanResult& result) {
    const char* prefix = "  [";
    const char* suffix = "]";

    if (result.status == "infected") {
        std::fprintf(stdout, "%sINFECTED%s %s  sig: %s\n",
                     prefix, suffix,
                     result.file_path.c_str(),
                     result.signature.empty() ? "(unknown)" : result.signature.c_str());
    } else if (result.status == "clean") {
        std::fprintf(stdout, "%sCLEAN%s    %s\n",
                     prefix, suffix,
                     result.file_path.c_str());
    } else if (result.status == "error") {
        std::fprintf(stdout, "%sERROR%s    %s\n",
                     prefix, suffix,
                     result.file_path.c_str());
    } else {
        std::fprintf(stdout, "%sUNKNOWN%s  %s\n",
                     prefix, suffix,
                     result.file_path.c_str());
    }
    std::fflush(stdout);
}

void ScanResultWriter::write_text_summary() {
    std::fputs("\n--- Scan Summary ---\n", stdout);
    std::fprintf(stdout, "  Files scanned:  %zu\n", summary_.total);
    std::fprintf(stdout, "  Clean:          %zu\n", summary_.clean);
    std::fprintf(stdout, "  Infected:       %zu\n", summary_.infected);
    std::fprintf(stdout, "  Unknown:        %zu\n", summary_.unknown);
    std::fprintf(stdout, "  Errors:         %zu\n", summary_.errors);
    std::fflush(stdout);
}

// ── JSON output ───────────────────────────────────────────────

void ScanResultWriter::write_json_results() {
    const std::size_t count = results_.size();
    for (std::size_t i = 0; i < count; ++i) {
        const auto& r = results_[i];
        std::fprintf(stdout, "  {\"file_path\": \"%s\", \"status\": \"%s\", \"hash\": \"%s\", \"signature\": \"%s\"}",
                     r.file_path.c_str(),
                     r.status.c_str(),
                     r.hash.c_str(),
                     r.signature.c_str());
        if (i + 1 < count) {
            std::fputs(",", stdout);
        }
        std::fputs("\n", stdout);
    }
}

void ScanResultWriter::write_json_summary() {
    std::fputs("]\n", stdout);
    std::fputs(",\n", stdout);
    std::fprintf(stdout, "{\"summary\": {\"total\": %zu, \"clean\": %zu, \"infected\": %zu, \"unknown\": %zu, \"errors\": %zu}}\n",
                 summary_.total, summary_.clean, summary_.infected,
                 summary_.unknown, summary_.errors);
}

// ── CSV output ────────────────────────────────────────────────

void ScanResultWriter::write_csv_results() {
    for (const auto& r : results_) {
        // Escape commas in file_path and signature by quoting
        std::fprintf(stdout, "\"%s\",\"%s\",\"%s\",\"%s\"\n",
                     r.file_path.c_str(),
                     r.status.c_str(),
                     r.hash.c_str(),
                     r.signature.c_str());
    }
}

void ScanResultWriter::write_csv_summary() {
    // CSV doesn't have a native summary format, use comment lines
    std::fputs("# Summary\n", stdout);
    std::fprintf(stdout, "# Total: %zu, Clean: %zu, Infected: %zu, Unknown: %zu, Errors: %zu\n",
                 summary_.total, summary_.clean, summary_.infected,
                 summary_.unknown, summary_.errors);
}

}  // namespace nocturne
