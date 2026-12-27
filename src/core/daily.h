/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Daily Challenge (port of daily.gd): one shared UTC map per day, 30 floors, cruel scaling.
#pragma once
#include <cstdint>
#include <string>

struct World;

// port: main.gd DAILY_TALENT_COST, the Daily Challenge opens once 25 Soul Embers went into Eternal Talents
constexpr int DAILY_TALENT_COST = 25;
bool daily_unlocked(int embers_spent);
std::string daily_locked_text(int embers_spent); // "Spend 25 Soul Embers on Eternal Talents (3/25)"

std::string daily_utc_date();              // "YYYY-MM-DD" in UTC
uint64_t daily_seed(const std::string& date); // deterministic FNV-1a seed

struct DailyState {
    std::string date;
    int tries = 0;
    int best = 0;
    float best_t = 0.0f;
    bool dead = false;
    bool won = false;
    std::string cls;

    bool load_day(const std::string& path, const std::string& today);
    bool save(const std::string& path) const;
    bool begin(const std::string& path, const std::string& today, const std::string& hero_cls);
    bool track(const std::string& path, const World& w);
    std::string status_text(const std::string& today) const;
};
