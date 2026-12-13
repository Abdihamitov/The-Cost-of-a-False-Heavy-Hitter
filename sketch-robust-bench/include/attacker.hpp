#pragma once
#include "sketches/common.hpp"
#include <vector>
#include <cstdint>
#include <cstdio>
#include <string>
#include <chrono>

struct AliasTable {
    int rows = 0;
    uint32_t per_cell = 0;
    std::vector<std::vector<std::vector<uint32_t>>> keys;
};

inline std::vector<uint32_t> find_aliases(uint32_t victim, uint64_t public_seed, int row, uint32_t width, uint32_t count, uint64_t& hashes) {
    uint32_t mask = width - 1;
    uint64_t rs = row_seed(public_seed, row);
    uint32_t target = hash_key(victim, rs, mask);
    std::vector<uint32_t> out;
    out.reserve(count);
    uint32_t x = 0x80000001u;
    int vsign = sign_of(victim, public_seed, row);
    while (out.size() < count && x < 0xFFFFFFF0u) {
        if (hash_key(x, rs, mask) == target && sign_of(x, public_seed, row) == vsign) {
            out.push_back(x);
        }
        ++x;
        ++hashes;
    }
    return out;
}

inline bool save_aliases(const std::string& path, const AliasTable& table) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    uint32_t magic = 0x534B4554u;
    std::fwrite(&magic, sizeof(magic), 1, f);
    std::fwrite(&table.rows, sizeof(table.rows), 1, f);
    std::fwrite(&table.per_cell, sizeof(table.per_cell), 1, f);
    uint32_t victims = static_cast<uint32_t>(table.keys.size());
    std::fwrite(&victims, sizeof(victims), 1, f);
    for (const auto& v : table.keys) {
        for (const auto& r : v) {
            std::fwrite(r.data(), sizeof(uint32_t), r.size(), f);
        }
    }
    std::fclose(f);
    return true;
}

inline bool load_aliases(const std::string& path, AliasTable& table) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    uint32_t magic = 0;
    if (std::fread(&magic, sizeof(magic), 1, f) != 1 || magic != 0x534B4554u) {
        std::fclose(f);
        return false;
    }
    std::fread(&table.rows, sizeof(table.rows), 1, f);
    std::fread(&table.per_cell, sizeof(table.per_cell), 1, f);
    uint32_t victims = 0;
    std::fread(&victims, sizeof(victims), 1, f);
    table.keys.assign(victims, std::vector<std::vector<uint32_t>>(table.rows));
    for (uint32_t v = 0; v < victims; ++v) {
        for (int r = 0; r < table.rows; ++r) {
            table.keys[v][r].resize(table.per_cell);
            std::fread(table.keys[v][r].data(), sizeof(uint32_t), table.per_cell, f);
        }
    }
    std::fclose(f);
    return true;
}

inline std::vector<uint32_t> build_attack(int kind, double rho, int rows, const AliasTable& table,
                                          const std::vector<uint32_t>& victims, Rng& rng) {
    std::vector<uint32_t> out;
    uint64_t budget = static_cast<uint64_t>(rho * 2000000.0);
    if (budget == 0) return out;
    out.reserve(budget);
    if (kind == 0) {
        for (uint64_t i = 0; i < budget; ++i) {
            out.push_back(1000001u + rng.below(0xFFFFFFFEu - 1000001u));
        }
        return out;
    }
    if (kind == 1) {
        uint64_t per_victim = budget / victims.size();
        uint64_t per_row = per_victim / static_cast<uint64_t>(rows);
        for (size_t v = 0; v < victims.size(); ++v) {
            for (int r = 0; r < rows; ++r) {
                uint32_t key = table.keys[v][r][0];
                for (uint64_t i = 0; i < per_row; ++i) out.push_back(key);
            }
        }
        return out;
    }
    if (kind == 2) {
        uint64_t per_victim = budget / victims.size();
        uint64_t per_row = per_victim / static_cast<uint64_t>(rows);
        for (size_t v = 0; v < victims.size(); ++v) {
            for (int r = 0; r < rows; ++r) {
                for (uint64_t i = 0; i < per_row; ++i) {
                    out.push_back(table.keys[v][r][i % table.per_cell]);
                }
            }
        }
        return out;
    }
    uint64_t per_victim = budget / victims.size();
    for (size_t v = 0; v < victims.size(); ++v) {
        for (uint64_t i = 0; i < per_victim; ++i) out.push_back(victims[v]);
    }
    return out;
}
