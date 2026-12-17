#include "render.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "actor_cells.h"

bool Art::load(const std::string& dir) {
    std::string t = dir + "/tiles.png", a = dir + "/actors.png", i = dir + "/items.png";
    if (!FileExists(t.c_str()) || !FileExists(a.c_str()) || !FileExists(i.c_str())) return false;
    tiles = LoadTexture(t.c_str());
    actors = LoadTexture(a.c_str());
    icons = LoadTexture(i.c_str());
    SetTextureFilter(icons, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(tiles, TEXTURE_FILTER_POINT);
    SetTextureFilter(actors, TEXTURE_FILTER_BILINEAR);
    return tiles.id != 0 && actors.id != 0;
}

void Art::unload() {
    UnloadTexture(tiles);
    UnloadTexture(actors);
    UnloadTexture(icons);
}

// rarity colors of the Godot item cards
static Color rarity_color(int tier) {
    const Color c[RARITY_N] = {{200, 200, 200, 255}, {90, 220, 90, 255}, {80, 150, 255, 255}, {190, 90, 255, 255},
                               {255, 160, 40, 255}, {255, 70, 70, 255}, {255, 230, 120, 255}, {170, 80, 255, 255}};
    return c[std::clamp(tier, 0, RARITY_N - 1)];
}

static void draw_icon(const Art& art, int col, int row, Vector2 c, float size, Color tint) {
    Rectangle src{(float)(col * 34 + 1), (float)(row * 34 + 1), 32, 32};
    DrawTexturePro(art.icons, src, {c.x - size / 2, c.y - size / 2, size, size}, {0, 0}, 0, tint);
}

void View::follow(const World& w, int sw, int sh) {
    off = {sw * 0.5f - w.hero.x * tile(), sh * 0.5f - w.hero.y * tile()};
}

// tiles.png: 34 px cells with a 1 px border, a row per biome (12 = sanctuary), row 13 the special tiles
static Rectangle tile_cell(int col, int row) { return {(float)(col * 34 + 1), (float)(row * 34 + 1), 32, 32}; }
constexpr int SPECIAL_ROW = 13;

static int actor_idx(const char* name) {
    for (const ActorCell& c : ACTOR_CELLS)
        if (std::strcmp(c.name, name) == 0) return c.idx;
    return -1;
}

static void draw_actor(const Art& art, const char* name, Vector2 c, float size, Color tint, bool flip = false) {
    int i = actor_idx(name);
    if (i < 0) { DrawCircleV(c, size * 0.3f, tint); return; }
    Rectangle src{(float)(i % ACTOR_COLS * ACTOR_PX), (float)(i / ACTOR_COLS * ACTOR_PX), (float)ACTOR_PX, (float)ACTOR_PX};
    if (flip) src.width = -src.width;
    DrawTexturePro(art.actors, src, {c.x - size / 2, c.y - size / 2, size, size}, {0, 0}, 0, tint);
}

static uint32_t hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static Color shade(Color c, float k) {
    k = std::clamp(k, 0.0f, 1.5f);
    return {(unsigned char)std::min(255.0f, c.r * k), (unsigned char)std::min(255.0f, c.g * k),
            (unsigned char)std::min(255.0f, c.b * k), c.a};
}

// How lit a point is: whole rooms on lit floors, a circle around the hero (and braziers) on dark ones
static float light_at(const World& w, float x, float y) {
    if (!w.dark) return 1.0f;
    float r = (float)w.sight();
    float d = std::sqrt((x - w.hero.x) * (x - w.hero.x) + (y - w.hero.y) * (y - w.hero.y));
    return std::clamp(1.15f - d / r, 0.08f, 1.0f);
}

void draw_world(const World& w, const Art& art, const View& v, int sw, int sh) {
    const float T = v.tile();
    int row = w.is_safe ? SANCTUARY_ROW : w.biome_idx();
    int x0 = std::max(0, (int)std::floor(-v.off.x / T) - 1), x1 = std::min(w.map.w, (int)std::ceil((sw - v.off.x) / T) + 1);
    int y0 = std::max(0, (int)std::floor(-v.off.y / T) - 1), y1 = std::min(w.map.h, (int)std::ceil((sh - v.off.y) / T) + 1);
    const char* liquid_names[] = {"ACID", "TAR", "FROST", "LAVA", "VOID"};
    int liquid_col = 7; // lava when the biome has none
    std::string_view lq = biome_def(w.biome_idx()).liquid;
    for (int i = 0; i < 5; i++) if (lq == liquid_names[i]) liquid_col = 4 + i;

    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            char c = w.map.at(x, y);
            Rectangle dst{v.off.x + x * T, v.off.y + y * T, T, T};
            float lit = light_at(w, x + 0.5f, y + 0.5f);
            Color tint = shade(WHITE, lit);
            uint32_t hs = hash2(x, y);
            if (c == tile::WALL) {
                // a wall only shows when it borders the floor, the rest stays black
                bool edge = false;
                for (int oy = -1; oy <= 1 && !edge; oy++)
                    for (int ox = -1; ox <= 1; ox++)
                        if (w.map.at(x + ox, y + oy) != tile::WALL && w.map.inside(x + ox, y + oy)) { edge = true; break; }
                if (edge) DrawTexturePro(art.tiles, tile_cell(6 + (int)(hs % 19 < 17 ? hs % 3 : 3), row), dst, {0, 0}, 0, shade(WHITE, lit * 0.8f));
                continue;
            }
            int fcol = hs % 10 < 8 ? (int)(hs % 3) : 3 + (int)(hs % 3);
            DrawTexturePro(art.tiles, tile_cell(fcol, row), dst, {0, 0}, 0, tint);
            Vector2 mid{dst.x + T / 2, dst.y + T / 2};
            switch (c) {
            case tile::DOOR: DrawTexturePro(art.tiles, tile_cell(0, SPECIAL_ROW), dst, {0, 0}, 0, tint); break;
            case tile::DOOR_OPEN: DrawTexturePro(art.tiles, tile_cell(1, SPECIAL_ROW), dst, {0, 0}, 0, tint); break;
            case tile::STAIRS:
                DrawTexturePro(art.tiles, tile_cell(w.stairs_unlocked() ? 2 : 3, SPECIAL_ROW), dst, {0, 0}, 0,
                               w.stairs_unlocked() ? Color{255, 230, 120, 255} : tint);
                break;
            case tile::POOL: DrawTexturePro(art.tiles, tile_cell(liquid_col, SPECIAL_ROW), dst, {0, 0}, 0, tint); break;
            case tile::TRAP: draw_actor(art, "spikes", mid, T, tint); break;
            case tile::SHRINE: draw_actor(art, "shrine", mid, T, tint); break;
            case tile::SPRING: draw_actor(art, "spring", mid, T, tint); break;
            case tile::BRAZIER: draw_actor(art, "brazier", mid, T, tint); break;
            case tile::BRAZIER_LIT: draw_actor(art, "brazier", mid, T, tint); draw_actor(art, "fire0", mid, T, WHITE); break;
            default: break;
            }
        }
    }

    for (const Item& it : w.items) {
        Vector2 c = v.to_screen(it.x, it.y);
        Color tint = shade(WHITE, light_at(w, it.x, it.y));
        if (it.k == 'G') {
            Color rc = rarity_color(it.gear.tier);
            if (it.gear.tier >= 2) { // a beam of the rarity color over good loot
                Color beam = rc; beam.a = 70;
                DrawRectangleV({c.x - 3, c.y - T * 1.2f}, {6, T * 1.2f}, beam);
            }
            DrawCircleV(c, T * 0.32f, Color{0, 0, 0, 120});
            draw_icon(art, it.gear.tier, items::icon_row(it.gear.kind), c, T * 0.62f, tint);
        }
        else if (it.k == '!') draw_icon(art, 0, items::MISC_ROW, c, T * 0.6f, tint);
        else if (it.k == 'C') draw_icon(art, 2, items::MISC_ROW, c, T * 0.8f, tint);
        else draw_icon(art, 1, items::MISC_ROW, c, T * 0.55f, tint);
    }

    for (const Enemy& e : w.enemies) {
        float lit = light_at(w, e.x, e.y);
        if (w.dark && lit < 0.2f) continue; // lost in the dark
        Vector2 c = v.to_screen(e.x, e.y);
        char name[8];
        if (e.boss) std::snprintf(name, sizeof name, "B%d", e.boss_kind);
        else std::snprintf(name, sizeof name, "%c0", e.k);
        float size = T * (e.boss ? 1.6f : 1.05f);
        Color tint = e.flash > 0 ? Color{255, 120, 120, 255} : shade(WHITE, lit);
        draw_actor(art, name, c, size, tint, e.x > w.hero.x);
        if (e.elite) DrawCircleLinesV(c, size * 0.45f, Color{255, 200, 60, 160});
        if (e.hp < e.max_hp) {
            float bw = size * 0.8f;
            DrawRectangleV({c.x - bw / 2, c.y - size / 2 - 6}, {bw, 4}, Color{40, 0, 0, 200});
            DrawRectangleV({c.x - bw / 2, c.y - size / 2 - 6}, {bw * e.hp / (float)e.max_hp, 4}, Color{220, 40, 40, 230});
        }
    }

    // the hero: a paper doll of base body, head and weapon
    {
        const Hero& h = w.hero;
        Vector2 c = v.to_screen(h.x, h.y);
        Color tint = h.flash > 0 ? Color{255, 130, 130, 255} : WHITE;
        if (!h.alive) tint = Color{120, 120, 120, 255};
        bool flip = h.fx < 0;
        std::string base = "base_" + h.cls, head = "head_" + h.cls, weap = w.weapon_type() + "_" + std::to_string(std::min(6, h.gear[WEAPON].tier));
        draw_actor(art, base.c_str(), c, T * 1.1f, tint, flip);
        draw_actor(art, head.c_str(), c, T * 1.1f, tint, flip);
        draw_actor(art, weap.c_str(), c, T * 1.1f, tint, flip);
    }

    for (const Slash& s : w.slashes) {
        Vector2 c = v.to_screen(s.x, s.y);
        DrawCircleLinesV(c, s.rad * T * 0.55f, s.crit ? Color{255, 210, 80, 220} : Color{230, 230, 255, 180});
    }

    for (const Float& f : w.floats) {
        Vector2 c = v.to_screen(f.x, f.y);
        Color col = f.kind == 1 ? Color{255, 210, 60, 255} : f.kind == 2 ? Color{90, 230, 110, 255}
                  : f.kind == 3 ? Color{255, 80, 80, 255} : f.kind == 4 ? Color{240, 220, 120, 255} : RAYWHITE;
        int fs = f.kind == 1 ? 22 : 18;
        int tw = MeasureText(f.text.c_str(), fs);
        Color a = col; a.a = (unsigned char)(255 * std::clamp(f.t / 0.5f, 0.0f, 1.0f));
        DrawText(f.text.c_str(), (int)c.x - tw / 2 + 1, (int)c.y + 1, fs, Color{0, 0, 0, a.a});
        DrawText(f.text.c_str(), (int)c.x - tw / 2, (int)c.y, fs, a);
    }
}

