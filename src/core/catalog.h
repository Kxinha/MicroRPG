/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Item Catalog (codex.json): tracks every gear kind+rarity ever found, plus Void entities/essences.
// port: catalog.gd. No Raylib here.
#pragma once
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <string>
#include "items.h"

struct World;

struct FindCard {
    Gear gear;
    bool is_new = false;
    float t = 4.0f;
};

struct Catalog {
    std::map<std::string, int> found; // "Sword:4" -> floor, "v:B15", "v:b", "ve:0"
    std::string path;

    // Live find card queue
    bool has_card = false;
    FindCard card{};
    std::deque<FindCard> queue;

    bool load(const std::string& file_path);
    bool save() const;

    bool has(const std::string& id) const { return found.count(id) > 0; }
    int gear_found_count() const;
    int gear_total_count() const;

    // Scans hero gear/inv, visible Void enemies, and Void essences.
    void watch(float dt, const World& w);

    static std::string ratio_text(float one_in);
    static float one_in(Source s, int fl, int tier);

private:
    std::set<std::string> known_;
    uint64_t run_seed_ = 0;
    bool run_init_ = false;
    float scan_t_ = 0.0f;
};
