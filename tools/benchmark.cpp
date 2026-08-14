/// tools/benchmark.cpp — Differential Benchmarking Tool for Nocturne
/// Issue #15: Compares SIMD-accelerated vs scalar pattern matching paths.
///
/// Measures scan time, memory usage, and throughput across different buffer
/// sizes and pattern lengths. Generates a structured comparison report.
///
/// Usage:
///   benchmark [options]
///
/// Dependencies: #1 (simd_matcher)

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <sstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "nocturne/simd_matcher.h"

#if defined(__SSE2__) || defined(__AVX2__)
#include <cpuid.h>
#endif

#ifdef __SSE2__
#include <emmintrin.h>
#endif

#ifdef __AVX2__
#include <immintrin.h>
#endif

namespace {

// ============================================================================
// Configuration
// ============================================================================

struct Config {
    std::vector<std::size_t> buffer_sizes = {
        1024,           // 1 KB
        16 * 1024,      // 16 KB
        256 * 1024,     // 256 KB
        1024 * 1024,    // 1 MB
        4 * 1024 * 1024 // 4 MB
    };
    std::vector<std::size_t> pattern_sizes = {4, 16, 32, 64};
    std::size_t iterations = 100;
    std::size_t warmup_iterations = 10;
    std::string output_path;
    bool csv_output = false;
    bool json_output = false;
};

void usage(const char* prog) {
    std::cerr
        << "Usage: " << prog << " [options]\n"
        << "\n"
        << "Differential benchmarking for Nocturne's SIMD vs scalar pattern matching.\n"
        << "\n"
        << "Options:\n"
        << "  --iterations <N>       Iterations per benchmark (default: 100)\n"
        << "  --warmup <N>           Warmup iterations (default: 10)\n"
        << "  --buffer <size>        Add buffer size in bytes (repeatable)\n"
        << "  --pattern <size>       Add pattern size in bytes (repeatable)\n"
        << "  --output <path>        Write report to file\n"
        << "  --csv                  Output as CSV\n"
        << "  --json                 Output as JSON\n"
        << "  -h, --help             Show this help message\n";
}

bool parse_args(int argc, char* argv[], Config& cfg) {
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];

        if (arg == "-h" || arg == "--help") {
            usage(argv[0]);
            return false;
        }

        if (arg == "--iterations") {
            if (i + 1 >= argc) { std::cerr << "Error: --iterations requires a value\n"; return false; }
            cfg.iterations = std::stoul(argv[++i]);
            continue;
        }

        if (arg == "--warmup") {
            if (i + 1 >= argc) { std::cerr << "Error: --warmup requires a value\n"; return false; }
            cfg.warmup_iterations = std::stoul(argv[++i]);
            continue;
        }

        if (arg == "--buffer") {
            if (i + 1 >= argc) { std::cerr << "Error: --buffer requires a value\n"; return false; }
            cfg.buffer_sizes.push_back(std::stoul(argv[++i]));
            continue;
        }

        if (arg == "--pattern") {
            if (i + 1 >= argc) { std::cerr << "Error: --pattern requires a value\n"; return false; }
            cfg.pattern_sizes.push_back(std::stoul(argv[++i]));
            continue;
        }

        if (arg == "--output") {
            if (i + 1 >= argc) { std::cerr << "Error: --output requires a value\n"; return false; }
            cfg.output_path = argv[++i];
            continue;
        }

        if (arg == "--csv") { cfg.csv_output = true; continue; }
        if (arg == "--json") { cfg.json_output = true; continue; }

        std::cerr << "Error: unknown option: " << arg << "\n";
        return false;
    }
    return true;
}

// ============================================================================
// Benchmark Data Structures
// ============================================================================

struct TimingResult {
    double mean_us = 0.0;      // microseconds
    double stddev_us = 0.0;
    double min_us = 0.0;
    double max_us = 0.0;
    double p50_us = 0.0;       // median
    double p95_us = 0.0;
    double p99_us = 0.0;
};

