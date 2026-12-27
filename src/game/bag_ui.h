/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The inventory screen (I). port: bag.gd. The worn pieces around the hero with the stat sheet, the bag
// as a 5 x 4 grid with pages, the lower box (G cycles Forge, Gems, Aspects, Sets), the detail of the
// picked piece and the Drop gold box (N). Every action is a World call.
#pragma once
#include <string>
#include "render.h"
#include "settings.h"
#include "../core/net.h"

struct BagUI {
    int sel = 0;              // < 100 a bag cell, 100 + slot a worn piece
    int page = 0;
    int act = 0;              // what the mouse asked this frame (BagAct), done by bag_keys
    double last_click = 0;
    int last_sel = -1;
    int tab = 0;              // lower box: 0 Forge, 1 Gems, 2 Aspects, 3 Sets
    int asp_sel = 0, set_sel = 0;
    int ess_sel = -1;         // the Essence the Void forge uses (TAB), -1 = the one there is most of
    std::string gem_sel;      // gem picked in the pouch
    int sock = -1;            // socket clicked to take its gem out
    std::string hint;         // what a full bag switch does, while the mouse is on it
    bool gold_open = false;   // the Drop gold box
    std::string gold_amt;     // the amount typed there
    bool rmb_equip = true;    // false when Inventory itself is bound to right mouse button
    bool want_catalog = false; // C: main opens the catalog at cat_kind / cat_tier
    std::string cat_kind;
    int cat_tier = 0;
};
enum BagAct {
    B_NONE, B_EQUIP, B_SELL, B_LOCK, B_SORT, B_JUNK, B_ALL, B_AEQ, B_SFL, B_SWP,
    B_UPGRADE, B_REFORGE, B_DRILL, B_EXTRACT, B_SOCKET, B_FUSE, B_IMPRINT, B_ATTUNE, B_VOID, B_OFFHAND,
    B_DROP, B_TAB, B_ASP_PREV, B_ASP_NEXT, B_SET_PREV, B_SET_NEXT, B_UNSOCKET, B_GOLD, B_GOLD_GO, B_CATALOG
};

void draw_bag_screen(const World& w, const Art& art, const Settings& cfg, BagUI& ui, int sw, int sh);
std::string power_text(const Gear& g); // "25% of hits set the enemy on fire", "" when that rarity has none
std::string power_line(const Gear& g); // what its value gives: "damage", "defense"...
// keys of bag.gd plus what the mouse asked; false when the bag closes (Esc or Inventory key)
bool bag_keys(World& w, BagUI& ui, const Settings& cfg, NetSession* net = nullptr);
