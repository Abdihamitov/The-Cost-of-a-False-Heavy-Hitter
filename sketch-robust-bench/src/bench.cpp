#include "sketches/cms.hpp"
#include "sketches/cms_cu.hpp"
#include "sketches/count_sketch.hpp"
#include "sketches/heavy_keeper.hpp"
#include "sketches/top_tracker.hpp"
#include "sketches/common.hpp"
#include "attacker.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>

static constexpr uint32_t N_STREAM = 2000000;
static constexpr uint32_t UNIVERSE = 1000000;
static constexpr double ALPHA = 1.0;
static constexpr uint32_t THRESHOLD = 2000;
static constexpr uint32_t TOPK = 50;
static constexpr uint32_t WIDTH = 65536;
static constexpr uint32_t TRACK_CAP = 4096;
static constexpr uint64_t PUBLIC_SEED = 0xC0FFEE123456789ULL;

static const std::vector<uint32_t> VICTIMS = {900001u, 900002u, 900003u, 139u, 140u};
static const std::vector<double> BUDGETS = {0.0, 0.0025, 0.005, 0.01, 0.015, 0.02, 0.03, 0.05, 0.10};

static inline uint64_t now_ns() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

struct Truth {
    std::unordered_map<uint32_t, uint32_t> counts;
    std::unordered_set<uint32_t> hh;
};

struct RunOutput {
    std::unordered_map<uint32_t, uint32_t> est;
    std::vector<uint32_t> probe_est;
    std::vector<uint32_t> victim_est;
    uint32_t alias_max = 0;
    double seconds = 0.0;
    size_t bytes = 0;
};

struct Metrics {
    double fsr = 0.0;
    double fsr_quiet = 0.0;
    double fsr_border = 0.0;
    double precision_thr = 0.0;
    double recall_thr = 0.0;
    double f1_thr = 0.0;
    double precision_top = 0.0;
    double recall_top = 0.0;
    double f1_top = 0.0;
    double evict = 0.0;
    double fpr_probe = 0.0;
    double mean_over = 0.0;
    uint32_t flags = 0;
};

static std::vector<uint32_t> make_zipf_stream(uint32_t n, uint32_t u, double alpha, Rng& rng) {
    std::vector<double> cdf(u);
    double sum = 0.0;
    for (uint32_t i = 0; i < u; ++i) {
        sum += 1.0 / std::pow(static_cast<double>(i + 1), alpha);
        cdf[i] = sum;
    }
    std::vector<uint32_t> out(n);
    for (uint32_t i = 0; i < n; ++i) {
        double x = rng.uniform() * sum;
        auto it = std::lower_bound(cdf.begin(), cdf.end(), x);
        out[i] = static_cast<uint32_t>(it - cdf.begin()) + 1;
    }
    return out;
}

template <typename S>
static RunOutput run_sketch(S& s, const std::vector<uint32_t>& stream, const std::vector<uint32_t>& probes,
                            const std::vector<uint32_t>& victims, const std::vector<uint32_t>& atk,
                            size_t bytes) {
    TopTracker tr(TRACK_CAP);
    uint64_t t0 = now_ns();
    for (uint32_t key : stream) tr.offer(key, s.update(key));
    std::vector<uint32_t> keys = tr.keys();
    for (uint32_t key : keys) tr.offer(key, s.estimate(key));
    uint64_t t1 = now_ns();

    RunOutput out;
    out.seconds = static_cast<double>(t1 - t0) * 1e-9;
    out.bytes = bytes + static_cast<size_t>(TRACK_CAP) * 16 + 262144;
    for (uint32_t key : keys) out.est[key] = s.estimate(key);
    for (uint32_t key : victims) out.est[key] = s.estimate(key);
    out.probe_est.reserve(probes.size());
    for (uint32_t key : probes) out.probe_est.push_back(s.estimate(key));
    out.victim_est.reserve(victims.size());
    for (uint32_t key : victims) out.victim_est.push_back(s.estimate(key));
    for (uint32_t key : atk) {
        uint32_t v = s.estimate(key);
        if (v > out.alias_max) out.alias_max = v;
    }
    return out;
}