struct BenchmarkCase {
    std::size_t buffer_size;
    std::size_t pattern_size;
    TimingResult simd_time;
    TimingResult scalar_time;
    double speedup = 0.0;       // scalar_time.mean / simd_time.mean
    double throughput_simd = 0.0;   // MB/s
    double throughput_scalar = 0.0; // MB/s
    bool simd_available = false;
};

// ============================================================================
// CPU Feature Detection (local, avoids private api)
// ============================================================================

struct LocalCpuFeatures {
    bool sse2 = false;
    bool avx2 = false;
};

LocalCpuFeatures detect_local_cpu() {
    LocalCpuFeatures f;
#if defined(__AVX2__)
    f.sse2 = true;
    f.avx2 = true;
    unsigned int eax, ebx, ecx, edx;
    if (__get_cpuid_count(7, 0, &eax, &ebx, &ecx, &edx)) {
        if (!(ebx & (1u << 5))) {
            f.avx2 = false;
        }
    }
#elif defined(__SSE2__)
    f.sse2 = true;
#endif
    return f;
}

// ============================================================================
// Memory Measurement (Linux /proc/self/status)
// ============================================================================

std::size_t read_vm_value(const char* tag) {
    std::ifstream status("/proc/self/status");
    if (!status.is_open()) return 0;

    std::string line;
    std::string prefix(tag);
    prefix += ":";
    while (std::getline(status, line)) {
        if (line.size() >= prefix.size() &&
            line.compare(0, prefix.size(), prefix) == 0) {
            std::istringstream iss(line.substr(prefix.size()));
            std::size_t val = 0;
            iss >> val;
            return val;
        }
    }
    return 0;
}

/// Read peak RSS from /proc/self/status (VmHWM) in kB.
std::size_t read_peak_rss_kb() { return read_vm_value("VmHWM"); }

/// Read current RSS from /proc/self/status (VmRSS) in kB.
std::size_t read_rss_kb() { return read_vm_value("VmRSS"); }

// ============================================================================
// Data Generation
// ============================================================================

std::pair<std::vector<uint8_t>, std::vector<uint8_t>>
generate_test_data(std::size_t buf_size, std::size_t pat_size) {
    std::mt19937_64 rng(42);

    std::vector<uint8_t> buffer(buf_size);
    std::uniform_int_distribution<int> byte_dist(0, 255);
    for (auto& b : buffer) b = static_cast<uint8_t>(byte_dist(rng));

    std::vector<uint8_t> pattern(pat_size);
    for (std::size_t i = 0; i < pat_size; ++i) {
        pattern[i] = static_cast<uint8_t>((i * 7 + 0xAB) & 0xFF);
    }

    if (pat_size <= buf_size) {
        std::size_t offset = buf_size / 2;
        std::memcpy(buffer.data() + offset, pattern.data(), pat_size);
    }

    return {std::move(buffer), std::move(pattern)};
}

// ============================================================================
// Timing Utilities
// ============================================================================

using Clock = std::chrono::high_resolution_clock;

template <typename Func>
std::vector<double> time_function(Func&& func, std::size_t iterations) {
    std::vector<double> timings;
    timings.reserve(iterations);

    for (std::size_t i = 0; i < iterations; ++i) {
        auto start = Clock::now();
        func();
        auto end = Clock::now();
        double us = std::chrono::duration<double, std::micro>(end - start).count();
        timings.push_back(us);
    }

    return timings;
}

