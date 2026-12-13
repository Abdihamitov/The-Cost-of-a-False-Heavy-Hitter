#pragma once
#include "sketches/common.hpp"
#include <vector>
#include <cstdint>

class TopTracker {
public:
    explicit TopTracker(uint32_t cap) : cap_(cap) {
        uint32_t size = 1;
        while (size < cap * 8) size <<= 1;
        mask_ = size - 1;
        keys_.assign(size, 0);
        vals_.assign(size, 0);
        heap_.reserve(cap);
    }

    void offer(uint32_t key, uint32_t est) {
        int32_t pos = find(key);
        if (pos >= 0) {
            heap_[pos].est = est;
            uint32_t i = sift_up(static_cast<uint32_t>(pos));
            sift_down(i);
            return;
        }
        if (heap_.size() < cap_) {
            heap_.push_back(Node{key, est});
            put(key, static_cast<uint32_t>(heap_.size() - 1));
            sift_up(static_cast<uint32_t>(heap_.size() - 1));
            return;
        }
        if (est > heap_[0].est) {
            erase(heap_[0].key);
            heap_[0] = Node{key, est};
            put(key, 0);
            sift_down(0);
        }
    }

    std::vector<uint32_t> keys() const {
        std::vector<uint32_t> out;
        out.reserve(heap_.size());
        for (const Node& n : heap_) out.push_back(n.key);
        return out;
    }

    size_t size() const { return heap_.size(); }

private:
    struct Node {
        uint32_t key;
        uint32_t est;
    };

    static constexpr uint32_t TOMB = 0xFFFFFFFFu;

    uint32_t slot(uint32_t key) const {
        return static_cast<uint32_t>(mix64(key) >> 32) & mask_;
    }

    int32_t find(uint32_t key) const {
        uint32_t i = slot(key);
        while (keys_[i] != 0) {
            if (keys_[i] == key) return static_cast<int32_t>(vals_[i]);
            i = (i + 1) & mask_;
        }
        return -1;
    }

    void put(uint32_t key, uint32_t val) {
        uint32_t i = slot(key);
        uint32_t tomb = TOMB;
        bool seen_tomb = false;
        while (keys_[i] != 0) {
            if (keys_[i] == key) {
                vals_[i] = val;
                return;
            }
            if (keys_[i] == TOMB && !seen_tomb) {
                tomb = i;
                seen_tomb = true;
            }
            i = (i + 1) & mask_;
        }
        uint32_t at = seen_tomb ? tomb : i;
        keys_[at] = key;
        vals_[at] = val;
    }

    void erase(uint32_t key) {
        uint32_t i = slot(key);
        while (keys_[i] != 0) {
            if (keys_[i] == key) {
                keys_[i] = TOMB;
                vals_[i] = 0;
                return;
            }
            i = (i + 1) & mask_;
        }
    }

    void swap_nodes(uint32_t i, uint32_t j) {
        std::swap(heap_[i], heap_[j]);
        put(heap_[i].key, i);
        put(heap_[j].key, j);
    }

    uint32_t sift_up(uint32_t i) {
        while (i > 0) {
            uint32_t p = (i - 1) / 2;
            if (heap_[p].est <= heap_[i].est) break;
            swap_nodes(i, p);
            i = p;
        }
        return i;
    }

    void sift_down(uint32_t i) {
        uint32_t n = static_cast<uint32_t>(heap_.size());
        for (;;) {
            uint32_t l = 2 * i + 1;
            uint32_t r = l + 1;
            uint32_t s = i;
            if (l < n && heap_[l].est < heap_[s].est) s = l;
            if (r < n && heap_[r].est < heap_[s].est) s = r;
            if (s == i) break;
            swap_nodes(i, s);
            i = s;
        }
    }

    uint32_t cap_;
    uint32_t mask_ = 0;
    std::vector<uint32_t> keys_;
    std::vector<uint32_t> vals_;
    std::vector<Node> heap_;
};
