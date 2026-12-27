/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Achievements of this PC (achievements.json) and Soul Ember rewards.
// port: achievements.gd (all 48 achievements). No Raylib here.
#pragma once
#include <map>
#include <string>
#include <vector>

struct World;
struct EternalTree;

struct AchDef {
    const char* id;
    const char* name;
    const char* desc;
    int embers;
    const char* group;
};

constexpr int ACH_N = 48;
extern const AchDef ACH_LIST[ACH_N];

int ach_find(const std::string& id);
int ach_embers_total();

struct Achievements {
    std::map<std::string, std::string> got; // id -> "YYYY-MM-DD"
    std::string path;

    bool load(const std::string& file_path);
    bool save() const;
    bool has(const std::string& id) const { return got.count(id) > 0; }

    // True when the hero in w satisfies achievement id.
    static bool done(const std::string& id, const World& w);

    // Checks all achievements against w; unlocks new ones, grants Soul Embers to et (if non-null),
    // saves to disk if path is set, and returns indices of newly unlocked achievements.
    std::vector<int> check(const World& w, EternalTree* et = nullptr, const std::string& date_override = "");
};
