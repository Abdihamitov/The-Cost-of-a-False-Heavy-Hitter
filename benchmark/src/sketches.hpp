#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
#include <algorithm>
#include <cmath>
#include "hash.hpp"

struct SketchStats {
    size_t memory_bytes = 0;
    uint64_t updates = 0;
};

class CMS {
public:
    int d;
    uint32_t w;
    uint64_t seed;
    std::vector<uint32_t> c;

    CMS(int d_, uint32_t w_, uint64_t seed_) : d(d_), w(w_), seed(seed_), c((size_t)d_ * w_, 0) {}

    void reseed(uint64_t s) {
        seed = s;
        std::fill(c.begin(), c.end(), 0);
    }

    inline void update(uint32_t key, uint32_t weight) {
        for (int i = 0; i < d; ++i) {
            uint32_t j = cell_of(hash_row(key, seed, i), w);
            c[(size_t)i * w + j] += weight;
        }
    }

    inline uint64_t query(uint32_t key) const {
        uint64_t m = UINT64_MAX;
        for (int i = 0; i < d; ++i) {
            uint32_t j = cell_of(hash_row(key, seed, i), w);
            m = std::min<uint64_t>(m, c[(size_t)i * w + j]);
        }
        return m;
    }

    size_t memory() const { return c.size() * sizeof(uint32_t); }
};

class CMSCU {
public:
    int d;
    uint32_t w;
    uint64_t seed;
    std::vector<uint32_t> c;

    CMSCU(int d_, uint32_t w_, uint64_t seed_) : d(d_), w(w_), seed(seed_), c((size_t)d_ * w_, 0) {}

    void reseed(uint64_t s) {
        seed = s;
        std::fill(c.begin(), c.end(), 0);
    }

    inline void update(uint32_t key, uint32_t weight) {
        uint32_t m = UINT32_MAX;
        for (int i = 0; i < d; ++i) {
            uint32_t j = cell_of(hash_row(key, seed, i), w);
            m = std::min(m, c[(size_t)i * w + j]);
        }
        for (int i = 0; i < d; ++i) {
            uint32_t j = cell_of(hash_row(key, seed, i), w);
            if (c[(size_t)i * w + j] == m) {
                c[(size_t)i * w + j] += weight;
            }
        }
    }

    inline uint64_t query(uint32_t key) const {
        uint64_t m = UINT64_MAX;
        for (int i = 0; i < d; ++i) {
            uint32_t j = cell_of(hash_row(key, seed, i), w);
            m = std::min<uint64_t>(m, c[(size_t)i * w + j]);
        }
        return m;
    }

    size_t memory() const { return c.size() * sizeof(uint32_t); }
};

class CountSketch {
public:
    int d;
    uint32_t w;
    uint64_t seed;
    std::vector<int64_t> c;

    CountSketch(int d_, uint32_t w_, uint64_t seed_) : d(d_), w(w_), seed(seed_), c((size_t)d_ * w_, 0) {}

    void reseed(uint64_t s) {
        seed = s;
        std::fill(c.begin(), c.end(), 0);
    }

    inline void update(uint32_t key, uint32_t weight) {
        for (int i = 0; i < d; ++i) {
            uint64_t h = hash_row(key, seed, i);
            uint32_t j = cell_of(h, w);
            int s = sign_of(h);
            c[(size_t)i * w + j] += (int64_t)s * (int64_t)weight;
        }
    }

    inline int64_t query(uint32_t key) const {
        int64_t v[16];
        for (int i = 0; i < d; ++i) {
            uint64_t h = hash_row(key, seed, i);
            uint32_t j = cell_of(h, w);
            int s = sign_of(h);
            v[i] = (int64_t)s * c[(size_t)i * w + j];
        }
        std::sort(v, v + d);
        if (d % 2 == 1) {
            return v[d / 2];
        }
        return (v[d / 2 - 1] + v[d / 2]) / 2;
    }

    size_t memory() const { return c.size() * sizeof(int64_t); }
};

class HeavyKeeper {
public:
    int d;
    uint32_t w;
    uint64_t seed;
    double base;
    std::vector<uint8_t> fp;
    std::vector<uint16_t> cnt;
    std::vector<float> decay;
    uint64_t rng_state;

    HeavyKeeper(int d_, uint32_t w_, uint64_t seed_, double base_ = 1.08)
        : d(d_), w(w_), seed(seed_), base(base_),
          fp((size_t)d_ * w_, 0), cnt((size_t)d_ * w_, 0),
          decay(65536), rng_state(seed_ ^ 0x9e3779b97f4a7c15ULL) {
        decay[0] = 1.0f;
        for (int i = 1; i < 65536; ++i) {
            decay[i] = (float)std::pow(base, -i);
        }
    }

    void reseed(uint64_t s) {
        seed = s;
        rng_state = s ^ 0x9e3779b97f4a7c15ULL;
        std::fill(fp.begin(), fp.end(), 0);
        std::fill(cnt.begin(), cnt.end(), 0);
    }

    inline uint64_t next_rand() {
        uint64_t x = rng_state;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        rng_state = x;
        return x * 0x2545f4914f6cdd1dULL;
    }

    inline double rand01() {
        return (double)(next_rand() >> 11) * (1.0 / 9007199254740992.0);
    }

    inline void update(uint32_t key, uint32_t weight) {
        for (uint32_t t = 0; t < weight; ++t) {
            for (int i = 0; i < d; ++i) {
                uint64_t h = hash_row(key, seed, i);
                uint32_t j = cell_of(h, w);
                uint8_t f = fingerprint_of(h);
                size_t p = (size_t)i * w + j;
                if (fp[p] == f) {
                    if (cnt[p] < 65535) {
                        cnt[p]++;
                    }
                } else if (rand01() < decay[cnt[p]]) {
                    if (cnt[p] > 0) {
                        cnt[p]--;
                    }
                    if (cnt[p] == 0) {
                        fp[p] = f;
                        cnt[p] = 1;
                    }
                }
            }
        }
    }

    inline uint32_t query(uint32_t key) const {
        uint32_t best = 0;
        for (int i = 0; i < d; ++i) {
            uint64_t h = hash_row(key, seed, i);
            uint32_t j = cell_of(h, w);
            uint8_t f = fingerprint_of(h);
            size_t p = (size_t)i * w + j;
            if (fp[p] == f) {
                best = std::max<uint32_t>(best, cnt[p]);
            }
        }
        return best;
    }

    size_t memory() const { return fp.size() + cnt.size() * sizeof(uint16_t) + decay.size() * sizeof(float); }
};