template <typename S>
static RunOutput run_verify(S& s, const std::vector<uint32_t>& stream, const std::vector<uint32_t>& probes,
                            const std::vector<uint32_t>& victims, const std::vector<uint32_t>& atk,
                            size_t bytes) {
    TopTracker tr(TRACK_CAP);
    uint64_t t0 = now_ns();
    for (uint32_t key : stream) tr.offer(key, s.update(key));
    std::vector<uint32_t> keys = tr.keys();
    for (uint32_t key : keys) tr.offer(key, s.estimate(key));
    std::unordered_set<uint32_t> candidate(keys.begin(), keys.end());
    for (uint32_t key : victims) candidate.insert(key);
    std::unordered_map<uint32_t, uint32_t> exact;
    exact.reserve(keys.size() * 2);
    for (uint32_t key : stream) {
        if (candidate.find(key) != candidate.end()) ++exact[key];
    }
    for (uint32_t key : victims) exact[key] += 0;
    uint64_t t1 = now_ns();

    RunOutput out;
    out.seconds = static_cast<double>(t1 - t0) * 1e-9;
    out.bytes = bytes + static_cast<size_t>(TRACK_CAP) * 16 + 262144 + keys.size() * 32 + 65536;
    out.est = std::move(exact);
    out.probe_est.reserve(probes.size());
    for (uint32_t key : probes) {
        auto it = out.est.find(key);
        out.probe_est.push_back(it == out.est.end() ? 0u : it->second);
    }
    out.victim_est.reserve(victims.size());
    for (uint32_t key : victims) {
        auto it = out.est.find(key);
        out.victim_est.push_back(it == out.est.end() ? 0u : it->second);
    }
    for (uint32_t key : atk) {
        auto it = out.est.find(key);
        uint32_t v = it == out.est.end() ? 0u : it->second;
        if (v > out.alias_max) out.alias_max = v;
    }
    return out;
}

static RunOutput run_exact(const std::vector<uint32_t>& stream, const std::vector<uint32_t>& probes,
                           const std::vector<uint32_t>& victims, const std::vector<uint32_t>& atk) {
    uint64_t t0 = now_ns();
    std::unordered_map<uint32_t, uint32_t> counts;
    counts.reserve(1200000);
    for (uint32_t key : stream) ++counts[key];
    uint64_t t1 = now_ns();
    RunOutput out;
    out.seconds = static_cast<double>(t1 - t0) * 1e-9;
    out.bytes = counts.size() * 40;
    out.est = std::move(counts);
    for (uint32_t key : victims) out.est[key] += 0;
    out.probe_est.reserve(probes.size());
    for (uint32_t key : probes) {
        auto it = out.est.find(key);
        out.probe_est.push_back(it == out.est.end() ? 0u : it->second);
    }
    out.victim_est.reserve(victims.size());
    for (uint32_t key : victims) {
        auto it = out.est.find(key);
        out.victim_est.push_back(it == out.est.end() ? 0u : it->second);
    }
    for (uint32_t key : atk) {
        auto it = out.est.find(key);
        uint32_t v = it == out.est.end() ? 0u : it->second;
        if (v > out.alias_max) out.alias_max = v;
    }
    return out;
}

