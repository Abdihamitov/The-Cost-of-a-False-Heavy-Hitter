#include "sketches/count_sketch.hpp"
#include "attacker.hpp"
#include <cstdio>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <cmath>

int main() {
    AliasTable table;
    if (!load_aliases("results/aliases.bin", table)) return 1;
    const uint32_t N = 2000000;
    const uint32_t U = 1000000;
    std::vector<double> cdf(U);
    double sum = 0;
    for (uint32_t i = 0; i < U; ++i) { sum += 1.0 / (i + 1); cdf[i] = sum; }
    std::vector<uint32_t> base(N);
    Rng rng(mix64(17));
    for (uint32_t i = 0; i < N; ++i) {
        double x = rng.uniform() * sum;
        base[i] = static_cast<uint32_t>(std::lower_bound(cdf.begin(), cdf.end(), x) - cdf.begin()) + 1;
    }
    std::vector<uint32_t> victims = {900001u, 900002u, 900003u, 139u, 140u};
    Rng arng(999);
    std::vector<uint32_t> atk = build_attack(2, 0.015, 3, table, victims, arng);
    std::vector<uint32_t> stream = base;
    stream.insert(stream.end(), atk.begin(), atk.end());
    CountSketch s(5, 65536, 0xC0FFEE123456789ULL);
    for (uint32_t k : stream) s.update(k);
    for (uint32_t v : victims) {
        std::printf("victim %u est %u signs", v, s.estimate(v));
        for (int r = 0; r < 5; ++r) std::printf(" %d", sign_of(v, 0xC0FFEE123456789ULL, r));
        std::printf("\n");
    }
    std::printf("atk size %zu\n", atk.size());
    return 0;
}
