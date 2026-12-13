#include "sketches/cms.hpp"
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
    std::vector<uint32_t> atk = build_attack(2, 0.10, 4, table, victims, arng);
    std::vector<uint32_t> stream = base;
    stream.insert(stream.end(), atk.begin(), atk.end());
    CMS s(4, 65536, 0xC0FFEE123456789ULL);
    for (uint32_t k : stream) s.update(k);
    for (uint32_t v : victims) std::printf("victim %u est %u\n", v, s.estimate(v));
    std::vector<std::pair<uint32_t, uint32_t>> entries;
    std::unordered_map<uint32_t, uint32_t> seen;
    for (uint32_t k : stream) seen[k] = s.estimate(k);
    for (auto& e : seen) entries.push_back({e.first, e.second});
    std::sort(entries.begin(), entries.end(), [](auto& a, auto& b) { return a.second > b.second; });
    for (int i = 0; i < 15; ++i) std::printf("top %d key %u est %u\n", i + 1, entries[i].first, entries[i].second);
    return 0;
}
