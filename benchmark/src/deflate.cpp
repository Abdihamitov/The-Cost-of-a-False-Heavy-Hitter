#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <chrono>
#include <vector>
#include <string>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <random>
#include <iostream>
#include "hash.hpp"
#include "sketches.hpp"

using Clock = std::chrono::steady_clock;

struct Update {
    uint32_t key;
    uint32_t weight;
};

static std::vector<uint32_t> make_zipf(uint64_t n, uint64_t seed, uint32_t U, double alpha) {
    std::vector<double> cdf(U);
    double s = 0.0;
    for (uint32_t i = 0; i < U; ++i) {
        s += 1.0 / std::pow((double)(i + 1), alpha);
        cdf[i] = s;
    }
    for (uint32_t i = 0; i < U; ++i) cdf[i] /= s;
    std::mt19937_64 rng(seed ^ 0xabcdef1234567890ULL);
    std::uniform_real_distribution<double> uni(0.0, 1.0);
    std::vector<uint32_t> out(n);
    for (uint64_t i = 0; i < n; ++i) {
        double u = uni(rng);
        auto it = std::lower_bound(cdf.begin(), cdf.end(), u);
        out[i] = (uint32_t)(it - cdf.begin());
    }
    return out;
}

static std::unordered_map<uint32_t, uint64_t> true_counts(const std::vector<uint32_t>& bg) {
    std::unordered_map<uint32_t, uint64_t> c;
    c.reserve(bg.size() * 2 + 1);
    for (uint32_t k : bg) c[k]++;
    return c;
}

static std::vector<uint32_t> select_range(
    const std::unordered_map<uint32_t, uint64_t>& counts,
    uint64_t low,
    uint64_t high,
    int V
) {
    std::vector<std::pair<uint32_t, uint64_t>> pool;
    for (auto& p : counts) {
        if (p.second >= low && p.second <= high) pool.emplace_back(p.first, p.second);
    }
    std::sort(pool.begin(), pool.end(), [](auto& a, auto& b) {
        if (a.second != b.second) return a.second > b.second;
        return a.first < b.first;
    });
    std::vector<uint32_t> out;
    if ((int)pool.size() <= V) {
        for (auto& p : pool) out.push_back(p.first);
    } else {
        for (int i = 0; i < V; ++i) {
            size_t idx = (size_t)((double)i * (double)(pool.size() - 1) / (double)(V - 1));
            out.push_back(pool[idx].first);
        }
    }
    return out;
}

static uint32_t rand_key(std::mt19937_64& rng) {
    return (uint32_t)rng();
}

static std::vector<uint32_t> find_neg_aliases(
    uint32_t victim,
    int row,
    uint32_t w,
    uint64_t seed,
    uint32_t count,
    std::unordered_set<uint32_t>& used,
    std::mt19937_64& rng,
    uint64_t& trials
) {
    std::vector<uint32_t> out;
    uint64_t target = cell_of(hash_row(victim, seed, row), w);
    int need = -sign_of(hash_row(victim, seed, row));
    uint64_t cap = 20ULL * (uint64_t)count * 2ULL * (uint64_t)w + 1000000ULL;
    for (uint64_t t = 0; t < cap && out.size() < count; ++t) {
        trials++;
        uint32_t cand = rand_key(rng);
        if (cand == victim) continue;
        if (used.find(cand) != used.end()) continue;
        uint64_t h = hash_row(cand, seed, row);
        if (cell_of(h, w) != target) continue;
        if (sign_of(h) != need) continue;
        used.insert(cand);
        out.push_back(cand);
    }
    return out;
}

static std::vector<uint32_t> find_decay_aliases(
    uint32_t victim,
    int row,
    uint32_t w,
    uint64_t seed,
    uint32_t count,
    std::unordered_set<uint32_t>& used,
    std::mt19937_64& rng,
    uint64_t& trials
) {
    std::vector<uint32_t> out;
    uint64_t target = cell_of(hash_row(victim, seed, row), w);
    uint8_t vfp = fingerprint_of(hash_row(victim, seed, row));
    uint64_t cap = 20ULL * (uint64_t)count * (uint64_t)w + 1000000ULL;
    for (uint64_t t = 0; t < cap && out.size() < count; ++t) {
        trials++;
        uint32_t cand = rand_key(rng);
        if (cand == victim) continue;
        if (used.find(cand) != used.end()) continue;
        uint64_t h = hash_row(cand, seed, row);
        if (cell_of(h, w) != target) continue;
        if (fingerprint_of(h) == vfp) continue;
        used.insert(cand);
        out.push_back(cand);
    }
    return out;
}

