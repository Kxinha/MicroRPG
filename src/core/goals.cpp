// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Run Goals (port of goals.gd). No Raylib here.
#include "goals.h"
#include "eternal.h"
#include "json.h"
#include "rng.h"
#include "world.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;

namespace {
struct GoalDef { const char* id; const char* fmt; int base; float per_rank; int cap; };
const GoalDef GOAL_POOL[GOAL_POOL_N] = {
    {"kills",   "Slay %d enemies",                400, 120.0f, 20000},
    {"boss",    "Slay %d bosses",                   3,   0.8f,   200},
    {"bounty",  "Finish %d bounties",               3,   0.5f,   100},
    {"heat",    "Survive %d curses",                3,   0.4f,    27},
    {"floor",   "Reach floor %d",                  25,   6.0f,  2000},
    {"gamble",  "Wager %d times at the Gambler",    3,   0.5f,    60},
    {"nemesis", "Slay %d nemeses",                  1,  0.25f,    20},
    {"gems",    "Find %d gems",                     4,   0.8f,   150},
    {"pylons",  "Use %d pylons",                    3,   0.5f,    80},
    {"pacts",   "Seal %d pacts",                    2,   0.4f,    40},
    {"level",   "Reach level %d",                  25,   4.0f,  2000},
};

const GoalDef* goal_def(const std::string& id) {
    for (const auto& g : GOAL_POOL) if (id == g.id) return &g;
    return nullptr;
}
} // namespace

bool RunGoals::load(const std::string& file_path) {
    path = file_path;
    total = 0;
    rolled = false;
    std::ifstream f(path);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    Json root;
    if (!Json::parse(ss.str(), root) || root.type != Json::OBJ) return false;
    if (const Json* t = root.get("total")) total = (int)t->n;
    if (const Json* c = root.get("cur"); c && c->type == Json::OBJ) {
        if (const Json* sd = c->get("seed")) seed = (uint64_t)sd->n;
        const Json* ai = c->get("ids");
        const Json* an = c->get("need");
        const Json* ad = c->get("done");
        if (ai && an && ad && ai->a.size() == 3 && an->a.size() == 3 && ad->a.size() == 3) {
            for (int i = 0; i < 3; i++) {
                ids[(size_t)i] = ai->a[(size_t)i].s;
                need[(size_t)i] = (int)an->a[(size_t)i].n;
                done[(size_t)i] = ad->a[(size_t)i].b;
            }
            rolled = true;
        }
    }
    return true;
}

bool RunGoals::save() const {
    if (path.empty()) return false;
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    Json cur = Json::object();
    cur.o["seed"] = Json::num((double)seed);
    Json ai = Json::array(), an = Json::array(), ad = Json::array();
    for (int i = 0; i < 3; i++) {
        ai.a.push_back(Json::str(ids[(size_t)i]));
        an.a.push_back(Json::num(need[(size_t)i]));
        ad.a.push_back(Json::boolean(done[(size_t)i]));
    }
    cur.o["ids"] = std::move(ai);
    cur.o["need"] = std::move(an);
    cur.o["done"] = std::move(ad);
    Json root = Json::object();
    root.o["total"] = Json::num(total);
    root.o["cur"] = std::move(cur);
    std::string tmp = path + ".tmp";
    std::ofstream f(tmp, std::ios::trunc);
    if (!f) return false;
    f << root.dump();
    f.close();
    if (!f) return false;
    fs::rename(tmp, path, ec);
    return !ec;
}

void RunGoals::sync(uint64_t run_seed) {
    if (rolled && seed == run_seed) return;
    seed = run_seed;
    rolled = true;
    Rng lr(run_seed * 92821 + 17);
    std::vector<int> pool;
    for (int i = 0; i < GOAL_POOL_N; i++) pool.push_back(i);
    int rk = rank();
    for (int i = 0; i < 3; i++) {
        int pick = lr.below((int)pool.size());
        const GoalDef& gd = GOAL_POOL[pool[(size_t)pick]];
        pool.erase(pool.begin() + pick);
        ids[(size_t)i] = gd.id;
        need[(size_t)i] = std::min(gd.cap, gd.base + (int)std::floor(gd.per_rank * (float)rk));
        done[(size_t)i] = false;
    }
    if (!path.empty()) save();
}

int RunGoals::progress(const std::string& id, const World& w) {
    if (id == "kills")   return w.hero.kills;
    if (id == "boss")    return w.hero.boss_kills;
    if (id == "bounty")  return w.stat("bounties");
    if (id == "heat")    return w.curse_won;
    if (id == "floor")   return w.floor_num;
    if (id == "gamble")  return w.stat("gamble");
    if (id == "nemesis") return w.stat("nemesis");
    if (id == "gems")    return w.stat("gems");
    if (id == "pylons")  return w.stat("pylons");
    if (id == "pacts")   return w.stat("pacts");
    if (id == "level")   return w.hero.lv;
    return 0;
}

std::string RunGoals::text(const std::string& id, int need_val) {
    const GoalDef* gd = goal_def(id);
    if (!gd) return id;
    std::string out;
    for (const char* p = gd->fmt; *p; p++) {
        if (*p == '%' && p[1] == 'd') { out += std::to_string(need_val); p++; }
        else out += *p;
    }
    return out;
}

int RunGoals::check(const World& w, EternalTree* et) {
    if (w.mode == "DAILY") return 0;
    sync(w.map_seed);
    int paid = 0;
    for (int i = 0; i < 3; i++) {
        if (done[(size_t)i]) continue;
        if (progress(ids[(size_t)i], w) >= need[(size_t)i]) {
            done[(size_t)i] = true;
            total++;
            paid++;
            if (et) et->add(1, "Run goal: " + text(ids[(size_t)i], need[(size_t)i]), "goal");
        }
    }
    if (paid > 0) {
        if (done[0] && done[1] && done[2]) {
            paid += GOAL_BONUS_EMBERS;
            if (et) et->add(GOAL_BONUS_EMBERS, "All three run goals", "goal");
        }
        if (!path.empty()) save();
    }
    return paid;
}
