# platform.cmake — Cross-platform detection for Nocturne
#
# Include this module in the top-level CMakeLists.txt after the project()
# call to set platform-specific variables:
#
#   include(cmake/platform.cmake)
#
# Sets the following variables:
#   NOCTURNE_PLATFORM_NAME      "linux" | "macos" | "windows" | "unknown"
#   NOCTURNE_PLATFORM_LINUX     TRUE / FALSE
#   NOCTURNE_PLATFORM_MACOS     TRUE / FALSE
#   NOCTURNE_PLATFORM_WINDOWS   TRUE / FALSE
#   NOCTURNE_HAS_SSE2           TRUE / FALSE
#   NOCTURNE_HAS_AVX2           TRUE / FALSE
#   NOCTURNE_HAS_NEON           TRUE / FALSE
#   NOCTURNE_HAS_SANITIZERS     TRUE / FALSE (ASAN + UBSAN)

include(CheckCXXCompilerFlag)

# ── Platform identification ────────────────────────────────────

set(NOCTURNE_PLATFORM_NAME "unknown")
set(NOCTURNE_PLATFORM_LINUX FALSE)
set(NOCTURNE_PLATFORM_MACOS FALSE)
set(NOCTURNE_PLATFORM_WINDOWS FALSE)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(NOCTURNE_PLATFORM_NAME "linux")
    set(NOCTURNE_PLATFORM_LINUX TRUE)
elseif(APPLE)
    set(NOCTURNE_PLATFORM_NAME "macos")
    set(NOCTURNE_PLATFORM_MACOS TRUE)
elseif(WIN32)
    set(NOCTURNE_PLATFORM_NAME "windows")
    set(NOCTURNE_PLATFORM_WINDOWS TRUE)
endif()

message(STATUS "Nocturne platform: ${NOCTURNE_PLATFORM_NAME}")

# ── SIMD detection ─────────────────────────────────────────────

set(NOCTURNE_HAS_SSE2 FALSE)
set(NOCTURNE_HAS_AVX2 FALSE)
set(NOCTURNE_HAS_NEON FALSE)

# x86-64 SIMD (Linux, macOS Intel, Windows)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "(x86_64|AMD64|amd64)")
    check_cxx_compiler_flag("-msse2" NOCTURNE_SSE2_FLAG)
    if(NOCTURNE_SSE2_FLAG)
        set(NOCTURNE_HAS_SSE2 TRUE)
    endif()

    check_cxx_compiler_flag("-mavx2" NOCTURNE_AVX2_FLAG)
    if(NOCTURNE_AVX2_FLAG)
        set(NOCTURNE_HAS_AVX2 TRUE)
    endif()
endif()

# ARM64 SIMD (macOS Apple Silicon, Linux aarch64, Windows ARM64)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "(arm64|aarch64|ARM64)")
    set(NOCTURNE_HAS_NEON TRUE)
endif()

message(STATUS "SIMD — SSE2: ${NOCTURNE_HAS_SSE2}  AVX2: ${NOCTURNE_HAS_AVX2}  NEON: ${NOCTURNE_HAS_NEON}")

# ── Sanitizer availability ─────────────────────────────────────

set(NOCTURNE_HAS_SANITIZERS FALSE)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    if(NOCTURNE_PLATFORM_LINUX OR NOCTURNE_PLATFORM_MACOS)
        set(NOCTURNE_HAS_SANITIZERS TRUE)
    elseif(NOCTURNE_PLATFORM_WINDOWS)
        check_cxx_compiler_flag("/fsanitize=address" NOCTURNE_MSVC_ASAN)
        if(NOCTURNE_MSVC_ASAN)
            set(NOCTURNE_HAS_SANITIZERS TRUE)
        endif()
    endif()
endif()

message(STATUS "Sanitizers available: ${NOCTURNE_HAS_SANITIZERS}")
