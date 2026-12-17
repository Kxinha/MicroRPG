// Drawing of the world and the HUD with Raylib. Reads World, never changes it.
#pragma once
#include <string>
#include <vector>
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

Color rarity_color(int tier);
void draw_icon(const Art& art, int col, int row, Vector2 c, float size, Color tint); // items.png cell
void draw_actor(const Art& art, const char* name, Vector2 c, float size, Color tint, bool flip = false); // actors.png cell by name
void draw_world(const World& w, const Art& art, const View& v, int sw, int sh);
void draw_shop(const World& w, int sw, int sh);                       // sanctuary strip, keys 1 to 6
std::vector<std::string> doll_layers(const std::string& cls, const std::array<Gear, SLOT_N>& gear);
void draw_doll_gear(const Art& art, const std::string& cls, const std::array<Gear, SLOT_N>& gear, Vector2 c, float size, bool flip, Color tint);
void draw_doll(const Art& art, const std::string& cls, Vector2 c, float size, bool flip = false); // a class with its starter weapon
