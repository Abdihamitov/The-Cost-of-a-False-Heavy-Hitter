#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <chrono>
#include <string>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <random>
#include <fstream>
#include <sstream>
#include <iostream>
#include <iomanip>
#include "hash.hpp"
#include "sketches.hpp"

using Clock = std::chrono::steady_clock;

struct Update {
    uint32_t key;
    uint32_t weight;
};

struct Config {
    std::string dataset;
    std::string param;
    uint64_t seed = 0;
    std::string sketch;
    std::string attack;
    double rho = 0.0;
    uint32_t w = 65536;
    int d = 4;
    double phi = 0.001;
    int k = 100;
    int victims = 20;
    int decoys = 0;
    int space_bits = 32;
    std::string mode = "threshold";
};

struct Background {
    std::vector<Update> updates;
    std::unordered_map<uint32_t, uint64_t> counts;
    std::vector<std::pair<uint32_t, uint64_t>> sorted;
    uint64_t total_weight = 0;
};

struct AttackPlan {
    std::vector<Update> updates;
    std::vector<uint32_t> victims;
    std::vector<uint32_t> decoys;
    uint64_t precompute_hashes = 0;
    double precompute_ms = 0.0;
    uint64_t cost_packets = 0;
    int victims_used = 0;
    int aliases_used = 0;
};

static std::vector<std::string> split_csv(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    for (char ch : line) {
        if (ch == ',') {
            out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(ch);
        }
    }
    out.push_back(cur);
    return out;
}

static uint64_t parse_u64(const std::string& s) {
    return (uint64_t)std::strtoull(s.c_str(), nullptr, 10);
}

static double parse_double(const std::string& s) {
    return std::strtod(s.c_str(), nullptr);
}

static std::vector<Config> read_grid(const std::string& path) {
    std::ifstream in(path);
    std::vector<Config> grid;
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        auto f = split_csv(line);
        for (auto& s : f) {
            if (!s.empty() && s.back() == '\r') s.pop_back();
        }
        if (f.size() < 14) continue;
        Config c;
        c.dataset = f[0];
        c.param = f[1];
        c.seed = parse_u64(f[2]);
        c.sketch = f[3];
        c.attack = f[4];
        c.rho = parse_double(f[5]);
        c.w = (uint32_t)parse_u64(f[6]);
        c.d = (int)parse_u64(f[7]);
        c.phi = parse_double(f[8]);
        c.k = (int)parse_u64(f[9]);
        c.victims = (int)parse_u64(f[10]);
        c.decoys = (int)parse_u64(f[11]);
        c.space_bits = (int)parse_u64(f[12]);
        c.mode = f[13];
        grid.push_back(c);
    }
    return grid;
}

static uint32_t ip_to_u32(const std::string& s) {
    uint32_t a = 0, b = 0, c = 0, d = 0;
    std::sscanf(s.c_str(), "%u.%u.%u.%u", &a, &b, &c, &d);
    return (a << 24) | (b << 16) | (c << 8) | d;
}

static std::vector<std::pair<uint32_t, uint64_t>> load_counts_csv(const std::string& path) {
    std::vector<std::pair<uint32_t, uint64_t>> out;
    std::ifstream in(path);
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        auto p = line.find(',');
        if (p == std::string::npos) continue;
        std::string k = line.substr(0, p);
        std::string v = line.substr(p + 1);
        uint32_t key;
        if (k.find('.') != std::string::npos) {
            key = ip_to_u32(k);
        } else {
            key = (uint32_t)parse_u64(k);
        }
        out.emplace_back(key, parse_u64(v));
    }
    return out;
}

static Background make_zipf(const std::string& alpha_s, uint64_t seed, uint32_t U, uint64_t N) {
    double alpha = parse_double(alpha_s);
    std::vector<double> cdf(U);
    double s = 0.0;
    for (uint32_t i = 0; i < U; ++i) {
        s += 1.0 / std::pow((double)(i + 1), alpha);
        cdf[i] = s;
    }
    for (uint32_t i = 0; i < U; ++i) cdf[i] /= s;
    std::mt19937_64 rng(seed ^ 0xabcdef1234567890ULL);
    std::uniform_real_distribution<double> uni(0.0, 1.0);
    Background bg;
    bg.updates.reserve(N);
    for (uint64_t i = 0; i < N; ++i) {
        double u = uni(rng);
        auto it = std::lower_bound(cdf.begin(), cdf.end(), u);
        uint32_t key = (uint32_t)(it - cdf.begin());
        bg.updates.push_back({key, 1});
    }
    return bg;
}

