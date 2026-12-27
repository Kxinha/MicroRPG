/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Helpers shared by the world drawing files (render.cpp ground and items, render_actors.cpp bodies and
// blows). Godot draws the world in 36 px tiles scaled by the zoom; here a Godot pixel is k = tile / 36.
#pragma once
#include "render.h"
#include "ui.h"

constexpr int SPECIAL_ROW = 13;                  // tiles.png row of doors, stairs, liquids and torches
Rectangle tile_cell(int col, int row);
uint32_t hash2(int x, int y);                    // port: main.gd _draw_ground_real hs
Color shade(Color c, float k);
float fire_at(const World& w, float x, float y); // port: _fire_at, light of the lit braziers
void prep_near_lit(const World& w, int x0, int x1, int y0, int y1); // filters w.lit to the visible screen once/frame
float light_at(const World& w, float x, float y);
bool seen(const World& w, float x, float y);
void unload_ground_cache();
Shader mod2x_shader(); // tint x2, so a tint of 0.5 is the art as it is and Godot's bright colors (up to 2) fit
void draw_actor_ex(const Art& art, const char* name, Vector2 c, float wd, float ht, float rot_deg, Color tint, bool flip);

// A Godot world pen for one frame: positions in tiles, sizes in Godot pixels
struct Pen {
    const World& w;
    const Art& art;
    const View& v;
    float k;   // canvas units per Godot pixel
    float T;   // one tile in canvas units
    float time;
    Vector2 at(float x, float y) const { return {v.off.x + x * T, v.off.y + y * T}; }
    void sprite(const char* name, Vector2 c, float px, bool flip = false, Color mod = WHITE) const { draw_actor(art, name, c, px * k, mod, flip); }
    void glow(Vector2 c, float r, Color col) const { ui::glow(c, r * k, col); }
    void circ(Vector2 c, float r, Color col) const { ui::circ(c, r * k, col); }
    void shadow(Vector2 c, float wd) const; // port: _shadow, a dark oval of half width wd
    void rect(Rectangle r, Color col) const { ui::dot(ui::DOT_SOLID, r, col); } // canvas units
    void arc(Vector2 c, float r, float a0, float a1, Color col, float width) const; // radians, Godot px
    void ring(Vector2 c, float r, Color col, float width) const { arc(c, r, 0, 6.2831853f, col, width); }
    void line(Vector2 a, Vector2 b, Color col, float width) const { DrawLineEx(a, b, width * k, col); }
    // port: _to in the world, outlined words that grow with the zoom; p = baseline, w in Godot px
    void words(Vector2 p, const std::string& s, int size, Color col, float wd = -1, int al = 0) const;
    void hp_bar(Vector2 p, float wd, float ratio) const; // port: _draw_hp
};
Color gcol(float r, float g, float b, float a = 1.0f); // a Godot Color (0..1)
// raylib fills only the triangles that turn one way on a y-down screen: this takes either way
inline void tri(Vector2 a, Vector2 b, Vector2 c, Color col) {
    if ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) > 0) { Vector2 t = b; b = c; c = t; }
    DrawTriangle(a, b, c, col);
}
inline void polyline(const Vector2* p, int n, Color col, float width) {
    for (int i = 0; i + 1 < n; i++) DrawLineEx(p[i], p[i + 1], width, col);
}
void fill_poly(const Vector2* p, int n, Color col); // port: draw_colored_polygon, concave shapes too
void glyph(const std::string& kind, Vector2 c, float s, Color col); // port: hud_fx.gd glyph, s in canvas units
const char* curse_glyph(const std::string& k); // port: curses.gd LIST glyph
Color curse_col(const std::string& k, bool is_void); // port: curses.gd col

void draw_bodies(const Pen& p);      // render_actors.cpp: monsters, minions, totems and ground spells, heroes
void draw_blows(const Pen& p);       // shots and slashes
void draw_numbers(const Pen& p);     // the floating damage numbers
void draw_items(const Pen& p);       // render_items.cpp: loot and the sanctuary stands
std::string type_words(const Enemy& e); // port: main.gd _type_words, "Slash hits, weak to Pierce"
