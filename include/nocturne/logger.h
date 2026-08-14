#pragma once

/**
 * @file logger.h
 * @brief Structured logging system for Nocturne
 *
 * Thread-safe, zero-allocation hot path logging with configurable levels.
 * Output format: TIMESTAMP LEVEL [component] message
 *
 * Usage:
 *   NOC_LOG_INFO("main", "Engine started with {} rules", rule_count);
 *   NOC_LOG_WARN("scanner", "File too large: {} bytes", size);
 */

#include <mutex>
#include <string>
#include <string_view>
#include <cstdio>

namespace nocturne {

/**
 * @brief Log severity levels
 */
enum class LogLevel : int {
    TRACE = 0,
    DEBUG = 1,
    INFO  = 2,
    WARN  = 3,
    ERROR = 4,
    FATAL = 5
};

/**
 * @brief Convert log level to short string
 */
constexpr const char* log_level_str(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::TRACE: return "TRACE";
        case LogLevel::DEBUG: return "DEBUG";
        case LogLevel::INFO:  return "INFO ";
        case LogLevel::WARN:  return "WARN ";
        case LogLevel::ERROR: return "ERROR";
        case LogLevel::FATAL: return "FATAL";
        default:              return "?????";
    }
}

/**
 * @brief Thread-safe structured logger
 *
 * Outputs to stderr with format: [timestamp] LEVEL [component] message
 * Uses a recursive mutex to allow logging within log handlers.
 */
class Logger {
public:
    /**
     * @brief Get singleton logger instance
     */
    static Logger& instance() {
        static Logger inst;
        return inst;
    }

    /**
     * @brief Set minimum log level
     */
    void set_level(LogLevel level) noexcept {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        min_level_ = level;
    }

    /**
     * @brief Get current minimum log level
     */
    LogLevel get_level() const noexcept {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        return min_level_;
    }

    /**
     * @brief Log a message at the specified level
     * @param level   Severity level
     * @param component Component/module name
     * @param message Message string (no format placeholders needed)
     */
    void log(LogLevel level, std::string_view component, std::string_view message) {
        if (level < min_level_) return;
        write_log(level, component, message);
    }

    /**
     * @brief Log with printf-style formatting
     */
    template<typename... Args>
    void logf(LogLevel level, std::string_view component, const char* fmt, Args... args) {
        if (level < min_level_) return;

        // Format to stack buffer (zero-allocation in hot path)
        char buf[1024];
        int len = std::snprintf(buf, sizeof(buf), fmt, args...);
        if (len < 0) return;
        if (static_cast<size_t>(len) >= sizeof(buf)) len = sizeof(buf) - 1;

        write_log(level, component, std::string_view(buf, len));
    }

private:
    Logger() : min_level_(LogLevel::INFO) {}

    /**
     * @brief Write formatted log line to stderr
     */
    void write_log(LogLevel level, std::string_view component, std::string_view message) {
        // Get timestamp (YYYY-MM-DD HH:MM:SS)
        char ts[20];
        std::time_t now = std::time(nullptr);
        std::tm* tm = std::localtime(&now);
        std::snprintf(ts, sizeof(ts), "%04d-%02d-%02d %02d:%02d:%02d",
                       tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
                       tm->tm_hour, tm->tm_min, tm->tm_sec);

        std::lock_guard<std::recursive_mutex> lock(mutex_);
        std::fprintf(stderr, "[%s] %s [%.*s] %.*s\n",
                     ts,
                     log_level_str(level),
                     static_cast<int>(component.size()), component.data(),
                     static_cast<int>(message.size()), message.data());
        std::fflush(stderr);
    }

    LogLevel min_level_;
    std::recursive_mutex mutex_;
};

// ── Convenience macros ─────────────────────────────────────────

/**
 * @brief Internal log macro - checks level before calling logger
 */
#define NOC_LOG(level, component, msg) \
    do { \
        if (nocturne::Logger::instance().get_level() <= (level)) { \
            nocturne::Logger::instance().log(level, component, msg); \
        } \
    } while(0)

/**
 * @brief Internal log macro with printf-style formatting
 */
#define NOC_LOGF(level, component, fmt, ...) \
    do { \
        if (nocturne::Logger::instance().get_level() <= (level)) { \
            nocturne::Logger::instance().logf(level, component, fmt, __VA_ARGS__); \
        } \
    } while(0)

// ── Level-specific macros ──────────────────────────────────────

#define NOC_TRACE(component, msg) NOC_LOG(nocturne::LogLevel::TRACE, component, msg)
#define NOC_DEBUG(component, msg) NOC_LOG(nocturne::LogLevel::DEBUG, component, msg)
#define NOC_INFO(component, msg)  NOC_LOG(nocturne::LogLevel::INFO,  component, msg)
#define NOC_WARN(component, msg)  NOC_LOG(nocturne::LogLevel::WARN,  component, msg)
#define NOC_ERROR(component, msg) NOC_LOG(nocturne::LogLevel::ERROR, component, msg)
#define NOC_FATAL(component, msg) NOC_LOG(nocturne::LogLevel::FATAL, component, msg)

// ── Formatted variants ─────────────────────────────────────────

#define NOC_TRACE_F(component, fmt, ...) NOC_LOGF(nocturne::LogLevel::TRACE, component, fmt, __VA_ARGS__)
#define NOC_DEBUG_F(component, fmt, ...) NOC_LOGF(nocturne::LogLevel::DEBUG, component, fmt, __VA_ARGS__)
#define NOC_INFO_F(component, fmt, ...)  NOC_LOGF(nocturne::LogLevel::INFO,  component, fmt, __VA_ARGS__)
#define NOC_WARN_F(component, fmt, ...)  NOC_LOGF(nocturne::LogLevel::WARN,  component, fmt, __VA_ARGS__)
#define NOC_ERROR_F(component, fmt, ...) NOC_LOGF(nocturne::LogLevel::ERROR, component, fmt, __VA_ARGS__)
#define NOC_FATAL_F(component, fmt, ...) NOC_LOGF(nocturne::LogLevel::FATAL, component, fmt, __VA_ARGS__)

} // namespace nocturne