static Background make_from_counts(const std::vector<std::pair<uint32_t, uint64_t>>& counts, uint64_t seed, uint64_t N, bool weighted) {
    Background bg;
    std::mt19937_64 rng(seed ^ 0x1234567890abcdefULL);
    if (weighted) {
        bg.updates.reserve(counts.size());
        for (auto& p : counts) {
            bg.updates.push_back({p.first, (uint32_t)std::min<uint64_t>(p.second, UINT32_MAX)});
        }
        std::shuffle(bg.updates.begin(), bg.updates.end(), rng);
    } else {
        std::vector<uint32_t> keys;
        uint64_t total = 0;
        for (auto& p : counts) {
            total += p.second;
            if (total > 4 * N + 1000000) break;
        }
        keys.reserve(std::min<uint64_t>(total, 4 * N + 1000000));
        for (auto& p : counts) {
            uint64_t lim = std::min<uint64_t>(p.second, 4 * N + 1000000);
            for (uint64_t i = 0; i < lim; ++i) keys.push_back(p.first);
        }
        std::shuffle(keys.begin(), keys.end(), rng);
        if (keys.size() > N) keys.resize(N);
        bg.updates.reserve(keys.size());
        for (uint32_t k : keys) bg.updates.push_back({k, 1});
    }
    return bg;
}

static void finalize_background(Background& bg) {
    bg.total_weight = 0;
    bg.counts.reserve(bg.updates.size() * 2 + 1);
    for (auto& u : bg.updates) {
        bg.counts[u.key] += u.weight;
        bg.total_weight += u.weight;
    }
    bg.sorted.reserve(bg.counts.size());
    for (auto& p : bg.counts) bg.sorted.emplace_back(p.first, p.second);
    std::sort(bg.sorted.begin(), bg.sorted.end(), [](auto& a, auto& b) {
        if (a.second != b.second) return a.second > b.second;
        return a.first < b.first;
    });
}

static std::vector<uint32_t> select_victims(const Background& bg, uint64_t T, int V) {
    std::vector<uint32_t> out;
    if (V <= 0) return out;
    uint64_t low = std::max<uint64_t>(1, T / 10);
    std::vector<uint32_t> pool;
    for (auto& p : bg.sorted) {
        if (p.second >= T) continue;
        if (p.second < low) break;
        pool.push_back(p.first);
    }
    if ((int)pool.size() <= V) {
        out = pool;
    } else {
        for (int i = 0; i < V; ++i) {
            size_t idx = (size_t)((double)i * (double)(pool.size() - 1) / (double)(V - 1));
            out.push_back(pool[idx]);
        }
    }
    if ((int)out.size() < V) {
        for (auto& p : bg.sorted) {
            if (p.second >= T) continue;
            if (std::find(out.begin(), out.end(), p.first) != out.end()) continue;
            out.push_back(p.first);
            if ((int)out.size() >= V) break;
        }
    }
    return out;
}

static inline uint32_t random_key(std::mt19937_64& rng, int space_bits) {
    uint64_t r = rng();
    if (space_bits >= 32) return (uint32_t)r;
    uint32_t mask = (space_bits <= 0) ? 0xFFFFFFFFU : ((1U << space_bits) - 1U);
    return (uint32_t)r & mask;
}

static std::unordered_map<std::string, std::vector<uint32_t>> g_alias_cache;

static std::string alias_cache_key(
    uint32_t victim,
    int row,
    uint32_t w,
    uint64_t seed,
    const std::string& sketch,
    int need_sign,
    int need_fp,
    int space_bits
) {
    return std::to_string(victim) + "|" + std::to_string(row) + "|" + std::to_string(w) + "|" +
           std::to_string(seed) + "|" + sketch + "|" + std::to_string(need_sign) + "|" +
           std::to_string(need_fp) + "|" + std::to_string(space_bits);
}

