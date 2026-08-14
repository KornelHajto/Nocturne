/**
 * @file logger.cpp
 * @brief Structured logging system implementation for Nocturne
 *
 * Provides thread-safe, zero-allocation logging with:
 * - Log levels: TRACE, DEBUG, INFO, WARN, ERROR, FATAL
 * - Structured output: [timestamp] LEVEL [component] message
 * - Runtime-configurable minimum log level
 * - Stack-buffered output (zero heap allocation)
 * - Recursive mutex for safe reentrant logging
 */

#include "nocturne/logger.h"
#include <mutex>
#include <cstdio>
#include <ctime>

namespace nocturne {

// The Logger is implemented as a header-only singleton with inline methods.
// This translation unit ensures the logger symbol is available for linking
// and provides a single compilation unit for any future non-inline helpers.

} // namespace nocturne