TimingResult compute_stats(std::vector<double> timings) {
    TimingResult r;
    if (timings.empty()) return r;

    std::sort(timings.begin(), timings.end());

    double sum = 0.0;
    for (double t : timings) sum += t;
    r.mean_us = sum / static_cast<double>(timings.size());

    r.min_us = timings.front();
    r.max_us = timings.back();

    std::size_t mid = timings.size() / 2;
    if (timings.size() % 2 == 0) {
        r.p50_us = (timings[mid - 1] + timings[mid]) / 2.0;
    } else {
        r.p50_us = timings[mid];
    }

    auto percentile = [&](double p) -> double {
        std::size_t idx = static_cast<std::size_t>(std::ceil(p * timings.size())) - 1;
        return timings[std::min(idx, timings.size() - 1)];
    };
    r.p95_us = percentile(0.95);
    r.p99_us = percentile(0.99);

    double variance = 0.0;
    for (double t : timings) {
        double diff = t - r.mean_us;
        variance += diff * diff;
    }
    variance /= static_cast<double>(timings.size());
    r.stddev_us = std::sqrt(variance);

    return r;
}

// ============================================================================
// Scalar Find (bypasses SIMD dispatch for fair comparison)
// ============================================================================

/// Byte-by-byte search -- mirrors the scalar fallback in simd_matcher.cpp.
std::optional<std::size_t>
scalar_find(std::span<const uint8_t> haystack,
            std::span<const uint8_t> needle) {
    if (needle.empty()) return 0;
    if (needle.size() > haystack.size()) return std::nullopt;

    const std::size_t h_len = haystack.size();
    const std::size_t n_len = needle.size();
    const std::size_t limit = h_len - n_len;

    for (std::size_t i = 0; i <= limit; ++i) {
        bool match = true;
        for (std::size_t j = 0; j < n_len; ++j) {
            if (haystack[i + j] != needle[j]) {
                match = false;
                break;
            }
        }
        if (match) return i;
    }
    return std::nullopt;
}

// ============================================================================
// Benchmark Runner
// ============================================================================

BenchmarkCase run_benchmark(const Config& cfg,
                            std::size_t buf_size,
                            std::size_t pat_size) {
    BenchmarkCase result;
    result.buffer_size = buf_size;
    result.pattern_size = pat_size;

    auto [buffer, pattern] = generate_test_data(buf_size, pat_size);
    std::span<const uint8_t> haystack(buffer);
    std::span<const uint8_t> needle(pattern);

    auto local_cpu = detect_local_cpu();
    result.simd_available = local_cpu.sse2 || local_cpu.avx2;

    // Warmup
    for (std::size_t i = 0; i < cfg.warmup_iterations; ++i) {
        (void)nocturne::SimdMatcher::find_pattern(haystack, needle);
        (void)scalar_find(haystack, needle);
    }

    // Benchmark SIMD path (via SimdMatcher runtime dispatch)
    auto simd_timings = time_function(
        [&]() { (void)nocturne::SimdMatcher::find_pattern(haystack, needle); },
        cfg.iterations);
    result.simd_time = compute_stats(std::move(simd_timings));

    // Benchmark scalar path
    auto scalar_timings = time_function(
        [&]() { (void)scalar_find(haystack, needle); },
        cfg.iterations);
    result.scalar_time = compute_stats(std::move(scalar_timings));

    // Compute speedup and throughput
    if (result.simd_time.mean_us > 0.0) {
        result.speedup = result.scalar_time.mean_us / result.simd_time.mean_us;
    }
    double buf_mb = static_cast<double>(buf_size) / (1024.0 * 1024.0);
    result.throughput_simd = (result.simd_time.mean_us > 0.0)
        ? buf_mb / (result.simd_time.mean_us / 1e6) : 0.0;
    result.throughput_scalar = (result.scalar_time.mean_us > 0.0)
        ? buf_mb / (result.scalar_time.mean_us / 1e6) : 0.0;

    return result;
}

// ============================================================================
// Report Generators
// ============================================================================

std::string format_time(double us) {
    if (us < 1000.0) {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(0) << us << " us";
        return oss.str();
    } else if (us < 1000000.0) {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << (us / 1000.0) << " ms";
        return oss.str();
    } else {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << (us / 1000000.0) << " s";
        return oss.str();
    }
}

