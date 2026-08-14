#include "nocturne/tui_monitor.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <unistd.h>

namespace nocturne {

// ── ANSI helpers ───────────────────────────────────────────────

namespace {

// Escape-sequence builders
constexpr const char* kClearLine   = "\r\033[2K";
constexpr const char* kMoveUp      = "\033[1A";
constexpr const char* kResetColor  = "\033[0m";
constexpr const char* kBoldGreen   = "\033[1;32m";
constexpr const char* kCyan        = "\033[36m";
constexpr const char* kDim         = "\033[2m";
constexpr const char* kBoldYellow  = "\033[1;33m";

// Format elapsed seconds as HH:MM:SS or MM:SS.
std::string format_elapsed(double seconds) {
    auto total = static_cast<int>(seconds);
    int h = total / 3600;
    int m = (total % 3600) / 60;
    int s = total % 60;

    char buf[32];
    if (h > 0) {
        std::snprintf(buf, sizeof(buf), "%d:%02d:%02d", h, m, s);
    } else {
        std::snprintf(buf, sizeof(buf), "%d:%02d", m, s);
    }
    return buf;
}

// Format files-per-second with one decimal.
std::string format_speed(double fps) {
    char buf[32];
    if (fps >= 1000.0) {
        std::snprintf(buf, sizeof(buf), "%.0f", fps);
    } else {
        std::snprintf(buf, sizeof(buf), "%.1f", fps);
    }
    return buf;
}

// Truncate a string from the left to fit `max` characters.
std::string ellipsis_left(const std::string& s, std::size_t max) {
    if (s.size() <= max) return s;
    return "..." + s.substr(s.size() - (max - 3));
}

bool is_terminal() {
    return isatty(STDOUT_FILENO) != 0;
}

}  // namespace

// ── TuiMonitor implementation ──────────────────────────────────

TuiMonitor::TuiMonitor() = default;
TuiMonitor::~TuiMonitor() = default;

void TuiMonitor::start(std::size_t estimated_total) {
    if (!is_terminal()) {
        // Non-TTY: just print a plain message.
        std::fputs("Starting scan...\n", stdout);
        return;
    }
    total_estimated_ = estimated_total;
    current_count_ = 0;
    current_file_.clear();
    start_time_ = std::chrono::steady_clock::now();
    last_render_ = start_time_;
    started_ = true;
    finished_ = false;
    render();
}

void TuiMonitor::update(std::size_t current_count, std::string_view current_file) {
    current_count_ = current_count;
    current_file_ = std::string(current_file);

    if (!started_ || !is_terminal()) return;

    // Throttle rendering to avoid excessive I/O.
    auto now = std::chrono::steady_clock::now();
    auto since_last = std::chrono::duration_cast<std::chrono::milliseconds>(
                          now - last_render_)
                          .count();
    if (since_last < kMinRenderIntervalMs && current_count != total_estimated_) {
        return;
    }
    last_render_ = now;
    render();
}

void TuiMonitor::finish() {
    finished_ = true;
    if (!started_) return;

    // Final render — move up to overwrite the progress lines, then print
    // the summary.
    if (is_terminal()) {
        std::fputs(kMoveUp, stdout);
        std::fputs(kClearLine, stdout);
        std::fputs(kMoveUp, stdout);
        std::fputs(kClearLine, stdout);
        std::fputs(kMoveUp, stdout);
        std::fputs(kClearLine, stdout);

        auto elapsed = std::chrono::duration<double>(
                           std::chrono::steady_clock::now() - start_time_)
                           .count();
        double speed = (elapsed > 0.0)
                           ? static_cast<double>(current_count_) / elapsed
                           : 0.0;

        std::fprintf(stdout, "%s ✓ Scan complete — %zu files in %s (%s files/sec)%s\n",
                     kBoldGreen,
                     current_count_,
                     format_elapsed(elapsed).c_str(),
                     format_speed(speed).c_str(),
                     kResetColor);
        std::fflush(stdout);
    } else {
        std::printf("Scan complete — %zu files.\n", current_count_);
    }
}

std::size_t TuiMonitor::file_count() const noexcept {
    return current_count_;
}

bool TuiMonitor::is_finished() const noexcept {
    return finished_;
}

// ── Private: render one frame ──────────────────────────────────

void TuiMonitor::render() {
    if (!is_terminal()) return;

    auto now = std::chrono::steady_clock::now();
    double elapsed =
        std::chrono::duration<double>(now - start_time_).count();
    double speed = (elapsed > 0.0)
                       ? static_cast<double>(current_count_) / elapsed
                       : 0.0;

    // Move up to overwrite previous frame (3 lines: bar, file, stats).
    std::fputs(kMoveUp, stdout);
    std::fputs(kClearLine, stdout);
    std::fputs(kMoveUp, stdout);
    std::fputs(kClearLine, stdout);
    std::fputs(kMoveUp, stdout);
    std::fputs(kClearLine, stdout);

    // Line 1: Progress bar
    double pct = 0.0;
    if (total_estimated_ > 0) {
        pct = static_cast<double>(current_count_) /
              static_cast<double>(total_estimated_);
        pct = std::min(pct, 1.0);
    }

    int filled = (total_estimated_ > 0)
                     ? static_cast<int>(pct * kBarWidth)
                     : 0;
    int empty = kBarWidth - filled;

    std::fprintf(stdout, "%sProgress: %s[", kBoldGreen, kResetColor);
    for (int i = 0; i < filled; ++i) std::fputc('=', stdout);
    for (int i = 0; i < empty; ++i)  std::fputc('-', stdout);
    if (total_estimated_ > 0) {
        std::fprintf(stdout, "]%s %d%%%s", kBoldGreen,
                     static_cast<int>(pct * 100.0), kResetColor);
    } else {
        std::fprintf(stdout, "]%s  ??%% %s", kDim, kResetColor);
    }

    // Line 2: Current file
    std::string file_display =
        current_file_.empty()
            ? "(starting)"
            : ellipsis_left(current_file_, 70);
    std::fprintf(stdout, "\n%s   %s%s%s", kCyan, kResetColor,
                 file_display.c_str(), kResetColor);

    // Line 3: Stats
    std::fprintf(stdout, "\n%s   %zu files | %s elapsed | %s files/sec%s",
                 kDim,
                 current_count_,
                 format_elapsed(elapsed).c_str(),
                 format_speed(speed).c_str(),
                 kResetColor);

    std::fflush(stdout);
}

}  // namespace nocturne
