// Multiplayer screens (menu key 2, --screen multi): the lobby and "Join a game".
// port: main.gd _draw_multi, _draw_join and their keys.
#pragma once
#include <string>
#include <vector>
#include "../core/chars.h"
#include "../core/net.h"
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
