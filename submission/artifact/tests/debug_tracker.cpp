#include "sketches/top_tracker.hpp"
#include <cstdio>
#include <vector>
#include <algorithm>

int main() {
    TopTracker tr(4096);
    for (uint32_t i = 1; i <= 10000; ++i) tr.offer(i, i);
    auto keys = tr.keys();
    std::printf("size %zu\n", keys.size());
    std::sort(keys.begin(), keys.end());
    std::printf("min %u max %u\n", keys.front(), keys.back());
    uint32_t missing = 0;
    for (uint32_t i = 5905; i <= 10000; ++i) {
        if (!std::binary_search(keys.begin(), keys.end(), i)) ++missing;
    }
    std::printf("missing top %u\n", missing);
    for (uint32_t i = 1; i <= 10000; ++i) tr.offer(i, 10000 - i);
    keys = tr.keys();
    std::sort(keys.begin(), keys.end());
    std::printf("after update min %u max %u size %zu\n", keys.front(), keys.back(), keys.size());
    return 0;
}
