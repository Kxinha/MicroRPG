/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The in-game HUD. port: hud.gd (globes, ability bar, dash and potion, stamina, XP, buffs, side
// buttons, tips, the card) and main.gd _draw_hud / _draw_objective (floor box, log line).
// Clicks are reported in Hud::click and applied by main.cpp on the next frame, like the bag.
#pragma once
#include <string>
#include <vector>
#include "render.h"
#include "settings.h"
#include "../core/goals.h"

// what a HUD click asks for
enum HudAct {
    HUD_NONE = -1,
    HUD_CAST = 0,     // + ability 0..6 (skill, spells 1 to 5, ultimate)
    HUD_RANK = 10,    // + ability 0..6: spend a point
    HUD_DASH = 20, HUD_POTION = 21,
    HUD_BAG = 30, HUD_TALENTS = 31, HUD_MAP = 32, HUD_PAUSE = 33,
    HUD_STAFF = 40,   // + staff spell 0..2 (keys 6, 7, 8)
};

struct TipLine { std::string text; Color col; };
struct Hud {
    int click = HUD_NONE;            // what the mouse released on this frame
    bool over = false;               // the mouse is over a HUD button (no attack then)
    float bmax[32]{};                // longest time seen of each running buff, for its sweep
    std::string log_seen; double log_at = 0;
    // the tooltip of this frame, drawn last
    bool tip_on = false; bool tip_below = false; Vector2 tip_at{}; std::string tip_title; std::vector<TipLine> tip_lines; Color tip_col{};
};

void hud_tip(Hud& h, Vector2 at, const std::string& title, std::vector<TipLine> lines, Color col, bool below = false);

// in_menu: the bag, ability screen or pause is open (only the card and floor box show)
// local_pid: 1 = host/solo, >= 2 = guest's assigned party pid
void draw_hud(World& w, const Art& art, const Settings& cfg, Hud& hud, int sw, int sh, bool auto_play, bool in_menu, int local_pid = 1);
void draw_perf_hud(int fps, bool net_active, int ping_ms, bool in_play);
void draw_goals_box(const RunGoals& goals, const World& w, int sw);
std::string short_num(int n); // 18000 -> "18.0k"
// port: hud.gd icon_of, text_of (SKILL_TEXT, ULT_TEXT), aug_text, rank_text: ability i of a class
// (0 skill, 1 to 5 spells, 6 ultimate), shared by the HUD tips and the T screen
std::string icon_of(const std::string& cls, int i);
const char* skill_text(const std::string& cls);
const char* ult_text(const std::string& cls);
std::string aug_text(const World& w, int i);
std::string rank_text(int up);
