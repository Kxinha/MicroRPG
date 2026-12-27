/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Drawing of the world and the HUD with Raylib. Reads World, never changes it.
#pragma once
#include <string>
#include <vector>
#include "raylib.h"
#include "../core/world.h"

struct Art {
    Texture2D tiles{};    // the dungeon ground, drawn smooth
    Texture2D tiles_px{}; // the same picture drawn crisp: the brick wall behind the menus
    Texture2D actors{};
    Texture2D icons{};  // items.png: a row per kind, a column per rarity
    bool load(const std::string& dir); // false if a file is missing
    void unload();
};

struct View {
    float zoom = 0.7f; // port: main.gd TILE 36 times zoom (0.65 to 1.0), in canvas units
    float tile() const { return 36.0f * zoom; }
    Vector2 off{};     // screen position of world (0, 0)
    int local_pid = 1; // 1 = host/solo, >= 2 = guest's party pid
    bool hi = true;    // high graphics: moving lights, floor decals, vignette
    bool show_names = false; // true while ACT_INFO (TAB) is held: show hero name+level tags
    void follow(const World& w, int sw, int sh, int local_pid = 1);
    Vector2 to_screen(float x, float y) const { return {off.x + x * tile(), off.y + y * tile()}; }
    Vector2 to_world(Vector2 s) const { return {(s.x - off.x) / tile(), (s.y - off.y) / tile()}; }
};

Color rarity_color(int tier);
void draw_icon(const Art& art, int col, int row, Vector2 c, float size, Color tint); // items.png cell
void draw_actor(const Art& art, const char* name, Vector2 c, float size, Color tint, bool flip = false); // actors.png cell by name
void draw_world(const World& w, const Art& art, const View& v, int sw, int sh);
void draw_boss_bar(const World& w, int sw, int sh);     // over the world, under the HUD (main.gd order)
void draw_floor_banner(const World& w, int sw, int sh);
void draw_enemy_radar(const World& w, int sw, int sh, int local_pid = 1);
Color ping_color(const std::string& k); // port: main.gd PING_COL
std::vector<std::string> doll_layers(const std::string& cls, const std::array<Gear, SLOT_N>& gear);
void draw_doll_gear(const Art& art, const std::string& cls, const std::array<Gear, SLOT_N>& gear, Vector2 c, float size, bool flip, Color tint);
void draw_doll(const Art& art, const std::string& cls, Vector2 c, float size, bool flip = false); // a class with its starter weapon
