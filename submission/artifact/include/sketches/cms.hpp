#pragma once
#include "sketches/common.hpp"

class CMS {
public:
    CMS(int depth, uint32_t width, uint64_t seed)
        : d_(depth), w_(width), mask_(width - 1), base_(seed), c_(static_cast<size_t>(depth) * width, 0) {
        for (int i = 0; i < d_; ++i) seeds_[i] = row_seed(base_, i);
    }

    uint32_t update(uint32_t key, uint32_t delta = 1) {
        uint32_t mn = 0xFFFFFFFFu;
        for (int i = 0; i < d_; ++i) {
            uint32_t& cell = c_[static_cast<size_t>(i) * w_ + hash_key(key, seeds_[i], mask_)];
            cell += delta;
            if (cell < mn) mn = cell;
        }
        return mn;
    }

    uint32_t estimate(uint32_t key) const {
        uint32_t mn = 0xFFFFFFFFu;
        for (int i = 0; i < d_; ++i) {
            uint32_t v = c_[static_cast<size_t>(i) * w_ + hash_key(key, seeds_[i], mask_)];
            if (v < mn) mn = v;
        }
        return mn;
    }

    size_t bytes() const { return c_.size() * sizeof(uint32_t); }

private:
    int d_;
    uint32_t w_;
    uint32_t mask_;
    uint64_t base_;
    uint64_t seeds_[16];
    std::vector<uint32_t> c_;
};
