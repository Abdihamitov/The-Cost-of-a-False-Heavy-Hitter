#pragma once
#include "sketches/common.hpp"

class HeavyKeeper {
public:
    HeavyKeeper(int depth, uint32_t width, uint64_t seed, double decay = 1.08)
        : d_(depth), w_(width), mask_(width - 1), base_(seed), decay_(4096), cells_(static_cast<size_t>(depth) * width), rng_(seed ^ 0xD1B54A32D192ED03ULL) {
        for (int i = 0; i < d_; ++i) seeds_[i] = row_seed(base_, i);
        decay_[0] = 1.0;
        for (int i = 1; i < 4096; ++i) decay_[i] = std::pow(decay, -static_cast<double>(i));
    }

    uint32_t update(uint32_t key, uint32_t delta = 1) {
        uint32_t best = 0;
        for (int i = 0; i < d_; ++i) {
            uint32_t idx = static_cast<uint32_t>(static_cast<size_t>(i) * w_ + hash_key(key, seeds_[i], mask_));
            Cell& cell = cells_[idx];
            uint8_t fp = fingerprint(key, i);
            if (cell.fp == fp && cell.count > 0) {
                cell.count = std::min<uint32_t>(cell.count + delta, 0xFFFFFFF0u);
            } else if (cell.count == 0) {
                cell.fp = fp;
                cell.count = delta;
            } else {
                uint32_t c = std::min<uint32_t>(cell.count, 4095);
                if (rng_.uniform() < decay_[c]) {
                    cell.count -= delta;
                    if (cell.count == 0 || cell.count > 0xFFFFFF00u) {
                        cell.count = delta;
                        cell.fp = fp;
                    }
                }
            }
            if (cell.fp == fp && cell.count > best) best = cell.count;
        }
        return best;
    }

    uint32_t estimate(uint32_t key) const {
        uint32_t best = 0;
        for (int i = 0; i < d_; ++i) {
            uint32_t idx = static_cast<uint32_t>(static_cast<size_t>(i) * w_ + hash_key(key, seeds_[i], mask_));
            const Cell& cell = cells_[idx];
            if (cell.fp == fingerprint(key, i) && cell.count > best) best = cell.count;
        }
        return best;
    }

    size_t bytes() const { return cells_.size() * sizeof(Cell); }

private:
    struct Cell {
        uint32_t count;
        uint8_t fp;
        uint8_t pad[3];
    };

    uint8_t fingerprint(uint32_t key, int row) const {
        return hk_fingerprint(key, base_, row);
    }

    int d_;
    uint32_t w_;
    uint32_t mask_;
    uint64_t base_;
    std::vector<double> decay_;
    std::vector<Cell> cells_;
    uint64_t seeds_[16];
    Rng rng_;
};
