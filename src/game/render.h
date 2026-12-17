// Drawing of the world and the HUD with Raylib. Reads World, never changes it.
#pragma once
#include <string>
#include "raylib.h"
#include "../core/world.h"

struct Art {
    Texture2D tiles{};
    Texture2D actors{};
    Texture2D icons{};  // items.png: a row per kind, a column per rarity
    bool load(const std::string& dir); // false if a file is missing
    void unload();
};

struct View {
    float zoom = 1.5f; // 32 px tiles times this
    float tile() const { return 32.0f * zoom; }
    Vector2 off{};     // screen position of world (0, 0)
    void follow(const World& w, int sw, int sh);
    Vector2 to_screen(float x, float y) const { return {off.x + x * tile(), off.y + y * tile()}; }
    Vector2 to_world(Vector2 s) const { return {(s.x - off.x) / tile(), (s.y - off.y) / tile()}; }
};

void draw_world(const World& w, const Art& art, const View& v, int sw, int sh);
void draw_hud(const World& w, int sw, int sh, bool auto_play);
