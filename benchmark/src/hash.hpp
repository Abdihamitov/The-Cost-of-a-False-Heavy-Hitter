#pragma once
#include <cstdint>
#include <cstddef>

static inline uint64_t mix64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

static inline uint64_t mix32(uint32_t x) {
    uint32_t h = x;
    h ^= h >> 16;
    h *= 0x7feb352dU;
    h ^= h >> 15;
    h *= 0x846ca68bU;
    h ^= h >> 16;
    return (uint64_t)h;
}

static inline uint64_t row_seed(uint64_t seed, int row) {
    return mix64(seed + 0x9e3779b97f4a7c15ULL * (uint64_t)(row + 1));
}

static inline uint64_t hash_row(uint32_t key, uint64_t seed, int row) {
    return mix64((uint64_t)key ^ row_seed(seed, row));
}

static inline uint64_t hash_row32(uint32_t key, uint64_t seed, int row) {
    return mix32(key ^ (uint32_t)row_seed(seed, row));
}

static inline uint32_t cell_of(uint64_t h, uint32_t w) {
    return (uint32_t)(h % (uint64_t)w);
}

static inline uint8_t fingerprint_of(uint64_t h) {
    return (uint8_t)(h >> 56);
}

static inline int sign_of(uint64_t h) {
    return ((h >> 63) & 1ULL) ? -1 : 1;
}
