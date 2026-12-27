/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Multiplayer screens (menu key 2, --screen multi): the lobby and "Join a game".
// port: main.gd _draw_multi, _draw_join and their keys.
#pragma once
#include <string>
#include <vector>
#include "../core/chars.h"
#include "../core/net.h"
#include "../core/save.h"
#include "render.h"

struct MultiUI {
    int page = 0;                 // 0 Multiplayer, 1 Join a game
    std::string addr;             // what was typed or pasted on the Join page ("" shows the hint)
    int sel_char = -1;            // roster character that plays, -1 = none chosen yet
    std::string error;            // why the last host or join failed
    std::string copied_ip;        // the address just copied, its button says "Copied" for 1.5 s
    double copied_t = -99.0;
    std::vector<NetAddr> addrs;   // this PC's addresses, read again every 5 s
    double addr_t = -99.0;

    const RosterChar* chosen(const CharRoster& r) const;
};

// Returns 0 stay, 1 host a game, 2 join the address in ui.addr, -1 back to the menu
int draw_multi_screen(const CharRoster& roster, MultiUI& ui, const Art& art, int sw, int sh);

// port: main.gd _draw_mp_slots, "HOST A GAME": the 3 multiplayer saves (world, host and every friend).
// Returns the slot clicked (1 to 3) or -1. error: why the last host failed (red line).
int draw_mp_slots(const SaveMeta metas[MAX_SLOTS], int sel, const std::string& error, const Art& art, int sw, int sh);

// port: main.gd _draw_heroes, "JOIN A GAME": guest picks a saved hero on this host (up to 6 slots) or creates a new one.
// Returns 0..5 to continue offers[i], 100..105 to delete offers[i-100], -2 for new hero, -3 to leave, -1 to stay.
int draw_heroes_screen(const std::string& addr, bool offers_in, const std::vector<HeroOffer>& offers,
                       int& sel, const std::string& error, const Art& art, int sw, int sh);

// port: chars.gd draw_welcome + its keys, asked once at the first start: the name on the online ranking.
// Types into name (cleaned like CharRoster::clean_user). Returns true when Enter or Start is pressed.
bool draw_welcome(std::string& name, const std::string& note, const Art& art, int sw, int sh);