static Metrics evaluate(const RunOutput& out, const Truth& truth, const std::vector<uint32_t>& base_topk) {
    Metrics m;
    std::vector<std::pair<uint32_t, uint32_t>> entries(out.est.begin(), out.est.end());
    uint64_t flags = 0;
    uint64_t tp = 0;
    for (const auto& e : entries) {
        if (e.second >= THRESHOLD) {
            ++flags;
            if (truth.hh.find(e.first) != truth.hh.end()) ++tp;
        }
    }
    m.flags = static_cast<uint32_t>(flags);
    m.precision_thr = flags ? static_cast<double>(tp) / static_cast<double>(flags) : 1.0;
    m.recall_thr = truth.hh.empty() ? 0.0 : static_cast<double>(tp) / static_cast<double>(truth.hh.size());
    m.f1_thr = (m.precision_thr + m.recall_thr > 0.0)
        ? 2.0 * m.precision_thr * m.recall_thr / (m.precision_thr + m.recall_thr) : 0.0;

    std::partial_sort(entries.begin(), entries.begin() + std::min<size_t>(TOPK, entries.size()), entries.end(),
                      [](const auto& a, const auto& b) { return a.second > b.second; });
    std::unordered_set<uint32_t> top_keys;
    uint64_t tp_top = 0;
    for (size_t i = 0; i < std::min<size_t>(TOPK, entries.size()); ++i) {
        top_keys.insert(entries[i].first);
        if (truth.hh.find(entries[i].first) != truth.hh.end()) ++tp_top;
    }
    m.precision_top = static_cast<double>(tp_top) / static_cast<double>(TOPK);
    m.recall_top = truth.hh.empty() ? 0.0 : static_cast<double>(tp_top) / static_cast<double>(truth.hh.size());
    m.f1_top = (m.precision_top + m.recall_top > 0.0)
        ? 2.0 * m.precision_top * m.recall_top / (m.precision_top + m.recall_top) : 0.0;

    uint32_t missing = 0;
    for (uint32_t key : base_topk) {
        if (top_keys.find(key) == top_keys.end()) ++missing;
    }
    m.evict = static_cast<double>(missing) / static_cast<double>(base_topk.size());

    uint32_t framed = 0;
    uint32_t framed_quiet = 0;
    uint32_t framed_border = 0;
    for (size_t i = 0; i < out.victim_est.size(); ++i) {
        bool hit = out.victim_est[i] >= THRESHOLD;
        if (hit) {
            ++framed;
            if (i < 3) ++framed_quiet;
            else ++framed_border;
        }
    }
    m.fsr = out.victim_est.empty() ? 0.0 : static_cast<double>(framed) / static_cast<double>(out.victim_est.size());
    m.fsr_quiet = static_cast<double>(framed_quiet) / 3.0;
    m.fsr_border = static_cast<double>(framed_border) / 2.0;

    return m;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: bench precompute <path> | bench run <seed> <out.csv> <aliases.bin> | bench throughput <out.csv>\n");
        return 1;
    }
    std::string mode = argv[1];
    if (mode == "precompute") {
        if (argc < 6) return 1;
        std::string alias_out = argv[2];
        uint32_t pre_width = static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10));
        int pre_rows = std::atoi(argv[4]);
        uint32_t pre_cell = static_cast<uint32_t>(std::strtoul(argv[5], nullptr, 10));
        AliasTable table;
        table.rows = pre_rows;
        table.per_cell = pre_cell;
        table.keys.resize(VICTIMS.size());
        uint64_t hashes = 0;
        uint64_t t0 = now_ns();
        for (size_t v = 0; v < VICTIMS.size(); ++v) {
            table.keys[v].resize(table.rows);
            for (int r = 0; r < table.rows; ++r) {
                table.keys[v][r] = find_aliases(VICTIMS[v], PUBLIC_SEED, r, pre_width, table.per_cell, hashes);
            }
        }
        uint64_t t1 = now_ns();
        double ms = static_cast<double>(t1 - t0) * 1e-3;
        bool ok = save_aliases(alias_out, table);
        std::printf("victims,%d,rows,%d,per_cell,%u,keys,%zu,hashes,%llu,ms,%.3f,ok,%d\n",
                    static_cast<int>(VICTIMS.size()), table.rows, table.per_cell,
                    VICTIMS.size() * table.rows * table.per_cell,
                    static_cast<unsigned long long>(hashes), ms, ok ? 1 : 0);
        return ok ? 0 : 2;
    }
    if (mode == "throughput") {
        if (argc < 3) return 1;
        std::ofstream csv(argv[2]);
        csv << "defense,update_mpps,pipeline_mpps,mem_bytes\n";
        std::vector<uint32_t> stream(N_STREAM);
        Rng rng(777);
        for (uint32_t i = 0; i < N_STREAM; ++i) stream[i] = rng.below(UNIVERSE) + 1;
        auto measure = [&](const std::string& name, auto make) {
            std::vector<double> up;
            std::vector<double> pl;
            size_t mem = 0;
            for (int rep = 0; rep < 3; ++rep) {
                auto s = make();
                uint64_t t0 = now_ns();
                volatile uint64_t acc = 0;
                for (uint32_t key : stream) acc += s.update(key);
                uint64_t t1 = now_ns();
                up.push_back(static_cast<double>(N_STREAM) / (static_cast<double>(t1 - t0) * 1e-9) / 1e6);
                mem = s.bytes();
                TopTracker tr(TRACK_CAP);
                uint64_t t2 = now_ns();
                for (uint32_t key : stream) tr.offer(key, s.update(key));
                uint64_t t3 = now_ns();
                pl.push_back(static_cast<double>(N_STREAM) / (static_cast<double>(t3 - t2) * 1e-9) / 1e6);
                (void)acc;
            }
            std::sort(up.begin(), up.end());
            std::sort(pl.begin(), pl.end());
            csv << name << "," << up[1] << "," << pl[1] << "," << mem << "\n";
        };
        measure("cms", [] { return CMS(4, WIDTH, PUBLIC_SEED); });
        measure("cms_cu", [] { return CMSConservative(4, WIDTH, PUBLIC_SEED); });
        measure("count_sketch", [] { return CountSketch(5, WIDTH, PUBLIC_SEED); });
        measure("heavykeeper", [] { return HeavyKeeper(4, WIDTH, PUBLIC_SEED); });
        measure("cms_8x", [] { return CMS(8, WIDTH * 2, PUBLIC_SEED); });
        return 0;
    }
    if (mode == "hkprobe") {
        if (argc < 3) return 1;
        std::vector<uint32_t> probe_aliases;
        uint64_t hashes = 0;
        uint64_t t0 = now_ns();
        uint32_t mask = WIDTH - 1;
        uint64_t rs = row_seed(PUBLIC_SEED, 0);
        for (uint32_t victim : VICTIMS) {
            uint32_t target = hash_key(victim, rs, mask);
            uint8_t fpv = hk_fingerprint(victim, PUBLIC_SEED, 0);
            uint32_t x = 0x80000001u;
            while (x < 0xFFFFFFF0u) {
                if (hash_key(x, rs, mask) == target && hk_fingerprint(x, PUBLIC_SEED, 0) == fpv) break;
                ++x;
                ++hashes;
            }
            probe_aliases.push_back(x);
        }
        uint64_t t1 = now_ns();
        double precompute_ms = static_cast<double>(t1 - t0) * 1e-6;
        std::ofstream csv(argv[2]);
        csv << "seed,fsr,est0,est1,est2,est3,est4,hashes,precompute_ms,attack_packets\n";
        for (uint64_t seed = 0; seed < 16; ++seed) {
            Rng base_rng(mix64(seed * 0x9E3779B97F4A7C15ULL + 17));
            std::vector<uint32_t> base = make_zipf_stream(N_STREAM, UNIVERSE, ALPHA, base_rng);
            std::vector<uint32_t> stream = base;
            for (uint32_t alias : probe_aliases) {
                for (uint32_t i = 0; i < THRESHOLD; ++i) stream.push_back(alias);
            }
            HeavyKeeper s(4, WIDTH, PUBLIC_SEED);
            for (uint32_t key : stream) s.update(key);
            uint32_t hits = 0;
            csv << seed << ",";
            std::vector<uint32_t> ests;
            for (uint32_t victim : VICTIMS) {
                uint32_t e = s.estimate(victim);
                ests.push_back(e);
                if (e >= THRESHOLD) ++hits;
            }
            csv << static_cast<double>(hits) / VICTIMS.size();
            for (uint32_t e : ests) csv << "," << e;
            csv << "," << hashes << "," << precompute_ms << "," << probe_aliases.size() * THRESHOLD << "\n";
        }
        return 0;
    }
    if (mode != "run" || argc < 5) return 1;
    uint64_t seed = std::strtoull(argv[2], nullptr, 10);
    std::string out_path = argv[3];
    std::string alias_path = argv[4];
    AliasTable table;
    if (!load_aliases(alias_path, table)) {
        std::fprintf(stderr, "cannot load aliases\n");
        return 2;
    }
    AliasTable wide_table;
    if (!load_aliases("results/aliases_wide.bin", wide_table)) {
        std::fprintf(stderr, "cannot load wide aliases\n");
        return 2;
    }

    Rng base_rng(mix64(seed * 0x9E3779B97F4A7C15ULL + 17));
    std::vector<uint32_t> base = make_zipf_stream(N_STREAM, UNIVERSE, ALPHA, base_rng);
    std::unordered_map<uint32_t, uint32_t> base_counts;
    base_counts.reserve(1200000);
    for (uint32_t key : base) ++base_counts[key];

    std::vector<std::pair<uint32_t, uint32_t>> ranked(base_counts.begin(), base_counts.end());
    std::partial_sort(ranked.begin(), ranked.begin() + TOPK, ranked.end(),
                      [](const auto& a, const auto& b) { return a.second > b.second; });
    std::vector<uint32_t> base_topk;
    for (uint32_t i = 0; i < TOPK; ++i) base_topk.push_back(ranked[i].first);

    Rng probe_rng(mix64(seed ^ 0x51ED2701ULL));
    std::vector<uint32_t> probes(20000);
    for (auto& p : probes) p = 1000001u + probe_rng.below(0xFFFFFFFEu - 1000001u);

    std::ofstream csv(out_path);
    csv << "seed,attack,rho,defense,fsr,fsr_quiet,fsr_border,precision_thr,recall_thr,f1_thr,"
           "precision_topk,recall_topk,f1_topk,evict,fpr_probe,mean_over,flags,true_hh,alias_vis,"
           "mem_bytes,seconds,attack_packets,hash_precompute_ms\n";
    const double precompute_ms = 0.0;

    const char* attacks[4] = {"A0_spray", "A1_loud", "A2_stealth", "A3_source_spoof"};
    const char* defenses[9] = {"cms", "cms_cu", "count_sketch", "heavykeeper", "cms_keyed",
                               "cms_verify", "cms_cu_verify", "cms_8x", "exact"};
    auto rows_for = [](const std::string& d) {
        if (d == "count_sketch") return 3;
        if (d == "cms_8x") return 8;
        return 4;
    };
    auto is_defense = [&](const std::string& d, int rows) { return rows_for(d) == rows; };

    for (int kind = 0; kind < 4; ++kind) {
        for (double rho : BUDGETS) {
            if (rho == 0.0 && kind > 0) continue;
            int row_options[3] = {3, 4, 8};
            for (int rv : row_options) {
                bool needed = false;
                for (const char* d : defenses) if (is_defense(d, rv)) needed = true;
                if (!needed) continue;
                Rng atk_rng(mix64(seed * 1315423911ULL + kind * 1000003ULL + static_cast<uint64_t>(rho * 1e6) + rv));
                const AliasTable& atk_table = (rv == 8) ? wide_table : table;
                std::vector<uint32_t> atk = build_attack(kind, rho, rv, atk_table, VICTIMS, atk_rng);
                std::vector<uint32_t> stream = base;
                stream.insert(stream.end(), atk.begin(), atk.end());
                Truth truth;
                truth.counts = base_counts;
                for (uint32_t key : atk) ++truth.counts[key];
                for (const auto& e : truth.counts) {
                    if (e.second >= THRESHOLD) truth.hh.insert(e.first);
                }
                for (const char* dname : defenses) {
                    std::string d = dname;
                    if (!is_defense(d, rv)) continue;
                    RunOutput out;
                    if (d == "cms") {
                        CMS s(4, WIDTH, PUBLIC_SEED);
                        out = run_sketch(s, stream, probes, VICTIMS, atk, s.bytes());
                    } else if (d == "cms_cu") {
                        CMSConservative s(4, WIDTH, PUBLIC_SEED);
                        out = run_sketch(s, stream, probes, VICTIMS, atk, s.bytes());
                    } else if (d == "count_sketch") {
                        CountSketch s(5, WIDTH, PUBLIC_SEED);
                        out = run_sketch(s, stream, probes, VICTIMS, atk, s.bytes());
                    } else if (d == "heavykeeper") {
                        HeavyKeeper s(4, WIDTH, PUBLIC_SEED);
                        out = run_sketch(s, stream, probes, VICTIMS, atk, s.bytes());
                    } else if (d == "cms_keyed") {
                        uint64_t secret = mix64(PUBLIC_SEED ^ (seed * 0x9E3779B97F4A7C15ULL + 0x5DEECE66DULL));
                        CMS s(4, WIDTH, secret);
                        out = run_sketch(s, stream, probes, VICTIMS, atk, s.bytes());
                    } else if (d == "cms_verify") {
                        CMS s(4, WIDTH, PUBLIC_SEED);
                        out = run_verify(s, stream, probes, VICTIMS, atk, s.bytes());
                    } else if (d == "cms_cu_verify") {
                        CMSConservative s(4, WIDTH, PUBLIC_SEED);
                        out = run_verify(s, stream, probes, VICTIMS, atk, s.bytes());
                    } else if (d == "cms_8x") {
                        CMS s(8, WIDTH * 2, PUBLIC_SEED);
                        out = run_sketch(s, stream, probes, VICTIMS, atk, s.bytes());
                    } else {
                        out = run_exact(stream, probes, VICTIMS, atk);
                    }
                    Metrics m = evaluate(out, truth, base_topk);
                    uint64_t tp = 0;
                    (void)tp;
                    double fpr = 0.0;
                    double over = 0.0;
                    for (size_t i = 0; i < probes.size(); ++i) {
                        auto it = truth.counts.find(probes[i]);
                        uint32_t tc = it == truth.counts.end() ? 0u : it->second;
                        if (out.probe_est[i] >= THRESHOLD && tc < THRESHOLD) ++tp;
                        over += static_cast<double>(out.probe_est[i]) - static_cast<double>(tc);
                    }
                    fpr = static_cast<double>(tp) / static_cast<double>(probes.size());
                    over /= static_cast<double>(probes.size());
                    csv << seed << "," << attacks[kind] << "," << rho << "," << d << ","
                        << m.fsr << "," << m.fsr_quiet << "," << m.fsr_border << ","
                        << m.precision_thr << "," << m.recall_thr << "," << m.f1_thr << ","
                        << m.precision_top << "," << m.recall_top << "," << m.f1_top << ","
                        << m.evict << "," << fpr << "," << over << ","
                        << m.flags << "," << truth.hh.size() << "," << out.alias_max << ","
                        << out.bytes << "," << out.seconds << "," << atk.size() << ","
                        << precompute_ms << "\n";
                }
            }
        }
    }
    return 0;
}
