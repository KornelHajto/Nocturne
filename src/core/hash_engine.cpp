#include "nocturne/hash_engine.h"

#include <cstdio>
#include <cstring>

namespace nocturne {

// ============================================================================
// SHA-256 Implementation (FIPS 180-4)
// ============================================================================

namespace {

constexpr uint32_t kSha256Init[8] = {
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
};

constexpr uint32_t kK[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

constexpr uint32_t rotr(uint32_t x, unsigned n) {
    return (x >> n) | (x << (32 - n));
}

constexpr uint32_t ch(uint32_t x, uint32_t y, uint32_t z) { return (x & y) ^ (~x & z); }
constexpr uint32_t maj(uint32_t x, uint32_t y, uint32_t z) { return (x & y) ^ (x & z) ^ (y & z); }
constexpr uint32_t sig0(uint32_t x) { return rotr(x, 2) ^ rotr(x, 13) ^ rotr(x, 22); }
constexpr uint32_t sig1(uint32_t x) { return rotr(x, 6) ^ rotr(x, 11) ^ rotr(x, 25); }
constexpr uint32_t gam0(uint32_t x) { return rotr(x, 7) ^ rotr(x, 18) ^ (x >> 3); }
constexpr uint32_t gam1(uint32_t x) { return rotr(x, 17) ^ rotr(x, 19) ^ (x >> 10); }

constexpr uint32_t load_be32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
           (uint32_t(p[2]) << 8)  |  uint32_t(p[3]);
}

constexpr void store_be32(uint8_t* p, uint32_t v) {
    p[0] = uint8_t(v >> 24); p[1] = uint8_t(v >> 16);
    p[2] = uint8_t(v >> 8);  p[3] = uint8_t(v);
}

void sha256_transform(uint32_t state[8], const uint8_t block[64]) {
    uint32_t W[64];
    for (int i = 0; i < 16; ++i) W[i] = load_be32(block + 4 * i);
    for (int i = 16; i < 64; ++i) W[i] = gam1(W[i-2]) + W[i-7] + gam0(W[i-15]) + W[i-16];

    uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint32_t e = state[4], f = state[5], g = state[6], h = state[7];

    for (int i = 0; i < 64; ++i) {
        uint32_t T1 = h + sig1(e) + ch(e, f, g) + kK[i] + W[i];
        uint32_t T2 = sig0(a) + maj(a, b, c);
        h = g; g = f; f = e; e = d + T1;
        d = c; c = b; b = a; a = T1 + T2;
    }

    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
}

}  // namespace

std::array<uint8_t, 32> sha256(std::span<const uint8_t> data) {
    uint32_t state[8];
    std::memcpy(state, kSha256Init, sizeof(state));

    const uint8_t* p = data.data();
    std::size_t remaining = data.size();

    while (remaining >= 64) {
        sha256_transform(state, p);
        p += 64;
        remaining -= 64;
    }

    // Padding.
    uint8_t buf[128];
    std::memcpy(buf, p, remaining);
    buf[remaining] = 0x80;

    const std::size_t total_bits = data.size() * 8;

    if (remaining < 56) {
        std::memset(buf + remaining + 1, 0, 55 - remaining);
        store_be32(buf + 56, uint32_t(total_bits >> 32));
        store_be32(buf + 60, uint32_t(total_bits));
        sha256_transform(state, buf);
    } else {
        std::memset(buf + remaining + 1, 0, 63 - remaining);
        sha256_transform(state, buf);
        std::memset(buf, 0, 56);
        store_be32(buf + 56, uint32_t(total_bits >> 32));
        store_be32(buf + 60, uint32_t(total_bits));
        sha256_transform(state, buf);
    }

    std::array<uint8_t, 32> digest;
    for (int i = 0; i < 8; ++i) store_be32(digest.data() + 4 * i, state[i]);
    return digest;
}

// ============================================================================
// MurmurHash3 32-bit (Austin Appleby, public domain)
// ============================================================================

namespace {

constexpr uint32_t fmix32(uint32_t h) {
    h ^= h >> 16;  h *= 0x85ebca6b;
    h ^= h >> 13;  h *= 0xc2b2ae35;
    h ^= h >> 16;
    return h;
}

}  // namespace

uint32_t murmur3_32(std::span<const uint8_t> data, uint32_t seed) {
    const uint8_t* p = data.data();
    const std::size_t n = data.size();
    uint32_t h = seed;
    const std::size_t nblocks = n / 4;

    for (std::size_t i = 0; i < nblocks; ++i) {
        uint32_t k;
        std::memcpy(&k, p + i * 4, 4);
        k *= 0xcc9e2d51;  k = (k << 15) | (k >> 17);  k *= 0x1b873593;
        h ^= k;  h = (h << 13) | (h >> 19);  h = h * 5 + 0xe6546b64;
    }

    const uint8_t* tail = p + nblocks * 4;
    uint32_t k1 = 0;
    switch (n & 3) {
        case 3: k1 ^= uint32_t(tail[2]) << 16; [[fallthrough]];
        case 2: k1 ^= uint32_t(tail[1]) << 8;  [[fallthrough]];
        case 1: k1 ^= uint32_t(tail[0]);
                k1 *= 0xcc9e2d51;  k1 = (k1 << 15) | (k1 >> 17);  k1 *= 0x1b873593;
                h ^= k1;
    }

    h ^= uint32_t(n);
    h = fmix32(h);
    return h;
}

// ============================================================================
// File Hashing (streaming)
// ============================================================================

std::array<uint8_t, 32> sha256_file(const char* path) {
    std::FILE* f = std::fopen(path, "rb");
    if (!f) return {};

    uint32_t state[8];
    std::memcpy(state, kSha256Init, sizeof(state));

    uint8_t buf[65536];
    std::size_t buffered = 0;
    std::size_t total_bytes = 0;

    for (;;) {
        std::size_t nread = std::fread(buf + buffered, 1, sizeof(buf) - buffered, f);
        buffered += nread;

        // Process complete 64-byte blocks.
        const uint8_t* p = buf;
        while (buffered >= 64) {
            sha256_transform(state, p);
            p += 64;
            buffered -= 64;
            total_bytes += 64;
        }

        // Move partial block to front.
        if (p != buf && buffered > 0) std::memmove(buf, p, buffered);

        if (nread == 0) break;
    }

    std::fclose(f);

    total_bytes += buffered;
    const std::size_t total_bits = total_bytes * 8;

    // Pad.
    buf[buffered] = 0x80;
    if (buffered < 56) {
        std::memset(buf + buffered + 1, 0, 55 - buffered);
        store_be32(buf + 56, uint32_t(total_bits >> 32));
        store_be32(buf + 60, uint32_t(total_bits));
        sha256_transform(state, buf);
    } else {
        std::memset(buf + buffered + 1, 0, 63 - buffered);
        sha256_transform(state, buf);
        std::memset(buf, 0, 56);
        store_be32(buf + 56, uint32_t(total_bits >> 32));
        store_be32(buf + 60, uint32_t(total_bits));
        sha256_transform(state, buf);
    }

    std::array<uint8_t, 32> digest;
    for (int i = 0; i < 8; ++i) store_be32(digest.data() + 4 * i, state[i]);
    return digest;
}

// ============================================================================
// Hex Conversion
// ============================================================================

std::array<char, 64> sha256_to_hex(const std::array<uint8_t, 32>& digest) {
    constexpr char kHex[] = "0123456789abcdef";
    std::array<char, 64> hex;
    for (int i = 0; i < 32; ++i) {
        hex[i * 2]     = kHex[digest[i] >> 4];
        hex[i * 2 + 1] = kHex[digest[i] & 0x0f];
    }
    return hex;
}

}  // namespace nocturne
