/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Forge (+1..+10, Reforge, Void Infusion), Gems (gems.gd), Aspects (aspects.gd), Sets (sets.gd).
#pragma once
#include <string>
#include <vector>
#include "items.h"
#include "rng.h"

constexpr int UP_MAX = 10;
constexpr int GEM_KIND_N = 10;
constexpr int GEM_TIER_N = 5;
constexpr int ASP_N = 24;
constexpr int SET_N = 9;
constexpr int VOID_INFUSE_COST = 5;

// --- Gems (gems.gd) ---
struct GemKindDef { const char* name; const char* stat; int vals[GEM_TIER_N]; const char* fmt; };
extern const GemKindDef GEM_KINDS[GEM_KIND_N];

std::string gem_code(int kind, int tier);
bool gem_parse(const std::string& code, int& kind, int& tier);
std::string gem_name(const std::string& code);
const char* gem_stat(const std::string& code);
int gem_value(const std::string& code);
std::string gem_text(const std::string& code);
int gem_socket_max(int tier);
std::vector<std::string> gem_roll_sockets(int tier, Rng& rng);
int gem_fuse_cost(int tier, int fl);
int gem_drill_cost(const Gear& g, int fl);
int gem_unsocket_cost(const std::string& code, int fl);
int gem_item_bonus(const Gear& g, const std::string& stat);

// --- Aspects (aspects.gd) ---
struct AspectDef { const char* key; const char* name; const char* prefix; const char* fmt; int vals[4]; };
extern const AspectDef ASPECTS[ASP_N];

const AspectDef* asp_def(const std::string& key);
int asp_value(const std::string& key, int tier);
std::string asp_text(const std::string& key, int tier);
std::string asp_roll(int tier, Rng& rng);
int asp_extract_cost(int tier, int fl);
int asp_imprint_cost(int tier, int fl);

// --- Sets (sets.gd) ---
struct SetDef {
    const char* key; const char* name; const char* part;
    const char* m1; int v1; const char* m2; int v2;
    const char* aspect;
};
extern const SetDef SETS[SET_N];

const SetDef* set_def(const std::string& key);
std::string set_roll(int tier, int fl, Rng& rng);
int set_attune_cost(int tier, int fl);

// --- Forge helpers ---
int forge_upgrade_cost(const Gear& g);
int forge_upgraded_value(const Gear& g, int up);
int forge_reforge_cost(const Gear& g);
