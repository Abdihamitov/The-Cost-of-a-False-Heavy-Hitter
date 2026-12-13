#pragma once
#include <cstdint>
#include <cstddef>
#include <cmath>
#include <algorithm>
#include <vector>

static inline uint64_t mix64(uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

static inline uint64_t row_seed(uint64_t base, int row) {
    return mix64(base + 0x9E3779B97F4A7C15ULL * static_cast<uint64_t>(row + 1));
}

static inline uint32_t hash_key(uint32_t key, uint64_t seed, uint32_t mask) {
    return static_cast<uint32_t>(mix64((static_cast<uint64_t>(key) << 32) ^ seed) >> 32) & mask;
}

static inline int sign_of(uint32_t key, uint64_t base, int row) {
    uint64_t h = mix64((static_cast<uint64_t>(key) << 32) ^ row_seed(base ^ 0xA5A5A5A5A5A5A5A5ULL, row));
    return (h >> 63) ? 1 : -1;
}

static inline uint8_t hk_fingerprint(uint32_t key, uint64_t base, int row) {
    uint64_t seed = row_seed(base, row);
    uint32_t h = static_cast<uint32_t>(mix64((static_cast<uint64_t>(key) << 32) ^ (seed ^ 0x5DEECE66DULL)) >> 24);
    uint8_t fp = static_cast<uint8_t>(h);
    return fp == 0 ? 1 : fp;
}

struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed ? seed : 0x9E3779B97F4A7C15ULL) {}
    uint64_t next() {
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        return s * 2685821657736338717ULL;
    }
    double uniform() {
        return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0);
    }
    uint32_t below(uint32_t n) {
        return static_cast<uint32_t>((next() >> 32) % n);
    }
};
