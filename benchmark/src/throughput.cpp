#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <chrono>
#include <vector>
#include <string>
#include <algorithm>
#include <random>
#include <memory>
#include "hash.hpp"
#include "sketches.hpp"

using Clock = std::chrono::steady_clock;

static std::vector<uint32_t> make_stream(uint64_t n, uint64_t seed) {
    const uint32_t U = 1000000;
    std::vector<double> cdf(U);
    double s = 0.0;
    for (uint32_t i = 0; i < U; ++i) {
        s += 1.0 / (double)(i + 1);
        cdf[i] = s;
    }
    for (uint32_t i = 0; i < U; ++i) cdf[i] /= s;
    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> uni(0.0, 1.0);
    std::vector<uint32_t> out(n);
    for (uint64_t i = 0; i < n; ++i) {
        double u = uni(rng);
        auto it = std::lower_bound(cdf.begin(), cdf.end(), u);
        out[i] = (uint32_t)(it - cdf.begin());
    }
    return out;
}

int main(int argc, char** argv) {
    uint64_t n = 10000000;
    if (argc > 1) n = (uint64_t)std::strtoull(argv[1], nullptr, 10);
    auto stream = make_stream(n, 12345);
    struct Spec { const char* name; uint32_t w; int d; };
    std::vector<Spec> specs = {
        {"cms", 16384, 3},
        {"cms", 65536, 4},
        {"cms", 262144, 5},
        {"cms_cu", 16384, 3},
        {"cms_cu", 65536, 4},
        {"cms_cu", 262144, 5},
        {"count_sketch", 16384, 3},
        {"count_sketch", 65536, 4},
        {"count_sketch", 262144, 5},
        {"heavykeeper", 16384, 3},
        {"heavykeeper", 65536, 4},
        {"heavykeeper", 262144, 5},
    };
    std::printf("sketch,w,d,n,mean_ns,std_ns,mpps,checksum\n");
    for (auto& sp : specs) {
        std::vector<double> times;
        uint64_t checksum = 0;
        for (int rep = 0; rep < 5; ++rep) {
            std::unique_ptr<CMS> cms;
            std::unique_ptr<CMSCU> cmscu;
            std::unique_ptr<CountSketch> cs;
            std::unique_ptr<HeavyKeeper> hk;
            std::string name = sp.name;
            if (name == "cms") cms = std::make_unique<CMS>(sp.d, sp.w, 42 + rep);
            else if (name == "cms_cu") cmscu = std::make_unique<CMSCU>(sp.d, sp.w, 42 + rep);
            else if (name == "count_sketch") cs = std::make_unique<CountSketch>(sp.d, sp.w, 42 + rep);
            else if (name == "heavykeeper") hk = std::make_unique<HeavyKeeper>(sp.d, sp.w, 42 + rep, 1.08);
            auto t0 = Clock::now();
            for (uint64_t i = 0; i < n; ++i) {
                uint32_t k = stream[i];
                if (cms) cms->update(k, 1);
                else if (cmscu) cmscu->update(k, 1);
                else if (cs) cs->update(k, 1);
                else if (hk) hk->update(k, 1);
            }
            auto t1 = Clock::now();
            double ns = std::chrono::duration<double, std::nano>(t1 - t0).count();
            times.push_back(ns / (double)n);
            if (cms) checksum += cms->query(stream[rep]);
            else if (cmscu) checksum += cmscu->query(stream[rep]);
            else if (cs) checksum += (uint64_t)std::max<int64_t>(0, cs->query(stream[rep]));
            else if (hk) checksum += hk->query(stream[rep]);
        }
        double mean = 0.0;
        for (double x : times) mean += x;
        mean /= (double)times.size();
        double var = 0.0;
        for (double x : times) var += (x - mean) * (x - mean);
        var /= (double)(times.size() - 1);
        double sd = std::sqrt(var);
        double mpps = 1000.0 / mean;
        std::printf("%s,%u,%d,%llu,%.4f,%.4f,%.4f,%llu\n", sp.name, sp.w, sp.d,
                    (unsigned long long)n, mean, sd, mpps, (unsigned long long)checksum);
    }
    return 0;
}
