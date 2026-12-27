// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Item Catalog (codex.json), ported from catalog.gd.
#include "catalog.h"
#include "data.h"
#include "json.h"
#include "save.h"
#include "world.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

bool Catalog::load(const std::string& file_path) {
    path = file_path;
    found.clear();
    std::ifstream f(path);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    Json root;
    if (!Json::parse(ss.str(), root) || root.type != Json::OBJ) return false;
    const Json* fn = root.get("found");
    if (fn && fn->type == Json::OBJ) {
        for (const auto& [k, v] : fn->o) found[k] = (int)v.n;
    }
    return true;
}

bool Catalog::save() const {
    if (path.empty()) return false;
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    Json fn = Json::object();
    for (const auto& [k, v] : found) fn.o[k] = Json::num(v);
    Json root = Json::object();
    root.o["found"] = std::move(fn);
    std::string tmp = path + ".tmp";
    std::ofstream f(tmp, std::ios::trunc);
    if (!f) return false;
    f << root.dump();
    f.close();
    if (!f) return false;
    fs::rename(tmp, path, ec);
    return !ec;
}

int Catalog::gear_found_count() const {
    int n = 0;
    for (const auto& [id, fl] : found) {
        (void)fl;
        if (id.empty() || id[0] != 'v') n++;
    }
    return n;
}

int Catalog::gear_total_count() const {
    return items_data::NAMES_N * RARITY_N;
}

void Catalog::watch(float dt, const World& w) {
    if (has_card) {
        card.t -= dt;
        if (card.t <= 0.0f) has_card = false;
    }
    if (!has_card && !queue.empty()) {
        card = queue.front();
        queue.pop_front();
        has_card = true;
    }
    scan_t_ -= dt;
    if (scan_t_ > 0.0f) return;
    scan_t_ = 0.3f;

    bool first = !run_init_ || run_seed_ != w.map_seed;
    if (first) {
        run_init_ = true;
        run_seed_ = w.map_seed;
        known_.clear();
        queue.clear();
    }
    bool dirty = false;
    auto check_gear = [&](const Gear& g) {
        if (g.empty() || g.kind.empty() || g.v <= 0) return;
        std::string key = g.name + "|" + std::to_string(g.tier) + "|" + std::to_string(g.v0 > 0 ? g.v0 : g.v);
        if (known_.count(key)) return;
        known_.insert(key);
        std::string id = g.kind + ":" + std::to_string(g.tier);
        bool is_new = !found.count(id);
        if (is_new) { found[id] = w.floor_num; dirty = true; }
        if (!first && (is_new || g.tier >= 3)) queue.push_back({g, is_new, 4.0f});
    };
    for (int s = 0; s < SLOT_N; s++) check_gear(w.hero.gear[(size_t)s]);
    for (const Gear& g : w.hero.inv) check_gear(g);

    if (w.biome_idx() == VOID_BIOME) {
        for (const Enemy& e : w.enemies) {
            if (!w.is_visible((int)e.x, (int)e.y)) continue;
            // port: any boss of the Void is a lord, the rest by VoidR.DEFS
            if (e.boss) {
                std::string id = "v:B" + std::to_string(e.boss_kind);
                if (!found.count(id)) { found[id] = w.floor_num; dirty = true; }
            } else if (void_kind(e.k)) {
                std::string id = std::string("v:") + e.k;
                if (!found.count(id)) { found[id] = w.floor_num; dirty = true; }
            }
        }
    }
    for (int i = 0; i < VOID_LORDS_N; i++) {
        if (w.hero.ve[(size_t)i] > 0) {
            std::string id = "ve:" + std::to_string(i);
            if (!found.count(id)) { found[id] = w.floor_num; dirty = true; }
        }
    }
    if (dirty && !path.empty()) save();
}

float Catalog::one_in(Source s, int fl, int tier) {
    if (tier < 0 || tier >= RARITY_N || tier >= VOID_T) return 0.0f;
    float dc = items::drop_chance(s);
    auto od = items::odds(s, fl, 1.0f);
    float sum = 0.0f;
    for (float x : od) sum += x;
    if (sum <= 0.0f || od[(size_t)tier] <= 0.0f || dc <= 0.0f) return 0.0f;
    float p = dc * (od[(size_t)tier] / sum);
    return p > 0.0f ? 1.0f / p : 0.0f;
}

std::string Catalog::ratio_text(float n) {
    if (n <= 0.0f) return "never";
    if (n < 1.02f) return "always";
    char b[32];
    if (n < 10.0f) { std::snprintf(b, sizeof b, "1 in %.1f", (double)n); return b; }
    if (n >= 10000.0f) { std::snprintf(b, sizeof b, "1 in %.1fK", (double)n / 1000.0); return b; }
    std::snprintf(b, sizeof b, "1 in %d", (int)std::lround(n));
    return b;
}
