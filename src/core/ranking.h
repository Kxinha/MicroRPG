/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Local Ranking leaderboard (ranking.gd) & Online Outbox queue (online.gd). No Raylib here.
#pragma once
#include <map>
#include <string>
#include <vector>

struct World;

constexpr int RANK_MAX = 10;

struct RankEntry {
    std::string run;
    std::string name = "Hero";
    std::string cls = "Warrior";
    int floor = 1;
    int lv = 1;
    int kills = 0;
    int bosses = 0;
    int asc = 0;
    std::string mode = "ENDLESS";
    bool won = false;
    std::string date;

    int score() const { return asc * 100 + floor; }
};

struct Ranking {
    std::string path;
    std::vector<RankEntry> top;

    bool load(const std::string& file_path);
    bool save() const;
    int submit(RankEntry e, const std::string& date_override = ""); // returns 1-based rank or -1
    void clear();

    static RankEntry entry_for(const World& w, const std::string& hero_name = "Hero");
};

// Persistent outbox for online ranking submissions (online.gd)
struct OnlineScore {
    std::string board, pid, user, name, cls;
    int floor = 1, score = 0, t = 0, lv = 1;
};

struct OnlineOutbox {
    std::string path;
    std::string url;
    std::map<std::string, OnlineScore> queue;

    bool enabled() const { return !url.empty(); }
    bool load(const std::string& file_path, const std::string& endpoint);
    bool save() const;
    bool enqueue(const OnlineScore& s);
    void ack(const std::string& board);
};
