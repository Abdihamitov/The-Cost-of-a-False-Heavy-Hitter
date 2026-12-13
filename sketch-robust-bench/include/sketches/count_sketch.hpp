#pragma once
#include "sketches/common.hpp"

class CountSketch {
public:
    CountSketch(int depth, uint32_t width, uint64_t seed)
        : d_(depth), w_(width), mask_(width - 1), base_(seed), c_(static_cast<size_t>(depth) * width, 0) {
        for (int i = 0; i < d_; ++i) seeds_[i] = row_seed(base_, i);
    }

    uint32_t update(uint32_t key, uint32_t delta = 1) {
        int32_t vals[16];
        for (int i = 0; i < d_; ++i) {
            uint32_t idx = static_cast<uint32_t>(static_cast<size_t>(i) * w_ + hash_key(key, seeds_[i], mask_));
            int sgn = sign_of(key, base_, i);
            c_[idx] += sgn * static_cast<int32_t>(delta);
            vals[i] = sgn * c_[idx];
        }
        std::sort(vals, vals + d_);
        int32_t m = vals[d_ / 2];
        return m > 0 ? static_cast<uint32_t>(m) : 0u;
    }

    uint32_t estimate(uint32_t key) const {
        int32_t vals[16];
        for (int i = 0; i < d_; ++i) {
            int sgn = sign_of(key, base_, i);
            vals[i] = sgn * c_[static_cast<size_t>(i) * w_ + hash_key(key, seeds_[i], mask_)];
        }
        std::sort(vals, vals + d_);
        int32_t m = vals[d_ / 2];
        return m > 0 ? static_cast<uint32_t>(m) : 0u;
    }

    size_t bytes() const { return c_.size() * sizeof(int32_t); }

private:
    int d_;
    uint32_t w_;
    uint32_t mask_;
    uint64_t base_;
    uint64_t seeds_[16];
    std::vector<int32_t> c_;
};
