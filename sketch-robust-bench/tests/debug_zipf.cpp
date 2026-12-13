#include "sketches/common.hpp"
#include <cstdio>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <cmath>

int main() {
    const uint32_t N = 2000000;
    const uint32_t U = 1000000;
    std::vector<double> cdf(U);
    double sum = 0;
    for (uint32_t i = 0; i < U; ++i) { sum += 1.0 / (i + 1); cdf[i] = sum; }
    std::vector<uint32_t> stream(N);
    Rng rng(mix64(17));
    for (uint32_t i = 0; i < N; ++i) {
        double x = rng.uniform() * sum;
        stream[i] = static_cast<uint32_t>(std::lower_bound(cdf.begin(), cdf.end(), x) - cdf.begin()) + 1;
    }
    std::unordered_map<uint32_t, uint32_t> truth;
    for (uint32_t k : stream) ++truth[k];
    std::vector<std::pair<uint32_t, uint32_t>> ranked(truth.begin(), truth.end());
    std::sort(ranked.begin(), ranked.end(), [](auto& a, auto& b) { return a.second > b.second; });
    for (int i = 40; i < 60; ++i) std::printf("rank %d key %u count %u\n", i + 1, ranked[i].first, ranked[i].second);
    std::printf("key139 %u key140 %u\n", truth[139], truth[140]);
    return 0;
}
