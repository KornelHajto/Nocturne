cmake_minimum_required(VERSION 3.20)
project(nocturne LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── Sanitizer flags (GCC/Clang only) ──────────────────────────
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    if(NOT MSVC)
        add_compile_options(-fsanitize=address -fsanitize=undefined)
        add_link_options(-fsanitize=address -fsanitize=undefined)
    endif()
endif()

find_package(Threads REQUIRED)

# ── Platform-specific link libraries ───────────────────────────
set(NOCTURNE_PLATFORM_LIBS Threads::Threads)
if(WIN32)
    # No extra libs needed — CreateFile/MapViewOfFile are in kernel32
endif()

# ── Main executable ────────────────────────────────────────────
add_executable(nocturne
    src/main.cpp
    src/cli/arg_parser.cpp
    src/core/hash_engine.cpp
    src/core/dir_crawler.cpp
    src/core/stream_reader.cpp
    src/core/pe_parser.cpp
    src/core/xvirus_loader.cpp
    src/db/ndb.cpp
    src/db/bloom_filter.cpp
    src/signatures/simd_matcher.cpp
)

target_include_directories(nocturne PRIVATE include)
target_link_libraries(nocturne PRIVATE ${NOCTURNE_PLATFORM_LIBS})

# ── SIMD acceleration (platform-aware) ─────────────────────────
if(MSVC)
    # MSVC: /arch:SSE2 is default on x64; /arch:AVX2 enables AVX2
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag("/arch:AVX2" HAS_MSVC_AVX2)
    if(HAS_MSVC_AVX2)
        target_compile_options(nocturne PRIVATE /arch:AVX2)
    endif()
else()
    # GCC/Clang
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag("-msse2" HAS_SSE2)
    if(HAS_SSE2)
        target_compile_options(nocturne PRIVATE -msse2)
    endif()
    check_cxx_compiler_flag("-mavx2" HAS_AVX2)
    if(HAS_AVX2)
        target_compile_options(nocturne PRIVATE -mavx2)
    endif()
endif()

# ── corpus_ingest tool ─────────────────────────────────────────
add_executable(corpus_ingest
    tools/corpus_ingest.cpp
    src/core/hash_engine.cpp
    src/core/dir_crawler.cpp
    src/core/stream_reader.cpp
    src/db/ndb.cpp
)
target_include_directories(corpus_ingest PRIVATE include)
target_link_libraries(corpus_ingest PRIVATE ${NOCTURNE_PLATFORM_LIBS})

# ── Tests ──────────────────────────────────────────────────────
option(NOCTURNE_BUILD_TESTS "Build test suite" OFF)
if(NOCTURNE_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    enable_testing()

    add_executable(nocturne_tests
        tests/test_version.cpp
        tests/test_arg_parser.cpp
        src/cli/arg_parser.cpp
    )
    target_include_directories(nocturne_tests PRIVATE include src/cli)

    target_link_libraries(nocturne_tests PRIVATE GTest::gtest_main Threads::Threads)

    include(GoogleTest)
    gtest_discover_tests(nocturne_tests)
endif()
