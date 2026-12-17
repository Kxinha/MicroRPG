// LAN Multiplayer lobby screen (menu key 2, --screen multi). port: net.gd + chars.gd UI.
#pragma once
#include <string>
#include "../core/chars.h"
#include "../core/net.h"
#include "raylib.h"

struct MultiUI {
    std::string ip = "127.0.0.1";
    int port = NET_DEFAULT_PORT;
    int sel_char = 0;
    bool edit_ip = false;
    std::string note;
};

// Returns: 0 stay, 1 host game, 2 join game, -1 back to menu
int draw_multi_screen(CharRoster& roster, MultiUI& ui, const NetSession& net, int sw, int sh);
