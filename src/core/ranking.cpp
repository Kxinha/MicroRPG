// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Local Ranking leaderboard (ranking.gd) & Online Outbox (online.gd). No Raylib here.
#include "ranking.h"
#include "json.h"
#include "world.h"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

static std::string rank_today() {
    std::time_t now = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &now);
#else
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
#endif
    char b[32];
    std::snprintf(b, sizeof b, "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    return b;
}

bool Ranking::load(const std::string& file_path) {
    path = file_path;
    top.clear();
    std::ifstream f(path);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    Json root;
    if (!Json::parse(ss.str(), root) || root.type != Json::ARR) return false;
    for (const Json& j : root.a) {
        if (j.type != Json::OBJ) continue;
        RankEntry e;
        if (auto* v = j.get("run"))    e.run = v->s;
        if (auto* v = j.get("name"))   e.name = v->s;
        if (auto* v = j.get("cls"))    e.cls = v->s;
        if (auto* v = j.get("floor"))  e.floor = (int)v->n;
        if (auto* v = j.get("lv"))     e.lv = (int)v->n;
        if (auto* v = j.get("kills"))  e.kills = (int)v->n;
        if (auto* v = j.get("bosses")) e.bosses = (int)v->n;
        if (auto* v = j.get("asc"))    e.asc = (int)v->n;
        if (auto* v = j.get("mode"))   e.mode = v->s;
        if (auto* v = j.get("won"))    e.won = v->b;
        if (auto* v = j.get("date"))   e.date = v->s;
        top.push_back(e);
        if ((int)top.size() >= RANK_MAX) break;
    }
    return true;
}

bool Ranking::save() const {
    if (path.empty()) return false;
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    Json root = Json::array();
    for (const RankEntry& e : top) {
        Json j = Json::object();
        j.o["run"] = Json::str(e.run);
        j.o["name"] = Json::str(e.name);
        j.o["cls"] = Json::str(e.cls);
        j.o["floor"] = Json::num(e.floor);
        j.o["lv"] = Json::num(e.lv);
        j.o["kills"] = Json::num(e.kills);
        j.o["bosses"] = Json::num(e.bosses);
        j.o["asc"] = Json::num(e.asc);
        j.o["mode"] = Json::str(e.mode);
        j.o["won"] = Json::boolean(e.won);
        j.o["date"] = Json::str(e.date);
        root.a.push_back(std::move(j));
    }
    std::string tmp = path + ".tmp";
    std::ofstream f(tmp, std::ios::trunc);
    if (!f) return false;
    f << root.dump();
    f.close();
    if (!f) return false;
    fs::rename(tmp, path, ec);
    return !ec;
}

int Ranking::submit(RankEntry e, const std::string& date_override) {
    std::string dt = date_override.empty() ? rank_today() : date_override;
    bool found = false;
    for (RankEntry& old : top) {
        if (old.run == e.run) {
            found = true;
            if (e.score() >= old.score()) {
                e.date = old.date.empty() ? dt : old.date;
                old = e;
            } else {
                old.kills = std::max(old.kills, e.kills);
                old.lv = std::max(old.lv, e.lv);
            }
            break;
        }
    }
    if (!found) {
        e.date = dt;
        top.push_back(e);
    }
    std::sort(top.begin(), top.end(), [](const RankEntry& a, const RankEntry& b) {
        if (a.score() != b.score()) return a.score() > b.score();
        if (a.lv != b.lv) return a.lv > b.lv;
        return a.kills > b.kills;
    });
    if ((int)top.size() > RANK_MAX) top.resize(RANK_MAX);
    if (!path.empty()) save();
    for (size_t i = 0; i < top.size(); i++)
        if (top[i].run == e.run) return (int)i + 1;
    return -1;
}

void Ranking::clear() {
    top.clear();
    if (!path.empty()) {
        std::error_code ec;
        fs::remove(path, ec);
    }
}

RankEntry Ranking::entry_for(const World& w, const std::string& hero_name) {
    RankEntry e;
    e.run = std::to_string(w.map_seed) + "_1_" + w.hero.cls;
    e.name = hero_name.empty() ? "Hero" : hero_name;
    e.cls = w.hero.cls;
    e.floor = std::max(w.floor_num, w.hero.best_fl);
    e.lv = w.hero.lv;
    e.kills = w.hero.kills;
    e.bosses = w.hero.boss_kills;
    e.asc = w.hero.asc;
    e.mode = w.mode;
    e.won = w.won;
    return e;
}

// ---------- OnlineOutbox ----------

bool OnlineOutbox::load(const std::string& file_path, const std::string& endpoint) {
    path = file_path;
    url = endpoint;
    while (!url.empty() && url.back() == '/') url.pop_back();
    queue.clear();
    if (!enabled()) return false;
    std::ifstream f(path);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    Json root;
    if (!Json::parse(ss.str(), root) || root.type != Json::OBJ) return false;
    auto* u = root.get("url");
    auto* sc = root.get("scores");
    if (!u || u->s != url || !sc || sc->type != Json::OBJ) return false;
    for (const auto& [b, j] : sc->o) {
        if (j.type != Json::OBJ) continue;
        OnlineScore s;
        s.board = b;
        if (auto* v = j.get("pid"))   s.pid = v->s;
        if (auto* v = j.get("user"))  s.user = v->s;
        if (auto* v = j.get("name"))  s.name = v->s;
        if (auto* v = j.get("cls"))   s.cls = v->s;
        if (auto* v = j.get("floor")) s.floor = (int)v->n;
        if (auto* v = j.get("score")) s.score = (int)v->n;
        if (auto* v = j.get("t"))     s.t = (int)v->n;
        if (auto* v = j.get("lv"))    s.lv = (int)v->n;
        queue[b] = s;
    }
    return true;
}

bool OnlineOutbox::save() const {
    if (path.empty()) return false;
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    Json sc = Json::object();
    for (const auto& [b, s] : queue) {
        Json j = Json::object();
        j.o["board"] = Json::str(s.board);
        j.o["pid"] = Json::str(s.pid);
        j.o["user"] = Json::str(s.user);
        j.o["name"] = Json::str(s.name);
        j.o["cls"] = Json::str(s.cls);
        j.o["floor"] = Json::num(s.floor);
        j.o["score"] = Json::num(s.score);
        j.o["t"] = Json::num(s.t);
        j.o["lv"] = Json::num(s.lv);
        sc.o[b] = std::move(j);
    }
    Json root = Json::object();
    root.o["url"] = Json::str(url);
    root.o["scores"] = std::move(sc);
    std::string tmp = path + ".tmp";
    std::ofstream f(tmp, std::ios::trunc);
    if (!f) return false;
    f << root.dump();
    f.close();
    if (!f) return false;
    fs::rename(tmp, path, ec);
    return !ec;
}

bool OnlineOutbox::enqueue(const OnlineScore& s) {
    if (!enabled() || s.user.size() < 3 || s.pid.size() != 16) return false;
    auto it = queue.find(s.board);
    if (it != queue.end() && (it->second.score > s.score || (it->second.score == s.score && it->second.t <= s.t)))
        return false;
    queue[s.board] = s;
    if (!path.empty()) save();
    return true;
}

void OnlineOutbox::ack(const std::string& board) {
    if (queue.erase(board) > 0 && !path.empty()) save();
}
