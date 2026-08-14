#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

namespace nocturne {

/// ANSI-based terminal UI monitor for real-time scan progress.
///
/// Displays a progress bar, file count, current file, elapsed time,
/// and scan speed (files/sec) using raw ANSI escape codes.
///
/// Usage:
///   TuiMonitor monitor;
///   monitor.start(estimated_total);
///   // ... during scan:
///   monitor.update(processed, current_file);
///   // ... after scan:
///   monitor.finish();
class TuiMonitor {
public:
    TuiMonitor();
    ~TuiMonitor();

    TuiMonitor(const TuiMonitor&) = delete;
    TuiMonitor& operator=(const TuiMonitor&) = delete;
    TuiMonitor(TuiMonitor&&) = delete;
    TuiMonitor& operator=(TuiMonitor&&) = delete;

    /// Begin monitoring.  Pass 0 if total file count is unknown.
    void start(std::size_t estimated_total = 0);

    /// Update progress: current file count and the path being scanned.
    void update(std::size_t current_count, std::string_view current_file);

    /// Called when scanning is complete.  Prints a final summary line.
    void finish();

    /// Return total files processed so far.
    std::size_t file_count() const noexcept;

    /// Return true if finish() has been called.
    bool is_finished() const noexcept;

private:
    void render();

    std::chrono::steady_clock::time_point start_time_{};
    std::chrono::steady_clock::time_point last_render_{};

    std::size_t total_estimated_{0};
    std::size_t current_count_{0};
    std::string current_file_;
    bool started_{false};
    bool finished_{false};

    static constexpr int kBarWidth = 40;
    static constexpr int kMinRenderIntervalMs = 80;
};

}  // namespace nocturne