void draw_hud(const World& w, int sw, int sh, bool auto_play) {
    const Hero& h = w.hero;
    DrawRectangle(10, 10, 330, 118, Color{10, 8, 6, 200});
    DrawRectangleLines(10, 10, 330, 118, Color{150, 110, 60, 255});
    char buf[160];
    std::snprintf(buf, sizeof buf, "%s  F%d", w.biome_name().c_str(), w.floor_num);
    DrawText(buf, 20, 18, 20, Color{235, 210, 160, 255});
    DrawRectangle(20, 44, 300, 16, Color{50, 10, 10, 255});
    DrawRectangle(20, 44, (int)(300.0f * h.hp / std::max(1, h.max_hp)), 16, Color{200, 40, 40, 255});
    std::snprintf(buf, sizeof buf, "%d / %d", h.hp, h.max_hp);
    DrawText(buf, 150, 45, 14, RAYWHITE);
    // experience bar under the life bar
    DrawRectangle(20, 61, 300, 4, Color{20, 20, 40, 255});
    DrawRectangle(20, 61, (int)(300.0f * h.xp / std::max(1, w.xp_for_next(h.lv))), 4, Color{120, 140, 255, 255});
    std::snprintf(buf, sizeof buf, "%s LV %d   atk %d   potions %d   gold %d%s", h.cls.c_str(), h.lv, h.atk, h.pot, h.gold,
                  h.combo > 1 ? ("   x" + std::to_string(h.combo)).c_str() : "");
    DrawText(buf, 20, 68, 16, h.lv < w.req_level_for_next() ? Color{255, 170, 120, 255} : RAYWHITE);
    if (w.stairs_unlocked()) std::snprintf(buf, sizeof buf, "The stairs are open");
    else std::snprintf(buf, sizeof buf, "Enemies to slay: %d%s", w.enemies_left(), w.boss_alive() ? "  (boss alive)" : "");
    DrawText(buf, 20, 90, 16, w.stairs_unlocked() ? Color{255, 220, 110, 255} : Color{220, 200, 200, 255});
    DrawText(w.log_line.c_str(), 20, 108, 14, Color{190, 180, 160, 255});

    std::snprintf(buf, sizeof buf, "%d FPS%s", GetFPS(), auto_play ? "  AUTO" : "");
    DrawText(buf, sw - MeasureText(buf, 18) - 12, 12, 18, Color{160, 220, 160, 255});
    const char* help = "WASD move  Mouse/Space attack  E door  Q potion  F12 screenshot  PgDn next floor  F1 auto";
    DrawText(help, 12, sh - 24, 16, Color{170, 160, 140, 220});
    if (!h.alive) {
        const char* t = "YOU DIED   (R restarts)";
        int tw = MeasureText(t, 40);
        DrawText(t, sw / 2 - tw / 2, sh / 2 - 20, 40, Color{230, 50, 50, 255});
    }
}