static std::vector<uint32_t> find_aliases(
    uint32_t victim,
    int row,
    uint32_t w,
    uint64_t seed,
    const std::string& sketch,
    int need_sign,
    int need_fp,
    uint32_t count,
    int space_bits,
    std::unordered_set<uint32_t>& used,
    std::mt19937_64& rng,
    uint64_t& trials
) {
    std::vector<uint32_t> out;
    if (count == 0) return out;
    std::string ck = alias_cache_key(victim, row, w, seed, sketch, need_sign, need_fp, space_bits);
    auto itc = g_alias_cache.find(ck);
    if (itc != g_alias_cache.end()) {
        out = itc->second;
        if (out.size() >= count) {
            out.resize(count);
            for (uint32_t a : out) used.insert(a);
            return out;
        }
        for (uint32_t a : out) used.insert(a);
    }
    uint64_t target_cell = cell_of(hash_row(victim, seed, row), w);
    uint8_t target_fp = fingerprint_of(hash_row(victim, seed, row));
    uint64_t factor = 1;
    if (need_sign != 0) factor = 2;
    if (need_fp != -1) factor = 256;
    uint64_t max_trials = 20ULL * (uint64_t)count * factor * (uint64_t)w + 1000000ULL;
    if (max_trials > 5000000000ULL) max_trials = 5000000000ULL;
    if (space_bits < 32) {
        uint64_t space_cap = 20ULL * (1ULL << space_bits);
        if (space_cap < max_trials) max_trials = space_cap;
    }
    for (uint64_t t = 0; t < max_trials && out.size() < count; ++t) {
        trials++;
        uint32_t cand = random_key(rng, space_bits);
        if (cand == victim) continue;
        if (used.find(cand) != used.end()) continue;
        uint64_t h = hash_row(cand, seed, row);
        if (cell_of(h, w) != target_cell) continue;
        if (need_sign != 0 && sign_of(h) != need_sign) continue;
        if (need_fp == 1 && fingerprint_of(h) != target_fp) continue;
        if (need_fp == 0 && fingerprint_of(h) == target_fp) continue;
        used.insert(cand);
        out.push_back(cand);
    }
    if (out.size() > g_alias_cache[ck].size()) {
        g_alias_cache[ck] = out;
    }
    return out;
}

