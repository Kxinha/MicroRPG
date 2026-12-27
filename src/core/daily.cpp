// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "daily.h"

#include <filesystem>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>
#include "json.h"
#include "world.h"

std::string daily_utc_date() {
    std::time_t now = std::time(nullptr);
    std::tm g{};
#ifdef _WIN32
    gmtime_s(&g, &now);
#else
    gmtime_r(&now, &g);
#endif
    char b[40];
    std::snprintf(b, sizeof b, "%04d-%02d-%02d", g.tm_year + 1900, g.tm_mon + 1, g.tm_mday);
    return b;
}

// port: world.gd daily_seed (FNV-1a of "MicroRPG daily " + date)
uint64_t daily_seed(const std::string& date) {
    std::string s = "MicroRPG daily " + date;
    uint32_t h = 2166136261u;
    for (unsigned char c : s) h = ((h ^ c) * 16777619u) & 0x7fffffffu;
    return 1000ULL + (uint64_t)(h % 89999000u);
}

bool DailyState::load_day(const std::string& path, const std::string& today) {
    date = today; tries = 0; best = 0; best_t = 0.0f; dead = false; won = false; cls.clear();
    std::ifstream f(path);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    Json root;
    if (!Json::parse(ss.str(), root) || root.type != Json::OBJ) return false;
    if (const Json* d = root.get("date"); !d || d->s != today) return false;
    if (const Json* v = root.get("tries")) tries = (int)v->n;
    if (const Json* v = root.get("best")) best = (int)v->n;
    if (const Json* v = root.get("best_t")) best_t = (float)v->n;
    if (const Json* v = root.get("dead")) dead = v->b;
    if (const Json* v = root.get("won")) won = v->b;
    if (const Json* v = root.get("cls")) cls = v->s;
    return true;
}

bool DailyState::save(const std::string& path) const {
    if (path.empty()) return false;
    Json root = Json::object();
    root.o["date"] = Json::str(date);
    root.o["tries"] = Json::num(tries);
    root.o["best"] = Json::num(best);
    root.o["best_t"] = Json::num((double)best_t);
    root.o["dead"] = Json::boolean(dead);
    root.o["won"] = Json::boolean(won);
    root.o["cls"] = Json::str(cls);
    std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::trunc);
        if (!f) return false;
        f << root.dump();
        if (!f.good()) return false;
    }
    std::error_code ec; // std::filesystem::rename replaces the old file on Windows too, C rename() does not
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}

bool DailyState::begin(const std::string& path, const std::string& today, const std::string& hero_cls) {
    load_day(path, today);
    tries++;
    bool ranked = (tries == 1);
    if (ranked) cls = hero_cls;
    save(path);
    return ranked;
}

bool DailyState::track(const std::string& path, const World& w) {
    if (w.mode != "DAILY" || !w.daily_ranked || dead || won) return false;
    bool changed = false;
    if (w.floor_num > best) { best = w.floor_num; best_t = w.time_s; changed = true; }
    if (!w.hero.alive) { dead = true; changed = true; }
    if (w.won) { won = true; changed = true; }
    if (changed) save(path);
    return changed;
}

std::string DailyState::status_text(const std::string& today) const {
    if (date != today || tries == 0) return "Not tried yet today: your first run is the ranked one";
    if (won) return "Beaten today on floor 30. Further runs are practice";
    if (dead) return "Ranked run over on floor " + std::to_string(best) + ". Runs now are practice";
    return "Ranked run on floor " + std::to_string(best) + ", still alive";
}

bool daily_unlocked(int embers_spent) { return embers_spent >= DAILY_TALENT_COST; }
std::string daily_locked_text(int embers_spent) {
    return "Spend " + std::to_string(DAILY_TALENT_COST) + " Soul Embers on Eternal Talents (" + std::to_string(embers_spent) +
           "/" + std::to_string(DAILY_TALENT_COST) + ")";
}