std::string format_throughput(double mbps) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << mbps << " MB/s";
    return oss.str();
}

std::string format_size(std::size_t bytes) {
    if (bytes < 1024) return std::to_string(bytes) + " B";
    if (bytes < 1024 * 1024) {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << (bytes / 1024.0) << " KB";
        return oss.str();
    }
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << (bytes / (1024.0 * 1024.0)) << " MB";
    return oss.str();
}

void print_text_report(const Config& cfg,
                       const std::vector<BenchmarkCase>& results,
                       std::size_t peak_rss_kb,
                       std::size_t current_rss_kb) {
    auto local_cpu = detect_local_cpu();
    const char* simd_label = local_cpu.avx2 ? "AVX2" :
                             local_cpu.sse2 ? "SSE2" : "Scalar only";

    std::cout
        << "\n"
        << "+==========================================================+\n"
        << "|        Nocturne Differential Benchmark Report             |\n"
        << "+==========================================================+\n"
        << "|  SIMD: " << simd_label << "\n"
        << "|  Iterations: " << cfg.iterations << "\n"
        << "|  Warmup:     " << cfg.warmup_iterations << "\n"
        << "|  Peak RSS:   " << format_size(peak_rss_kb * 1024) << "\n"
        << "|  Current RSS:" << format_size(current_rss_kb * 1024) << "\n"
        << "+----------------------------------------------------------+\n";

    // Table header
    std::cout
        << "| " << std::left
        << std::setw(10) << "Buffer"
        << std::setw(10) << "Pattern"
        << std::setw(13) << "SIMD (mean)"
        << std::setw(13) << "Scalar (mean)"
        << std::setw(10) << "Speedup"
        << std::setw(12) << "SIMD MB/s"
        << std::setw(12) << "Scalar MB/s"
        << "|\n";

    std::cout << "+";
    for (int i = 0; i < 80; ++i) std::cout << "-";
    std::cout << "+\n";

    for (const auto& r : results) {
        std::ostringstream speedup_str;
        speedup_str << std::fixed << std::setprecision(1) << r.speedup << "x";

        std::cout << "| " << std::left
            << std::setw(10) << format_size(r.buffer_size)
            << std::setw(10) << format_size(r.pattern_size)
            << std::setw(13) << format_time(r.simd_time.mean_us)
            << std::setw(13) << format_time(r.scalar_time.mean_us)
            << std::setw(10) << speedup_str.str()
            << std::setw(12) << format_throughput(r.throughput_simd)
            << std::setw(12) << format_throughput(r.throughput_scalar)
            << "|\n";
    }

    // Percentile details
    std::cout
        << "+----------------------------------------------------------+\n"
        << "|  Percentile Breakdown (SIMD)                              |\n";

    for (const auto& r : results) {
        std::ostringstream line;
        line << "  " << format_size(r.buffer_size) << " / "
             << format_size(r.pattern_size) << ": "
             << "p50=" << format_time(r.simd_time.p50_us)
             << "  p95=" << format_time(r.simd_time.p95_us)
             << "  p99=" << format_time(r.simd_time.p99_us)
             << "  sigma=" << format_time(r.simd_time.stddev_us);

        std::string s = line.str();
        if (s.size() > 78) s = s.substr(0, 78);
        std::cout << "| " << s << std::string(78 - s.size(), ' ') << "|\n";
    }

    std::cout
        << "+==========================================================+\n";
}