static AttackPlan build_attack(const Config& c, const Background& bg, uint64_t T, const std::vector<uint32_t>& victims) {
    AttackPlan plan;
    auto start = Clock::now();
    std::mt19937_64 rng(c.seed * 0x9e3779b97f4a7c15ULL + 0x123456789ULL);
    std::unordered_set<uint32_t> used;
    uint64_t budget = (uint64_t)(c.rho * (double)bg.total_weight);
    std::string sketch = c.sketch;
    if (sketch == "cms_verify" || sketch == "cms_keyed" || sketch == "cms_w2" || sketch == "cms_d8") sketch = "cms";
    int rows = c.d;
    int need_fp = -1;
    if (sketch == "count_sketch") {
        rows = c.d / 2 + 1;
    }
    if (sketch == "heavykeeper") {
        rows = 1;
        need_fp = 1;
    }
    if (c.attack == "none") {
        plan.victims = victims;
        plan.victims_used = (int)victims.size();
        plan.precompute_ms = 0.0;
        return plan;
    }
    if (c.attack == "spray") {
        plan.victims = victims;
        plan.victims_used = (int)victims.size();
        for (uint64_t i = 0; i < budget; ++i) {
            uint32_t k = random_key(rng, c.space_bits);
            plan.updates.push_back({k, 1});
        }
        plan.cost_packets = budget;
        plan.precompute_ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        return plan;
    }
    if (c.attack == "victim") {
        plan.victims.clear();
        uint64_t left = budget;
        for (uint32_t v : victims) {
            auto it = bg.counts.find(v);
            uint64_t cur = (it == bg.counts.end()) ? 0 : it->second;
            if (cur >= T) continue;
            uint64_t add = T - cur;
            if (add > left) break;
            for (uint64_t i = 0; i < add; ++i) plan.updates.push_back({v, 1});
            left -= add;
            plan.victims.push_back(v);
        }
        plan.victims_used = (int)plan.victims.size();
        plan.cost_packets = budget - left;
        plan.precompute_ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        return plan;
    }
    if (c.attack == "neg") {
        plan.victims.clear();
        uint64_t left = budget;
        for (uint32_t v : victims) {
            auto it = bg.counts.find(v);
            uint64_t cur = (it == bg.counts.end()) ? 0 : it->second;
            uint64_t sub = cur + std::max<uint64_t>(10, cur / 10);
            uint64_t cost = (uint64_t)rows * sub;
            if (cost > left) break;
            for (int r = 0; r < rows; ++r) {
                int row_sign = 0;
                if (sketch == "count_sketch") row_sign = -sign_of(hash_row(v, c.seed, r));
                auto aliases = find_aliases(v, r, c.w, c.seed, sketch, row_sign, 0, (uint32_t)sub, c.space_bits, used, rng, plan.precompute_hashes);
                for (uint32_t a : aliases) {
                    plan.updates.push_back({a, 1});
                }
            }
            left -= cost;
            plan.victims.push_back(v);
        }
        plan.victims_used = (int)plan.victims.size();
        plan.cost_packets = budget - left;
        plan.precompute_ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        return plan;
    }
    if (c.attack == "decay") {
        plan.victims.clear();
        uint64_t left = budget;
        for (uint32_t v : victims) {
            uint64_t cost = std::min<uint64_t>(left, (uint64_t)c.decoys);
            for (uint64_t i = 0; i < cost; ++i) {
                auto aliases = find_aliases(v, 0, c.w, c.seed, sketch, 0, 0, 1, c.space_bits, used, rng, plan.precompute_hashes);
                if (!aliases.empty()) plan.updates.push_back({aliases[0], 1});
            }
            left -= cost;
            plan.victims.push_back(v);
            if (left == 0) break;
        }
        plan.victims_used = (int)plan.victims.size();
        plan.cost_packets = budget - left;
        plan.precompute_ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        return plan;
    }
    if (c.attack == "evict") {
        int k = std::max(1, c.k);
        if ((int)bg.sorted.size() < k) k = (int)bg.sorted.size();
        uint64_t kth = (k > 0) ? bg.sorted[k - 1].second : 1;
        uint64_t target = kth + std::max<uint64_t>(20, kth / 5);
        for (int j = 0; j < c.decoys; ++j) {
            uint32_t decoy = random_key(rng, c.space_bits);
            while (used.find(decoy) != used.end() || bg.counts.find(decoy) != bg.counts.end()) {
                decoy = random_key(rng, c.space_bits);
            }
            used.insert(decoy);
            for (int r = 0; r < rows; ++r) {
                int row_sign = 0;
                if (sketch == "count_sketch") row_sign = sign_of(hash_row(decoy, c.seed, r));
                auto aliases = find_aliases(decoy, r, c.w, c.seed, sketch, row_sign, need_fp, 1, c.space_bits, used, rng, plan.precompute_hashes);
                if (!aliases.empty()) {
                    uint64_t add = target;
                    for (uint64_t i = 0; i < add; ++i) plan.updates.push_back({aliases[0], 1});
                }
            }
            plan.decoys.push_back(decoy);
        }
        plan.cost_packets = (uint64_t)c.decoys * (uint64_t)rows * target;
        plan.precompute_ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        return plan;
    }
    bool stealth = (c.attack == "stealth");
    plan.victims.clear();
    uint64_t left = budget;
    for (uint32_t v : victims) {
        auto it = bg.counts.find(v);
        uint64_t cur = (it == bg.counts.end()) ? 0 : it->second;
        if (cur >= T) continue;
        uint64_t margin = std::max<uint64_t>(10, T / 50);
        uint64_t add = T - cur + margin;
        if (sketch == "cms_cu") add = T + margin;
        uint64_t cost = (uint64_t)rows * add;
        if (cost > left) break;
        for (int r = 0; r < rows; ++r) {
            int row_sign = 0;
            if (sketch == "count_sketch") row_sign = sign_of(hash_row(v, c.seed, r));
            if (stealth) {
                auto aliases = find_aliases(v, r, c.w, c.seed, sketch, row_sign, need_fp, (uint32_t)add, c.space_bits, used, rng, plan.precompute_hashes);
                for (uint32_t a : aliases) plan.updates.push_back({a, 1});
                plan.aliases_used += (int)aliases.size();
            } else {
                auto aliases = find_aliases(v, r, c.w, c.seed, sketch, row_sign, need_fp, 1, c.space_bits, used, rng, plan.precompute_hashes);
                if (!aliases.empty()) {
                    for (uint64_t i = 0; i < add; ++i) plan.updates.push_back({aliases[0], 1});
                    plan.aliases_used++;
                }
            }
        }
        left -= cost;
        plan.victims.push_back(v);
    }
    plan.victims_used = (int)plan.victims.size();
    plan.cost_packets = budget - left;
    plan.precompute_ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    return plan;
}

