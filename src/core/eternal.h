/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Eternal Talents (port of eternal.gd): a permanent tree paid with Soul Embers, kept for every hero of
// this PC, in every mode and every save. Soul Embers are rare on purpose: the whole tree costs 1506.
// Stored in $XDG_DATA_HOME/microrpg7/eternal.json. World only reads the flat EternalBonuses.
#pragma once
#include <map>
#include <string>
#include <vector>

constexpr int ET_BRANCH_N = 6;

// port: world.gd ember_out, Soul Embers earned this tick with the reason the Eternal history shows
struct EmberGain { int n = 0; std::string why, kind; };

struct EtBranchDef { const char* name; const char* sub; unsigned char r, g, b; };
extern const EtBranchDef ET_BRANCHES[ET_BRANCH_N];

enum class EtKind { Root, Node, Key, Grand, Bridge, Crown };
struct EtFx { std::string key; float val = 0; };
// port: eternal.gd _build, one node of the tree
struct EtNode {
    std::string id;            // "root", "0a", "3kB", "x4_0" (bridge of tier 4 right of branch 0), "crown"
    std::string name;
    int b = -1, b2 = -1;       // branch (-1 root and crown), second branch of a bridge
    int t = 0;                 // tier: 0 root, 1 to 9 branches, 10 crown
    float x = 0, y = 0;        // place in tree units (up is negative)
    int max = 1, cost = 1;     // ranks, embers per rank
    std::string icon;          // items.png kind of its icon
    EtKind kind = EtKind::Node;
    std::vector<EtFx> fx;      // bonus per rank, in the Godot order
    std::vector<std::string> req;  // one of these learned opens it
    std::vector<std::string> need; // all of these learned open it (bridges, crown)
    std::string ex;            // the other keystone of its pair, shut when this one is learned
};

const std::vector<EtNode>& et_nodes();
const EtNode* et_find(const std::string& id);
int et_gate(int tier);              // embers spent in the tree before a tier opens
const char* et_roman(int tier);     // ROOT, I .. IX, CROWN
int et_full_cost();                 // embers to learn everything one hero can hold (one keystone of each pair): 1506
std::string et_fx_text(const std::string& key, float v);    // "+3% damage"
std::string et_short_text(const std::string& key, float v); // the same in few words, for the summary
std::string et_node_text(const EtNode& d, int ranks);       // every bonus of a node at that rank
const std::vector<std::string>& et_fx_order();              // every bonus key, in the order they are listed
float et_cap(const std::string& key);                        // the most a bonus may reach, 0 = no cap
float et_radius(EtKind k);                                   // size of a node on the screen
int et_tier_icon(int tier);                                  // items.png rarity column of a tier's icon

// Flat summed bonuses (with the caps), passed to World::set_eternal
struct EternalBonuses {
    float dmg = 0, boss = 0, elite = 0, crit = 0, critd = 0, exec = 0, onkill = 0, ls = 0;
    float hp = 0, hplv = 0, def = 0, dr = 0, dodge = 0, thorn = 0, cheat = 0, maxhit = 0;
    float mana = 0, spell = 0, cdr = 0, ult = 0, mpcost = 0, ult0 = 0;
    float pot = 0, heal = 0, regen = 0, revive = 0, revhp = 0, care = 0, potfloor = 0, undying = 0;
    float spd = 0, spdcap = 0, aspd = 0, dash = 0, phase = 0, vis = 0;
    float gold = 0, xp = 0, shop = 0, luck = 0, drop = 0, bossdrop = 0, ember = 0, crown = 0;
};

struct EtHistory { std::string date; int n = 0; std::string why; };

struct EternalTree {
    int embers = 0;                  // to spend
    int earned = 0;                  // ever found
    std::map<std::string, int> ranks;
    int st_trial = 0, st_hard = 0, st_boss = 0; // embers found by kind (stats)
    std::vector<EtHistory> history;  // newest first, 20 at most

    int rank(const std::string& id) const;
    int spent() const;
    std::string why_not(const std::string& id) const; // why it cannot take one more rank now, "" when it can
    bool reachable(const std::string& id) const;      // only the price is missing
    bool learn(const std::string& id);
    void reset();                                     // every ember back
    void add(int n, const std::string& why, const std::string& kind); // embers found
    std::map<std::string, float> bonus_map() const;   // key -> value, capped
    EternalBonuses bonuses() const;
};

// Ranks that came from a file: only real nodes, never past their ranks, one keystone of each pair
std::map<std::string, int> et_clean(const std::map<std::string, int>& r);
bool load_eternal(const std::string& path, EternalTree& et);
bool save_eternal(const std::string& path, const EternalTree& et);
