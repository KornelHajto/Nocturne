#pragma once

/**
 * @file scan_result.h
 * @brief Scan results output formatting for Nocturne
 *
 * Provides structured output of scan results in JSON, CSV, and human-readable
 * text formats. Each result includes file path, status, hash, and signature name.
 *
 * Usage:
 *   nocturne::ScanResultWriter writer(nocturne::OutputFormat::JSON);
 *   writer.begin();
 *   writer.add_result({"/path/to/file", "infected", "abc123...", "Trojan.Generic"});
 *   writer.add_result({"/path/to/clean", "clean", "def456...", ""});
 *   writer.end();
 */

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <mutex>
#include <cstdio>

namespace nocturne {

/**
 * @brief Output format for scan results
 */
enum class OutputFormat : int {
    TEXT = 0,   ///< Human-readable text output (default)
    JSON = 1,   ///< JSON output for programmatic use
    CSV  = 2    ///< CSV output for spreadsheet import
};

/**
 * @brief Convert OutputFormat enum to string representation
 */
constexpr const char* output_format_str(OutputFormat fmt) noexcept {
    switch (fmt) {
        case OutputFormat::TEXT: return "text";
        case OutputFormat::JSON: return "json";
        case OutputFormat::CSV:  return "csv";
        default:                 return "unknown";
    }
}

/**
 * @brief Parse OutputFormat from string
 *
 * @param s String to parse ("json", "text", "csv")
 * @return Parsed format, defaults to TEXT if unrecognized
 */
[[nodiscard]] OutputFormat parse_output_format(std::string_view s) noexcept;

/**
 * @brief Single scan result entry
 *
 * Contains all information about a scanned file's result.
 */
struct ScanResult {
    std::string file_path;    ///< Path to the scanned file
    std::string status;       ///< Scan status: "clean", "infected", "unknown", "error"
    std::string hash;         ///< SHA-256 hex string of file contents
    std::string signature;    ///< Signature name if matched, empty otherwise

    /**
     * @brief Construct a ScanResult
     */
    ScanResult() = default;

    /**
     * @brief Construct a ScanResult with all fields
     */
    ScanResult(std::string path, std::string stat, std::string h, std::string sig)
        : file_path(std::move(path)), status(std::move(stat)),
          hash(std::move(h)), signature(std::move(sig)) {}
};

/**
 * @brief Scan summary statistics
 */
struct ScanSummary {
    std::size_t total = 0;     ///< Total files scanned
    std::size_t clean = 0;     ///< Files with no threats
    std::size_t infected = 0;  ///< Files detected as infected
    std::size_t unknown = 0;   ///< Files with unknown status
    std::size_t errors = 0;    ///< Files that could not be scanned
};

/**
 * @brief Thread-safe scan result writer
 *
 * Accumulates scan results and outputs them in the specified format.
 * Thread-safe: multiple scanner threads can call add_result() concurrently.
 *
 * Output format:
 *   TEXT: Human-readable lines with status prefix
 *   JSON: Array of result objects with summary
 *   CSV:  Comma-separated values with header row
 */
class ScanResultWriter {
public:
    /**
     * @brief Construct writer for the specified output format
     * @param format Output format (JSON, CSV, or TEXT)
     */
    explicit ScanResultWriter(OutputFormat format = OutputFormat::TEXT);

    /**
     * @brief Begin output session
     *
     * Writes format-specific headers (JSON opening, CSV header, text banner).
     * Must be called before add_result().
     */
    void begin();

    /**
     * @brief Add a single scan result
     *
     * Thread-safe. Output depends on format:
     *   TEXT: Writes result line immediately
     *   JSON/CSV: Accumulates for batch output at end()
     *
     * @param result Scan result to record
     */
    void add_result(const ScanResult& result);

    /**
     * @brief End output session and write summary
     *
     * Writes format-specific footer (JSON closing with summary,
     * text summary banner). CSV summary is written as comment lines.
     */
    void end();

    /**
     * @brief Get the current summary statistics
     * @return Const reference to accumulated statistics
     */
    [[nodiscard]] const ScanSummary& summary() const noexcept { return summary_; }

    /**
     * @brief Get the output format
     * @return Current output format
     */
    [[nodiscard]] OutputFormat format() const noexcept { return format_; }

private:
    OutputFormat format_;
    ScanSummary summary_;
    std::vector<ScanResult> results_;  ///< Accumulated results (JSON/CSV)
    std::mutex mutex_;                 ///< Thread safety for concurrent access

    void write_text_result(const ScanResult& result);
    void write_text_summary();
    void write_json_results();
    void write_json_summary();
    void write_csv_results();
    void write_csv_summary();
};

}  // namespace nocturne