void print_csv_report(const std::vector<BenchmarkCase>& results) {
    std::cout
        << "buffer_size,pattern_size,"
        << "simd_mean_us,simd_stddev_us,simd_min_us,simd_max_us,"
        << "simd_p50_us,simd_p95_us,simd_p99_us,"
        << "scalar_mean_us,scalar_stddev_us,scalar_min_us,scalar_max_us,"
        << "scalar_p50_us,scalar_p95_us,scalar_p99_us,"
        << "speedup,simd_throughput_mbps,scalar_throughput_mbps\n";

    for (const auto& r : results) {
        std::cout
            << r.buffer_size << ","
            << r.pattern_size << ","
            << r.simd_time.mean_us << ","
            << r.simd_time.stddev_us << ","
            << r.simd_time.min_us << ","
            << r.simd_time.max_us << ","
            << r.simd_time.p50_us << ","
            << r.simd_time.p95_us << ","
            << r.simd_time.p99_us << ","
            << r.scalar_time.mean_us << ","
            << r.scalar_time.stddev_us << ","
            << r.scalar_time.min_us << ","
            << r.scalar_time.max_us << ","
            << r.scalar_time.p50_us << ","
            << r.scalar_time.p95_us << ","
            << r.scalar_time.p99_us << ","
            << r.speedup << ","
            << r.throughput_simd << ","
            << r.throughput_scalar << "\n";
    }
}

void print_json_report(const Config& cfg,
                       const std::vector<BenchmarkCase>& results,
                       std::size_t peak_rss_kb) {
    auto local_cpu = detect_local_cpu();

    std::cout << "{\n"
        << "  \"version\": \"1.0\",\n"
        << "  \"simd_support\": {\n"
        << "    \"sse2\": " << (local_cpu.sse2 ? "true" : "false") << ",\n"
        << "    \"avx2\": " << (local_cpu.avx2 ? "true" : "false") << "\n"
        << "  },\n"
        << "  \"iterations\": " << cfg.iterations << ",\n"
        << "  \"warmup\": " << cfg.warmup_iterations << ",\n"
        << "  \"peak_rss_bytes\": " << (peak_rss_kb * 1024) << ",\n"
        << "  \"results\": [\n";

    for (std::size_t i = 0; i < results.size(); ++i) {
        const auto& r = results[i];
        std::cout
            << "    {\n"
            << "      \"buffer_size\": " << r.buffer_size << ",\n"
            << "      \"pattern_size\": " << r.pattern_size << ",\n"
            << "      \"simd\": {\n"
            << "        \"mean_us\": " << r.simd_time.mean_us << ",\n"
            << "        \"stddev_us\": " << r.simd_time.stddev_us << ",\n"
            << "        \"min_us\": " << r.simd_time.min_us << ",\n"
            << "        \"max_us\": " << r.simd_time.max_us << ",\n"
            << "        \"p50_us\": " << r.simd_time.p50_us << ",\n"
            << "        \"p95_us\": " << r.simd_time.p95_us << ",\n"
            << "        \"p99_us\": " << r.simd_time.p99_us << ",\n"
            << "        \"throughput_mbps\": " << r.throughput_simd << "\n"
            << "      },\n"
            << "      \"scalar\": {\n"
            << "        \"mean_us\": " << r.scalar_time.mean_us << ",\n"
            << "        \"stddev_us\": " << r.scalar_time.stddev_us << ",\n"
            << "        \"min_us\": " << r.scalar_time.min_us << ",\n"
            << "        \"max_us\": " << r.scalar_time.max_us << ",\n"
            << "        \"p50_us\": " << r.scalar_time.p50_us << ",\n"
            << "        \"p95_us\": " << r.scalar_time.p95_us << ",\n"
            << "        \"p99_us\": " << r.scalar_time.p99_us << ",\n"
            << "        \"throughput_mbps\": " << r.throughput_scalar << "\n"
            << "      },\n"
            << "      \"speedup\": " << r.speedup << "\n"
            << "    }" << (i + 1 < results.size() ? "," : "") << "\n";
    }

    std::cout
        << "  ]\n"
        << "}\n";
}

}  // namespace

// ============================================================================
// Main
// ============================================================================