static void run_one(const Config& c, const Background& bg, std::ostream& out) {
    uint64_t T = (uint64_t)std::llround(c.phi * (double)bg.total_weight);
    if (T < 1) T = 1;
    auto victims = select_victims(bg, T, c.victims);
    Config ac = c;
    uint32_t w = c.w;
    int d = c.d;
    if (c.sketch == "cms_w2") {
        w *= 2;
        ac.w = w;
    }
    if (c.sketch == "cms_d8") {
        d = 8;
        ac.d = d;
    }
    uint64_t seed_sketch = c.seed;
    if (c.sketch == "cms_keyed") seed_sketch = mix64(c.seed + 0x9e3779b97f4a7c15ULL);
    AttackPlan plan = build_attack(ac, bg, T, victims);
    std::unordered_map<uint32_t, uint64_t> atk_counts;
    atk_counts.reserve(plan.updates.size() * 2 + 1);
    for (auto& u : plan.updates) atk_counts[u.key] += u.weight;
    auto start = Clock::now();
    std::unique_ptr<CMS> cms;
    std::unique_ptr<CMSCU> cmscu;
    std::unique_ptr<CountSketch> cs;
    std::unique_ptr<HeavyKeeper> hk;
    if (c.sketch == "cms" || c.sketch == "cms_keyed" || c.sketch == "cms_verify" || c.sketch == "cms_w2" || c.sketch == "cms_d8") {
        cms = std::make_unique<CMS>(d, w, seed_sketch);
    } else if (c.sketch == "cms_cu") {
        cmscu = std::make_unique<CMSCU>(d, w, seed_sketch);
    } else if (c.sketch == "count_sketch") {
        cs = std::make_unique<CountSketch>(d, w, seed_sketch);
    } else if (c.sketch == "heavykeeper") {
        hk = std::make_unique<HeavyKeeper>(d, w, seed_sketch, 1.08);
    }
    size_t bg_n = bg.updates.size();
    size_t atk_n = plan.updates.size();
    size_t stride = (atk_n == 0) ? bg_n + 1 : std::max<size_t>(1, bg_n / std::max<size_t>(1, atk_n));
    size_t ai = 0;
    for (size_t i = 0; i < bg_n; ++i) {
        auto& u = bg.updates[i];
        if (cms) cms->update(u.key, u.weight);
        else if (cmscu) cmscu->update(u.key, u.weight);
        else if (cs) cs->update(u.key, u.weight);
        else if (hk) hk->update(u.key, u.weight);
        if (ai < atk_n && (i % stride) == 0) {
            auto& a = plan.updates[ai++];
            if (cms) cms->update(a.key, a.weight);
            else if (cmscu) cmscu->update(a.key, a.weight);
            else if (cs) cs->update(a.key, a.weight);
            else if (hk) hk->update(a.key, a.weight);
        }
    }
    while (ai < atk_n) {
        auto& a = plan.updates[ai++];
        if (cms) cms->update(a.key, a.weight);
        else if (cmscu) cmscu->update(a.key, a.weight);
        else if (cs) cs->update(a.key, a.weight);
        else if (hk) hk->update(a.key, a.weight);
    }
    double update_ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();

    std::unordered_set<uint32_t> cand_set;
    cand_set.reserve(bg.sorted.size() / 10 + plan.updates.size() + 1000);
    uint64_t cand_low = std::max<uint64_t>(1, T / 8);
    size_t top_scan = std::min<size_t>(bg.sorted.size(), 40000);
    for (size_t i = 0; i < top_scan; ++i) {
        if (bg.sorted[i].second >= cand_low) cand_set.insert(bg.sorted[i].first);
    }
    for (size_t i = 0; i < top_scan; ++i) cand_set.insert(bg.sorted[i].first);
    for (auto& p : atk_counts) cand_set.insert(p.first);
    for (uint32_t v : plan.victims) cand_set.insert(v);
    for (uint32_t v : plan.decoys) cand_set.insert(v);

    std::vector<std::pair<uint32_t, int64_t>> reported;
    reported.reserve(cand_set.size());
    uint64_t max_victim_est = 0;
    double sum_victim_est = 0.0;
    double sum_victim_true = 0.0;
    uint64_t victim_reported = 0;
    uint64_t victim_below = 0;
    std::unordered_map<uint32_t, uint32_t> est_map;
    est_map.reserve(cand_set.size() * 2 + 1);
    for (uint32_t key : cand_set) {
        int64_t est = 0;
        if (cms) est = (int64_t)cms->query(key);
        else if (cmscu) est = (int64_t)cmscu->query(key);
        else if (cs) est = cs->query(key);
        else if (hk) est = (int64_t)hk->query(key);
        if (est < 0) est = 0;
        est_map[key] = (uint32_t)std::min<int64_t>(est, UINT32_MAX);
        if ((uint64_t)est >= T) reported.emplace_back(key, est);
    }
    for (uint32_t v : victims) {
        auto it = est_map.find(v);
        uint64_t est = (it == est_map.end()) ? 0 : it->second;
        sum_victim_est += (double)est;
        max_victim_est = std::max(max_victim_est, est);
        if (est >= T) victim_reported++;
        if (est < T) victim_below++;
        auto itb = bg.counts.find(v);
        sum_victim_true += (double)((itb == bg.counts.end()) ? 0 : itb->second);
    }
    uint64_t true_hh = 0;
    uint64_t tp = 0;
    std::unordered_set<uint32_t> true_hh_set;
    true_hh_set.reserve(cand_set.size() * 2 + 1);
    for (uint32_t key : cand_set) {
        auto itb = bg.counts.find(key);
        uint64_t b = (itb == bg.counts.end()) ? 0 : itb->second;
        auto ita = atk_counts.find(key);
        uint64_t a = (ita == atk_counts.end()) ? 0 : ita->second;
        uint64_t truth = b + a;
        if (truth >= T) {
            true_hh++;
            true_hh_set.insert(key);
        }
    }
    for (auto& p : reported) {
        if (true_hh_set.count(p.first)) tp++;
    }
    uint64_t reported_count = reported.size();
    bool verify = (c.sketch == "cms_verify");
    if (verify) {
        reported_count = tp;
        victim_reported = 0;
        victim_below = 0;
        for (uint32_t v : victims) {
            auto itb = bg.counts.find(v);
            uint64_t b = (itb == bg.counts.end()) ? 0 : itb->second;
            auto ita = atk_counts.find(v);
            uint64_t a = (ita == atk_counts.end()) ? 0 : ita->second;
            if (b + a >= T) victim_reported++;
            else victim_below++;
        }
    }
    uint64_t fp = reported_count - tp;
    uint64_t fn = true_hh - tp;
    double precision = (reported_count > 0) ? (double)tp / (double)reported_count : 1.0;
    double recall = (true_hh > 0) ? (double)tp / (double)true_hh : 1.0;
    double f1 = (precision + recall > 0.0) ? 2.0 * precision * recall / (precision + recall) : 0.0;
    uint64_t evicted = 0;
    double eviction_rate = 0.0;
    if (c.mode == "topk") {
        int k = std::max(1, c.k);
        if ((int)bg.sorted.size() < k) k = (int)bg.sorted.size();
        std::vector<std::pair<uint32_t, uint64_t>> est_rank;
        est_rank.reserve(cand_set.size());
        for (uint32_t key : cand_set) est_rank.emplace_back(key, est_map[key]);
        std::sort(est_rank.begin(), est_rank.end(), [](auto& x, auto& y) {
            if (x.second != y.second) return x.second > y.second;
            return x.first < y.first;
        });
        std::unordered_set<uint32_t> top_true;
        for (int i = 0; i < k; ++i) top_true.insert(bg.sorted[i].first);
        uint64_t hit = 0;
        for (int i = 0; i < k; ++i) {
            if (top_true.count(est_rank[i].first)) hit++;
        }
        evicted = (uint64_t)k - hit;
        eviction_rate = (k > 0) ? (double)evicted / (double)k : 0.0;
        tp = hit;
        reported_count = k;
        fp = k - hit;
        fn = k - hit;
        precision = (k > 0) ? (double)hit / (double)k : 1.0;
        recall = precision;
        f1 = precision;
    }
    double fsr = (victims.size() > 0) ? (double)victim_reported / (double)victims.size() : 0.0;
    double mean_victim_est = (victims.size() > 0) ? sum_victim_est / (double)victims.size() : 0.0;
    double mean_victim_true = (victims.size() > 0) ? sum_victim_true / (double)victims.size() : 0.0;
    uint64_t memory = 0;
    if (cms) memory = cms->memory();
    else if (cmscu) memory = cmscu->memory();
    else if (cs) memory = cs->memory();
    else if (hk) memory = hk->memory();
    uint64_t verifier_bytes = verify ? (uint64_t)reported.size() * 16ULL : 0;
    double amplification = (true_hh > 0) ? (double)reported.size() / (double)true_hh : 0.0;
    double ns_per_update = 0.0;
    uint64_t total_ops = (uint64_t)bg_n + (uint64_t)atk_n;
    if (total_ops > 0) ns_per_update = update_ms * 1e6 / (double)total_ops;

    out << c.dataset << "," << c.param << "," << c.seed << "," << c.sketch << "," << c.attack << ","
        << c.rho << "," << c.w << "," << c.d << "," << c.phi << "," << c.k << "," << c.victims << ","
        << c.decoys << "," << c.space_bits << "," << c.mode << ","
        << bg.total_weight << "," << (bg.updates.size() + plan.updates.size()) << ","
        << plan.cost_packets << "," << plan.precompute_hashes << "," << plan.precompute_ms << ","
        << plan.victims_used << "," << plan.aliases_used << "," << victims.size() << "," << victim_reported << "," << victim_below << ","
        << fsr << "," << mean_victim_est << "," << max_victim_est << "," << mean_victim_true << ","
        << true_hh << "," << reported_count << "," << reported.size() << "," << tp << "," << fp << "," << fn << ","
        << precision << "," << recall << "," << f1 << "," << eviction_rate << ","
        << memory << "," << verifier_bytes << "," << amplification << "," << update_ms << "," << ns_per_update
        << "\n";
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: bench grid.csv out.csv\n");
        return 1;
    }
    auto grid = read_grid(argv[1]);
    std::ofstream out(argv[2]);
    out << "dataset,param,seed,sketch,attack,rho,w,d,phi,k,victims,decoys,space_bits,mode,"
           "total_weight,total_ops,cost_packets,precompute_hashes,precompute_ms,victims_used,aliases_used,"
           "victims_selected,victim_reported,victim_below,fsr,mean_victim_estimate,max_victim_estimate,mean_victim_true,"
           "true_hh,reported,candidates,tp,fp,fn,precision,recall,f1,"
           "eviction_rate,memory_bytes,verifier_bytes,amplification,update_ms,ns_per_update\n";
    std::unordered_map<std::string, std::vector<std::pair<uint32_t, uint64_t>>> count_cache;
    std::string last_key;
    Background bg;
    for (size_t i = 0; i < grid.size(); ++i) {
        const Config& c = grid[i];
        std::string key = c.dataset + "|" + c.param + "|" + std::to_string(c.seed);
        if (key != last_key) {
            last_key = key;
            if (c.dataset == "zipf") {
                bg = make_zipf(c.param, c.seed, 1000000, 1000000);
            } else {
                std::string path = (c.dataset == "mawi") ? "data/mawi.csv" : "data/cic.csv";
                if (count_cache.find(path) == count_cache.end()) {
                    count_cache[path] = load_counts_csv(path);
                }
                bool weighted = (c.dataset == "cic");
                uint64_t N = (c.dataset == "mawi") ? 1000000ULL : 0ULL;
                bg = make_from_counts(count_cache[path], c.seed, N, weighted);
            }
            finalize_background(bg);
        }
        run_one(c, bg, out);
        if ((i + 1) % 100 == 0) {
            std::fprintf(stderr, "%zu/%zu\r", i + 1, grid.size());
            std::fflush(stderr);
        }
    }
    std::fprintf(stderr, "\n");
    return 0;
}
