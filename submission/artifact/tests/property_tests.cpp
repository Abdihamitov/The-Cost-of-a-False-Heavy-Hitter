#include "sketches/cms.hpp"
#include "sketches/cms_cu.hpp"
#include "sketches/count_sketch.hpp"
#include "sketches/heavy_keeper.hpp"
#include <cstdio>
#include <vector>
#include <unordered_map>
#include <algorithm>

int main() {
    const uint32_t U = 2000;
    const uint32_t N = 400000;
    Rng rng(424242);
    std::vector<uint32_t> stream(N);
    for (uint32_t i = 0; i < N; ++i) stream[i] = 1 + rng.below(U);
    std::unordered_map<uint32_t, uint32_t> truth;
    for (uint32_t k : stream) ++truth[k];

    CMS cms(4, 4096, 1234567);
    CMSConservative cu(4, 4096, 1234567);
    CountSketch cs(5, 4096, 1234567);
    HeavyKeeper hk(4, 4096, 1234567);
    for (uint32_t k : stream) {
        cms.update(k);
        cu.update(k);
        cs.update(k);
        hk.update(k);
    }

    uint32_t cms_under = 0;
    uint32_t cu_under = 0;
    uint32_t cu_above_cms = 0;
    uint32_t cs_error = 0;
    uint32_t hk_above = 0;
    for (const auto& e : truth) {
        uint32_t c = cms.estimate(e.first);
        uint32_t u = cu.estimate(e.first);
        if (c < e.second) ++cms_under;
        if (u < e.second) ++cu_under;
        if (u > c) ++cu_above_cms;
        uint32_t s = cs.estimate(e.first);
        if (s > e.second + 400) ++cs_error;
        if (hk.estimate(e.first) > e.second) ++hk_above;
    }
    std::printf("keys %zu cms_under %u cu_under %u cu_above_cms %u cs_error %u hk_above_true %u\n",
                truth.size(), cms_under, cu_under, cu_above_cms, cs_error, hk_above);
    bool ok = cms_under == 0 && cu_under == 0 && cu_above_cms == 0;
    std::printf("property_status %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
