/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Save files (save.cpp): JSON, one per slot, meta for the load screen.
#pragma once
#include <string>
#include <vector>
#include "json.h"
#include "world.h"

constexpr int MAX_SLOTS = 3;

struct SaveMeta {
    bool ok = false;
    int floor = 1, lv = 1, gold = 0, goal = 0;
    bool won = false;
    bool alive = true;
    std::string cls, biome, mode = "ENDLESS";
    std::string day; // the UTC day of a Daily Challenge save
    std::string name; // the hero's name (the host of a multiplayer save)
    std::vector<std::string> friends; // multiplayer saves: "name class level" of every friend kept in it
    bool resumable() const { return ok && !won && alive; }
};

std::string save_text(const World& w);
bool load_text(const std::string& text, World& w);  // false (and w untouched) on a broken save
SaveMeta read_meta(const std::string& text);
bool save_file(const World& w, const std::string& path);
bool read_file(const std::string& path, std::string& out);
bool load_file(const std::string& path, World& w);
std::string slot_path(const std::string& dir, int slot);
std::string daily_save_path(const std::string& dir); // the one Daily Challenge save
