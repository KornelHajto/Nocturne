#pragma once

// ============================================================================
// Platform Detection — central header for cross-platform compilation
// ============================================================================

#if defined(_WIN32) || defined(_WIN64)
    #define NOCTURNE_PLATFORM_WINDOWS 1
#elif defined(__APPLE__) && defined(__MACH__)
    #include <TargetConditionals.h>
    #define NOCTURNE_PLATFORM_MACOS 1
#elif defined(__linux__)
    #define NOCTURNE_PLATFORM_LINUX 1
#else
    #error "Unsupported platform"
#endif

// Compiler detection
#if defined(_MSC_VER)
    #define NOCTURNE_COMPILER_MSVC 1
#elif defined(__clang__)
    #define NOCTURNE_COMPILER_CLANG 1
#elif defined(__GNUC__)
    #define NOCTURNE_COMPILER_GCC 1
#endif

// SIMD feature detection (unified across compilers)
// SSE2
#if defined(__SSE2__) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2) || defined(_M_X64)
    #define NOCTURNE_HAS_SSE2 1
#endif

// AVX2
#if defined(__AVX2__) || defined(_M_AVX2)
    #define NOCTURNE_HAS_AVX2 1
#endif
