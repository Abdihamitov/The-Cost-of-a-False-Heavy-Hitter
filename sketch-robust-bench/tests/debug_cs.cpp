#include "sketches/cms.hpp"
#include "sketches/count_sketch.hpp"
#include <cstdio>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <cmath>

int main() {
    const uint32_t N = 200000;
    const uint32_t U = 10000;
    std::vector<double> cdf(U);
    double sum = 0;
    for (uint32_t i = 0; i < U; ++i) { sum += 1.0 / (i + 1); cdf[i] = sum; }
    std::vector<uint32_t> stream(N);
    Rng rng(123);
    for (uint32_t i = 0; i < N; ++i) {
        double x = rng.uniform() * sum;
        stream[i] = static_cast<uint32_t>(std::lower_bound(cdf.begin(), cdf.end(), x) - cdf.begin()) + 1;
    }
    std::unordered_map<uint32_t, uint32_t> truth;
    for (uint32_t k : stream) ++truth[k];
    CountSketch cs(5, 65536, 0xC0FFEE123456789ULL);
    CMS cms(4, 65536, 0xC0FFEE123456789ULL);
    for (uint32_t k : stream) { cs.update(k); cms.update(k); }
    std::vector<std::pair<uint32_t, uint32_t>> ranked(truth.begin(), truth.end());
    std::sort(ranked.begin(), ranked.end(), [](auto& a, auto& b) { return a.second > b.second; });
    for (int i = 0; i < 15; ++i) {
        uint32_t k = ranked[i].first;
        std::printf("key %u true %u cs %u cms %u\n", k, ranked[i].second, cs.estimate(k), cms.estimate(k));
    }
    return 0;
}