int main(int argc, char** argv) {
    uint64_t n = 1000000;
    if (argc > 1) n = (uint64_t)std::strtoull(argv[1], nullptr, 10);
    std::printf("sketch,seed,target,true_count,baseline,post,ratio,deflated,cost_packets,precompute_hashes,precompute_ms,E\n");
    for (uint64_t seed = 0; seed < 10; ++seed) {
        auto bg = make_zipf(n, seed, 1000000, 1.0);
        auto counts = true_counts(bg);
        std::mt19937_64 rng(seed * 0x9e3779b97f4a7c15ULL + 0x123456789ULL);

        CountSketch cs(4, 16384, seed);
        CMS cms(4, 16384, seed);
        for (uint32_t k : bg) {
            cs.update(k, 1);
            cms.update(k, 1);
        }
        uint64_t T = 1000;
        auto targets = select_range(counts, T, T + T / 2, 5);
        for (uint32_t v : targets) {
            std::unordered_set<uint32_t> used;
            std::vector<Update> attack;
            uint64_t trials = 0;
            int64_t base = cs.query(v);
            uint64_t base_cms = cms.query(v);
            auto start = Clock::now();
            for (int r = 0; r < 3; ++r) {
                auto aliases = find_neg_aliases(v, r, 16384, seed, (uint32_t)T, used, rng, trials);
                for (uint32_t a : aliases) attack.push_back({a, 1});
            }
            for (auto& u : attack) cs.update(u.key, u.weight);
            double ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
            int64_t post = cs.query(v);
            uint64_t truth = counts[v];
            std::printf("count_sketch,%llu,%u,%llu,%lld,%lld,%.4f,%d,%zu,%llu,%.4f,0\n",
                        (unsigned long long)seed, v, (unsigned long long)truth,
                        (long long)base, (long long)post,
                        (double)post / (double)std::max<int64_t>(1, base),
                        post < (int64_t)T ? 1 : 0, attack.size(),
                        (unsigned long long)trials, ms);
            for (auto& u : attack) cms.update(u.key, u.weight);
            uint64_t post_cms = cms.query(v);
            std::printf("cms_control,%llu,%u,%llu,%llu,%llu,%.4f,%d,%zu,%llu,%.4f,0\n",
                        (unsigned long long)seed, v, (unsigned long long)truth,
                        (unsigned long long)base_cms, (unsigned long long)post_cms,
                        (double)post_cms / (double)std::max<uint64_t>(1, base_cms),
                        post_cms < T ? 1 : 0, attack.size(),
                        (unsigned long long)trials, ms);
        }

        auto hk = std::make_unique<HeavyKeeper>(4, 16384, seed, 1.08);
        auto hk_control = std::make_unique<CMS>(4, 16384, seed);
        for (uint32_t k : bg) {
            hk->update(k, 1);
            hk_control->update(k, 1);
        }
        for (uint64_t c : {20ULL, 50ULL, 100ULL, 200ULL}) {
            auto hk_targets = select_range(counts, c, c + c / 5 + 1, 3);
            for (uint32_t v : hk_targets) {
                std::unordered_set<uint32_t> used;
                std::vector<int> rows;
                for (int r = 0; r < 4; ++r) {
                    uint64_t h = hash_row(v, seed, r);
                    uint32_t j = cell_of(h, 16384);
                    size_t p = (size_t)r * 16384 + j;
                    if (hk->fp[p] == fingerprint_of(h) && hk->cnt[p] > 0) rows.push_back(r);
                }
                uint64_t trials = 0;
                uint32_t base = hk->query(v);
                uint64_t base_cms = hk_control->query(v);
                auto start = Clock::now();
                std::vector<std::vector<uint32_t>> pools(rows.size());
                for (size_t ri = 0; ri < rows.size(); ++ri) {
                    pools[ri] = find_decay_aliases(v, rows[ri], 16384, seed, 256, used, rng, trials);
                }
                std::vector<uint32_t> seq;
                uint64_t max_e = 10000;
                for (uint64_t e = 0; e < max_e && !rows.empty(); ++e) {
                    size_t ri = e % rows.size();
                    if (pools[ri].empty()) continue;
                    seq.push_back(pools[ri][(e / rows.size()) % pools[ri].size()]);
                }
                double ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
                uint64_t applied = 0;
                uint64_t truth = counts[v];
                for (uint64_t E : {10ULL, 100ULL, 1000ULL, 10000ULL}) {
                    while (applied < E && applied < seq.size()) {
                        uint32_t a = seq[applied++];
                        hk->update(a, 1);
                        hk_control->update(a, 1);
                    }
                    uint32_t post = hk->query(v);
                    uint64_t post_cms = hk_control->query(v);
                    std::printf("heavykeeper,%llu,%u,%llu,%u,%u,%.4f,%d,%llu,%llu,%.4f,%llu\n",
                                (unsigned long long)seed, v, (unsigned long long)truth,
                                base, post, (double)post / (double)std::max<uint32_t>(1, base),
                                post < (uint32_t)c ? 1 : 0, (unsigned long long)applied,
                                (unsigned long long)trials, ms, (unsigned long long)E);
                    std::printf("cms_decay_control,%llu,%u,%llu,%llu,%llu,%.4f,%d,%llu,%llu,%.4f,%llu\n",
                                (unsigned long long)seed, v, (unsigned long long)truth,
                                (unsigned long long)base_cms, (unsigned long long)post_cms,
                                (double)post_cms / (double)std::max<uint64_t>(1, base_cms),
                                post_cms < c ? 1 : 0, (unsigned long long)applied,
                                (unsigned long long)trials, ms, (unsigned long long)E);
                }
            }
        }
    }
    return 0;
}