int main(int argc, char* argv[]) {
    Config cfg;
    if (!parse_args(argc, argv, cfg)) {
        return 1;
    }

    std::size_t rss_before = read_rss_kb();

    std::cout << "Nocturne Differential Benchmark\n"
              << "------------------------------\n";

    auto local_cpu = detect_local_cpu();
    std::cout << "  CPU features: "
              << (local_cpu.sse2 ? "SSE2 " : "")
              << (local_cpu.avx2 ? "AVX2 " : "")
              << (!local_cpu.sse2 && !local_cpu.avx2 ? "Scalar only" : "")
              << "\n"
              << "  Buffer sizes: " << cfg.buffer_sizes.size() << " configs\n"
              << "  Pattern sizes: " << cfg.pattern_sizes.size() << " configs\n"
              << "  Total benchmarks: "
              << (cfg.buffer_sizes.size() * cfg.pattern_sizes.size()) << "\n"
              << "  Iterations: " << cfg.iterations
              << " (+ " << cfg.warmup_iterations << " warmup)\n"
              << "\n";

    // Run benchmarks
    std::vector<BenchmarkCase> results;
    results.reserve(cfg.buffer_sizes.size() * cfg.pattern_sizes.size());

    for (std::size_t buf_size : cfg.buffer_sizes) {
        for (std::size_t pat_size : cfg.pattern_sizes) {
            if (pat_size > buf_size) continue;

            std::cout << "  Benchmarking: " << format_size(buf_size)
                      << " buffer, " << format_size(pat_size) << " pattern... "
                      << std::flush;

            BenchmarkCase result = run_benchmark(cfg, buf_size, pat_size);
            results.push_back(result);

            std::cout << "done (speedup: " << std::fixed << std::setprecision(1)
                      << result.speedup << "x)\n";
        }
    }

    // Record peak memory
    std::size_t peak_rss = read_peak_rss_kb();
    std::size_t current_rss = read_rss_kb();

    // Output report
    std::cout << "\n";

    if (cfg.json_output) {
        print_json_report(cfg, results, peak_rss);
    } else if (cfg.csv_output) {
        print_csv_report(results);
    } else {
        print_text_report(cfg, results, peak_rss, current_rss);
    }

    // Write to file if requested
    if (!cfg.output_path.empty()) {
        std::ofstream out(cfg.output_path);
        if (!out.is_open()) {
            std::cerr << "Error: cannot open output file: " << cfg.output_path << "\n";
            return 1;
        }

        auto feat = detect_local_cpu();
        out << "Nocturne Differential Benchmark Report\n"
            << "========================================\n"
            << "SIMD: " << (feat.avx2 ? "AVX2" : (feat.sse2 ? "SSE2" : "Scalar")) << "\n"
            << "Iterations: " << cfg.iterations << "\n"
            << "Peak RSS: " << format_size(peak_rss * 1024) << "\n\n";

        out << std::left
            << std::setw(12) << "Buffer"
            << std::setw(12) << "Pattern"
            << std::setw(14) << "SIMD (mean)"
            << std::setw(14) << "Scalar (mean)"
            << std::setw(10) << "Speedup"
            << std::setw(14) << "SIMD MB/s"
            << std::setw(14) << "Scalar MB/s"
            << "\n";

        out << std::string(90, '-') << "\n";

        for (const auto& r : results) {
            std::ostringstream spd;
            spd << std::fixed << std::setprecision(1) << r.speedup << "x";

            out << std::left
                << std::setw(12) << format_size(r.buffer_size)
                << std::setw(12) << format_size(r.pattern_size)
                << std::setw(14) << format_time(r.simd_time.mean_us)
                << std::setw(14) << format_time(r.scalar_time.mean_us)
                << std::setw(10) << spd.str()
                << std::setw(14) << format_throughput(r.throughput_simd)
                << std::setw(14) << format_throughput(r.throughput_scalar)
                << "\n";
        }

        std::cout << "Report written to " << cfg.output_path << "\n";
    }

    return 0;
}
