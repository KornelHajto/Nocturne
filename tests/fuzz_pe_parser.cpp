// tests/fuzz_pe_parser.cpp — libFuzzer harness for Nocturne PE parser
//
// Build with libFuzzer (clang):
//   clang++ -std=c++20 -g -O1 -fsanitize=fuzzer,address,undefined \
//       -I include \
//       src/core/pe_parser.cpp src/core/stream_reader.cpp \
//       tests/fuzz_pe_parser.cpp -o fuzz_pe_parser
//
// Build without libFuzzer (standalone test driver):
//   g++ -std=c++20 -g -O1 -fsanitize=address,undefined \
//       -I include \
//       src/core/pe_parser.cpp src/core/stream_reader.cpp \
//       tests/fuzz_pe_parser.cpp -o fuzz_pe_parser_test
//
// Run:
//   ./fuzz_pe_parser                    # basic fuzzing
//   ./fuzz_pe_parser corpus/            # with seed corpus
//   ./fuzz_pe_parser -max_total_time=60 # time-limited run

#include "nocturne/pe_parser.h"
#include "nocturne/stream_reader.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

static int fuzz_one_input(const uint8_t* data, size_t size) {
    // Minimum meaningful size: DOS header is 64 bytes.
    if (size < 64) return 0;

    // Write fuzzer-provided bytes to a temporary file.
    // StreamReader requires an mmap-backed file.
    char tmp_path[] = "/tmp/fuzz_pe_XXXXXX";
    int fd = mkstemp(tmp_path);
    if (fd < 0) return 0;

    ssize_t written = 0;
    while (static_cast<size_t>(written) < size) {
        ssize_t chunk = write(fd, data + written, size - written);
        if (chunk <= 0) break;
        written += chunk;
    }
    close(fd);

    if (static_cast<size_t>(written) != size) {
        unlink(tmp_path);
        return 0;
    }

    // Parse the fuzzer-provided data as a PE file.
    try {
        nocturne::StreamReader reader(tmp_path);
        nocturne::PeParser parser;
        (void)parser.parse(reader);  // Intentionally ignore return; we want
                                      // to exercise all code paths.
    } catch (...) {
        // Intentionally swallow exceptions — libFuzzer catches
        // sanitizer-reported issues, not C++ exceptions.
    }

    unlink(tmp_path);
    return 0;
}

// libFuzzer entry point (when built with -fsanitize=fuzzer).
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    return fuzz_one_input(data, size);
}

// Standalone test driver (when libFuzzer is not available).
#ifndef FUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION
int main(int argc, char* argv[]) {
    // If given file arguments, fuzz each one; otherwise use a minimal seed.
    if (argc > 1) {
        for (int i = 1; i < argc; ++i) {
            FILE* f = fopen(argv[i], "rb");
            if (!f) { fprintf(stderr, "Cannot open: %s\n", argv[i]); continue; }
            fseek(f, 0, SEEK_END);
            long sz = ftell(f);
            fseek(f, 0, SEEK_SET);
            if (sz <= 0) { fclose(f); continue; }
            auto* buf = new uint8_t[sz];
            size_t nread = fread(buf, 1, sz, f);
            fclose(f);
            fuzz_one_input(buf, nread);
            delete[] buf;
        }
    } else {
        // Minimal PE-like seed to smoke-test the harness.
        uint8_t seed[128] = {};
        seed[0] = 0x4D;  // 'M'
        seed[1] = 0x5A;  // 'Z'
        fuzz_one_input(seed, sizeof(seed));
    }
    return 0;
}
#endif
