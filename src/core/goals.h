/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Run Goals (port of goals.gd): 3 deterministic goals per run seed, paying Soul Embers.
// Persisted in $XDG_DATA_HOME/microrpg7/goals.json. No Raylib here.
#pragma once
#include <array>
#include <cstdint>
#include <string>

struct World;
struct EternalTree;

constexpr int GOAL_POOL_N = 11;
constexpr int GOAL_BONUS_EMBERS = 2;

struct RunGoals {
    std::string path;
    int total = 0; // goals met on this PC, ever
    uint64_t seed = 0;
    bool rolled = false;
    std::array<std::string, 3> ids{};
    std::array<int, 3> need{};
    std::array<bool, 3> done{};

    bool load(const std::string& file_path);
    bool save() const;

    int rank() const { return total / 3; }
    void sync(uint64_t run_seed);
    int check(const World& w, EternalTree* et = nullptr); // returns Soul Embers paid this check

    static int progress(const std::string& id, const World& w);
    static std::string text(const std::string& id, int need_val);
};
