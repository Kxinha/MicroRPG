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
Color rarity_color(int tier) {
    const Color c[RARITY_N] = {{200, 200, 200, 255}, {90, 220, 90, 255}, {80, 150, 255, 255}, {190, 90, 255, 255},
                               {255, 160, 40, 255}, {255, 70, 70, 255}, {255, 230, 120, 255}, {170, 80, 255, 255}};
    return c[std::clamp(tier, 0, RARITY_N - 1)];
}

void draw_icon(const Art& art, int col, int row, Vector2 c, float size, Color tint) {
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

// port: main.gd _sprite + _sp_rect. Cells are PX wide with 1 px of margin all around (stride PX + 2),
// so filtering never bleeds into the next cell. A name that is not in the sheet draws nothing, like Godot.
void draw_actor(const Art& art, const char* name, Vector2 c, float size, Color tint, bool flip) {
    int i = actor_idx(name);
    if (i < 0) return;
    Rectangle src{(float)(i % ACTOR_COLS * (ACTOR_PX + 2) + 1), (float)(i / ACTOR_COLS * (ACTOR_PX + 2) + 1), (float)ACTOR_PX, (float)ACTOR_PX};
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

// How lit a point is. port: main.gd _draw_map light and _dark_near / _fire_at.
// Unexplored tiles are not drawn at all. Lit floors: seen tiles bright, remembered ones dim.
// Dark floors: a soft circle around the hero plus the light of lit braziers, remembered tiles almost black.
static float fire_at(const World& w, float x, float y) {
    float best = 0;
    for (V2i q : w.lit) {
        float d = std::sqrt((x - q.x - 0.5f) * (x - q.x - 0.5f) + (y - q.y - 0.5f) * (y - q.y - 0.5f));
        best = std::max(best, std::clamp(1.1f - d / (5.0f + 1.5f), 0.0f, 1.0f)); // BRAZIER_RAD + 1.5
    }
    return best;
}
static float light_at(const World& w, float x, float y) {
    bool vis = w.is_visible((int)x, (int)y);
    if (!w.dark) return vis ? 1.0f : 0.55f;
    if (!vis) return 0.07f;
    float r = (float)w.sight();
    float d = std::sqrt((x - w.hero.x) * (x - w.hero.x) + (y - w.hero.y) * (y - w.hero.y));
    float near = std::pow(std::clamp(1.0f - d / (r + 0.6f), 0.0f, 1.0f), 1.3f);
    return std::min(1.0f, 0.07f + std::max(near, fire_at(w, x, y)) * 1.5f);
}
static bool seen(const World& w, float x, float y) { return w.is_visible((int)x, (int)y); }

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
            if (!w.is_explored(x, y)) continue; // never seen: black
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

    // runes (floor 25+) and portals (floor 40+)
    for (const Rune& ru : w.runes) {
        if (!seen(w, ru.x, ru.y)) continue;
        Vector2 c = v.to_screen(ru.x, ru.y);
        Color col = ru.st == 2 ? Color{102, 235, 140, 220} : ru.st == 1 ? Color{255, 120, 80, 220} : Color{160, 120, 255, 220};
        Color fill = col; fill.a = 55;
        DrawCircleV(c, T * 0.55f, fill);
        DrawCircleLinesV(c, T * 0.55f, col);
        if (ru.st == 0 && ru.chg > 0) DrawCircleV(c, T * 0.55f * (ru.chg / 1.5f), Color{220, 190, 255, 120});
    }
    const Color PCOLS[3] = {{90, 190, 255, 230}, {210, 120, 255, 230}, {100, 240, 200, 230}};
    for (const Portal& pt : w.portals) {
        if (!seen(w, pt.x, pt.y)) continue;
        Vector2 c = v.to_screen(pt.x, pt.y);
        Color col = PCOLS[pt.pair % 3];
        Color fill = col; fill.a = 65;
        DrawCircleV(c, T * 0.48f, fill);
        DrawCircleLinesV(c, T * 0.48f, col);
        DrawCircleLinesV(c, T * 0.28f, WHITE);
    }

    for (const Item& it : w.items) {
        if (!seen(w, it.x, it.y)) continue;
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
        else if (it.k == 'J') {
            DrawCircleV(c, T * 0.45f, Color{255, 200, 60, 55});
            draw_actor(art, "trophy", c, T * 0.85f, Color{255, 210, 70, 255});
            if (std::hypot(it.x - w.hero.x, it.y - w.hero.y) < 1.4f) {
                std::string lbl = "Gambler (R) " + std::to_string(w.gambler_cost()) + "G";
                int tw = MeasureText(lbl.c_str(), 14);
                DrawText(lbl.c_str(), (int)c.x - tw / 2, (int)(c.y - T * 0.85f), 14, Color{255, 220, 90, 255});
            }
        } else if (it.k == 'H') {
            const char* spr = it.mk == "archer" ? "A0" : it.mk == "imp" ? "m_demon" : "m_golem";
            const char* nm = it.mk == "archer" ? "Archer" : it.mk == "imp" ? "Bound Imp" : "Guard";
            DrawCircleV(c, T * 0.42f, Color{255, 215, 140, 45});
            draw_actor(art, spr, c, T * 0.85f, Color{255, 235, 195, 255});
            if (std::hypot(it.x - w.hero.x, it.y - w.hero.y) < 1.4f) {
                std::string lbl = std::string("Hire ") + nm + " (R) " + std::to_string(w.merc_cost()) + "G";
                int tw = MeasureText(lbl.c_str(), 14);
                DrawText(lbl.c_str(), (int)c.x - tw / 2, (int)(c.y - T * 0.85f), 14, Color{255, 225, 150, 255});
            }
        }
        else if (it.k == 'T') {
            DrawCircleV(c, T * 0.42f, Color{191, 217, 255, 55});
            DrawCircleLinesV(c, T * 0.42f, Color{191, 217, 255, 220});
            if (std::hypot(it.x - w.hero.x, it.y - w.hero.y) < 1.4f) {
                std::string lbl = "Bat Familiar (R) " + std::to_string(w.pet_cost()) + "G";
                int tw = MeasureText(lbl.c_str(), 13);
                DrawText(lbl.c_str(), (int)c.x - tw / 2, (int)(c.y - T * 0.85f), 13, Color{191, 217, 255, 255});
            }
        } else if (it.k == 'B') {
            DrawCircleV(c, T * 0.44f, Color{255, 225, 110, 75});
            DrawCircleLinesV(c, T * 0.44f, Color{255, 225, 110, 240});
        }
        else if (it.k == 'P') {
            DrawCircleV(c, T * 0.46f, Color{150, 220, 255, 70});
            DrawCircleLinesV(c, T * 0.46f, Color{150, 220, 255, 220});
            if (std::hypot(it.x - w.hero.x, it.y - w.hero.y) < 1.8f && !w.event.offer_sold) {
                std::string lbl = "Ghost Merchant (R)";
                if (w.event.has_offer) lbl = w.event.offer_gear.name + " (R) " + std::to_string(w.event.offer_price) + "G";
                int tw = MeasureText(lbl.c_str(), 13);
                DrawText(lbl.c_str(), (int)c.x - tw / 2, (int)(c.y - T * 0.85f), 13, Color{170, 235, 255, 255});
            }
        }
        else if (it.k == 'M') {
            Color bg = it.sec ? Color{60, 60, 65, 110} : Color{115, 230, 191, 65};
            DrawCircleV(c, T * 0.42f, bg);
            if (!it.sec) {
                if (!it.mk.empty()) draw_actor(art, "sp_flame_wave", c, T * 0.52f, Color{242, 217, 140, 255});
                else draw_icon(art, it.gear.tier, items::icon_row(it.gear.kind), c, T * 0.58f, tint);
                if (std::hypot(it.x - w.hero.x, it.y - w.hero.y) < 0.95f) {
                    std::string nm = !it.mk.empty() ? (it.mk + " Scroll") : it.gear.name;
                    std::string lbl = nm + " (R) " + std::to_string(it.v) + "G";
                    int tw = MeasureText(lbl.c_str(), 13);
                    DrawText(lbl.c_str(), (int)c.x - tw / 2, (int)(c.y - T * 0.85f), 13, Color{115, 230, 191, 255});
                }
            }
        }
        else if (it.k == 'K') {
            bool wish = (it.mk == "deathwish" || it.mk == "lifeless");
            bool red = (it.mk == "famine" || it.mk == "gloom" || it.mk == "sloth" || it.mk == "ruin" || it.mk == "betrayal");
            Color col = wish ? Color{255, 68, 25, 230} : (red ? Color{255, 56, 46, 230} : Color{148, 76, 255, 230});
            Color fill = col; fill.a = 55;
            DrawCircleV(c, T * 0.48f, fill);
            DrawCircleLinesV(c, T * 0.48f, col);
            if (std::hypot(it.x - w.hero.x, it.y - w.hero.y) < 1.4f) {
                std::string lbl = "Bind " + it.mk + " (R)";
                int tw = MeasureText(lbl.c_str(), 14);
                DrawText(lbl.c_str(), (int)c.x - tw / 2, (int)(c.y - T * 0.85f), 14, col);
            }
        } else if (it.k == 'Y') {
            Color col = it.mk == "fortune" ? Color{255, 217, 64, 230} : it.mk == "aegis" ? Color{115, 191, 255, 230}
                      : it.mk == "conduit" ? Color{178, 217, 255, 230} : it.mk == "arcane" ? Color{204, 115, 255, 230}
                      : Color{255, 90, 64, 230};
            Color fill = col; fill.a = 70;
            DrawCircleV(c, T * 0.42f, fill);
            DrawCircleLinesV(c, T * 0.42f, col);
        } else if (it.k == 'A') {
            Color col{217, 38, 64, 235};
            DrawCircleV(c, T * 0.46f, Color{217, 38, 64, 65});
            DrawCircleLinesV(c, T * 0.46f, col);
            if (std::hypot(it.x - w.hero.x, it.y - w.hero.y) < 1.4f) {
                std::string lbl = "Pact of " + it.mk + " (R)";
                int tw = MeasureText(lbl.c_str(), 14);
                DrawText(lbl.c_str(), (int)c.x - tw / 2, (int)(c.y - T * 0.85f), 14, col);
            }
        }
        else if (it.k == 'S') {
            DrawCircleV(c, T * 0.34f, Color{242, 217, 140, 75});
            draw_actor(art, "sp_flame_wave", c, T * 0.55f, Color{242, 217, 140, 255});
        }
        else if (it.k == '!') draw_icon(art, 0, items::MISC_ROW, c, T * 0.6f, tint);
        else if (it.k == 'C') draw_icon(art, 2, items::MISC_ROW, c, T * 0.8f, tint);
        else draw_icon(art, 1, items::MISC_ROW, c, T * 0.55f, tint);
    }

    for (const Enemy& e : w.enemies) {
        if (!seen(w, e.x, e.y) || w.hunter_hidden(e)) continue; // out of sight or unseen Hunter
        float lit = light_at(w, e.x, e.y);
        Vector2 c = v.to_screen(e.x, e.y);
        char name[8];
        if (e.boss) std::snprintf(name, sizeof name, "B%d", e.boss_kind);
        else std::snprintf(name, sizeof name, "%c0", e.k);
        float size = T * (e.boss ? 1.6f : 1.05f);
        Color tint = e.flash > 0 ? Color{255, 120, 120, 255} : shade(WHITE, lit);
        draw_actor(art, name, c, size, tint, e.x > w.hero.x);
        if (e.elite) DrawCircleLinesV(c, size * 0.45f, Color{255, 200, 60, 160});
        if (e.wanted) DrawCircleLinesV(c, size * 0.55f, Color{255, 190, 90, 230});
        if (e.nem > 0) DrawCircleLinesV(c, size * 0.60f, Color{255, 76, 64, 240});
        if (e.hp < e.max_hp || e.shd > 0) {
            float bw = size * 0.8f;
            DrawRectangleV({c.x - bw / 2, c.y - size / 2 - 6}, {bw, 4}, Color{40, 0, 0, 200});
            DrawRectangleV({c.x - bw / 2, c.y - size / 2 - 6}, {bw * e.hp / (float)e.max_hp, 4}, Color{220, 40, 40, 230});
            if (e.shd > 0) {
                float sk = std::clamp((float)e.shd / std::max(1.0f, (float)e.max_hp * 0.3f), 0.0f, 1.0f);
                DrawRectangleV({c.x - bw / 2, c.y - size / 2 - 11}, {bw * sk, 3}, Color{90, 220, 255, 235});
            }
        }
    }

    // spell ground: fire, poison, frost, holy circles, traps, rain, storms
    for (const Ground& g : w.grounds) {
        if (!seen(w, g.x, g.y)) continue;
        Vector2 c = v.to_screen(g.x, g.y);
        Color col{255, 140, 40, 70};
        switch (g.kind) {
        case GroundKind::Toxic: col = {110, 220, 80, 70}; break;
        case GroundKind::Frost: col = {150, 210, 255, 70}; break;
        case GroundKind::Holy: col = {255, 235, 140, 45}; break;
        case GroundKind::Trap: col = {200, 200, 200, 90}; break;
        case GroundKind::Rain: col = {200, 220, 255, 45}; break;
        case GroundKind::StormTotem: col = {120, 160, 255, 50}; break;
        case GroundKind::Storm: case GroundKind::Bones: col = {230, 230, 230, 40}; break;
        default: break;
        }
        float r = g.kind == GroundKind::Trap ? 0.35f : g.r;
        DrawCircleV(c, r * T, col);
        col.a = 160;
        DrawCircleLinesV(c, r * T, col);
    }

    // boss ground attacks: the ring warns, the fill grows until it hits; Burden is gold
    for (const Zone& z : w.zones) {
        Vector2 c = v.to_screen(z.x, z.y);
        float k = 1.0f - z.t / std::max(0.01f, z.max);
        Color edge = z.soak ? Color{255, 210, 80, 230} : z.slow ? Color{120, 200, 255, 220} : Color{255, 60, 40, 220};
        Color fill = edge; fill.a = (unsigned char)(50 + 90 * k);
        DrawCircleV(c, z.rad * T * k, fill);
        DrawCircleLinesV(c, z.rad * T, edge);
    }
    if (w.has_mut("Collapse") && w.col_r0 > 0) {
        Vector2 sc = v.to_screen((float)w.stairs.x + 0.5f, (float)w.stairs.y + 0.5f);
        DrawCircleLinesV(sc, w.collapse_radius() * T, Color{255, 70, 50, 220});
    }
    if (w.reaper.active && w.reaper.on) {
        Vector2 rc = v.to_screen(w.reaper.x, w.reaper.y);
        DrawCircleV(rc, T * 0.85f, Color{200, 20, 40, 80});
        draw_actor(art, "reaper", rc, T * 1.45f, Color{255, 190, 200, 255}, w.reaper.x > w.hero.x);
    }
    for (const Enemy& e : w.enemies) // Crush wind up: a closing ring on the hero
        if (e.cr_t > 0) DrawCircleLinesV(v.to_screen(w.hero.x, w.hero.y), T * (0.6f + e.cr_t * 0.5f), Color{255, 40, 40, 230});
    if (w.hero.chan_t > 0) { // casting: a bar over the hero
        Vector2 c = v.to_screen(w.hero.x, w.hero.y);
        float k = 1.0f - w.hero.chan_t / std::max(0.01f, w.hero.chan_max);
        DrawRectangle((int)(c.x - T * 0.5f), (int)(c.y - T * 0.95f), (int)T, 4, Color{30, 30, 60, 220});
        DrawRectangle((int)(c.x - T * 0.5f), (int)(c.y - T * 0.95f), (int)(T * k), 4, Color{150, 170, 255, 255});
    }
    if (w.hero.hide_t > 0) DrawCircleLinesV(v.to_screen(w.hero.x, w.hero.y), T * 0.6f, Color{160, 160, 160, 160});
    if (w.hero.doom_t > 0) DrawCircleV(v.to_screen(w.hero.x, w.hero.y), T * 0.75f, Color{140, 40, 200, 70});

    // minions of the hero: sprites from Godot main.gd (size in Godot pixels / 34 per tile)
    for (const Minion& t : w.minions) {
        Vector2 c = v.to_screen(t.x, t.y);
        const char* spr = t.mk == "archer" ? "A0" : (t.mk == "golem" || t.mk == "fgolem" || t.mk == "igolem") ? "m_golem"
                        : (t.mk == "demon" || t.mk == "imp") ? "m_demon"
                        : (t.mk == "wolf" || t.mk == "plague") ? "m_wolf"
                        : (t.mk == "totem" || t.mk == "sprite" || t.mk == "seraph") ? "totem" : "skel";
        float sz = T * (t.mk == "golem" ? 50.0f : t.mk == "demon" ? 88.0f : t.mk == "wolf" ? 34.0f : 36.0f) / 34.0f;
        float fade = t.mhp > 0 ? 1.0f : std::min(1.0f, t.t / 1.5f);
        Color tint = (t.mk == "skel" || t.mk == "archer" || t.mk == "golem") ? Color{217, 255, 224, 255} : WHITE;
        if (t.hit_t > 0) tint = Color{255, 140, 140, 255};
        tint.a = (unsigned char)(255 * fade);
        if (t.mk == "demon") DrawCircleV(c, sz * 0.4f, Color{255, 100, 25, 60});
        draw_actor(art, spr, c, sz, tint, false);
        if (t.mhp > 0 && t.hp < t.mhp) {
            float bw = sz * 0.7f;
            DrawRectangleV({c.x - bw / 2, c.y - sz / 2 - 5}, {bw, 3}, Color{0, 30, 0, 200});
            DrawRectangleV({c.x - bw / 2, c.y - sz / 2 - 5}, {bw * t.hp / (float)t.mhp, 3}, Color{80, 220, 90, 230});
        }
    }

    // trial altar (world.gd)
    if (w.trial.present && seen(w, w.trial.x, w.trial.y)) {
        Vector2 tc = v.to_screen(w.trial.x, w.trial.y);
        Color col = w.trial.wave > 0 ? Color{255, 80, 60, 230} : Color{255, 195, 70, 230};
        Color fill = col; fill.a = 55;
        DrawCircleV(tc, T * 0.6f, fill);
        DrawCircleLinesV(tc, T * 0.6f, col);
        if (w.trial.wave == 0 && w.trial.chg > 0.0f)
            DrawCircleV(tc, T * 0.6f * (w.trial.chg / 1.5f), Color{255, 210, 90, 120});
    }
    // bat familiar pet
    if (w.hero.has_pet && (w.is_safe || !w.curse_has("betrayal"))) {
        Vector2 pc = v.to_screen(w.hero.pet_x, w.hero.pet_y);
        DrawCircleV(pc, T * 0.24f, Color{160, 190, 255, 210});
        DrawCircleLinesV(pc, T * 0.24f, WHITE);
    }

    // LAN party allies (up to 5 guests in the same room)
    for (const PartyHero& ph : w.party) {
        if (!seen(w, ph.x, ph.y)) continue;
        Vector2 c = v.to_screen(ph.x, ph.y);
        Color tint = ph.flash > 0 ? Color{255, 130, 130, 255} : (ph.alive ? WHITE : Color{120, 120, 120, 255});
        draw_doll_gear(art, ph.cls, ph.gear, c, T * 1.1f, ph.fx < 0, tint);
        int tw = MeasureText(ph.name.c_str(), 12);
        DrawText(ph.name.c_str(), (int)c.x - tw / 2, (int)(c.y - T * 0.9f), 12, Color{140, 220, 255, 255});
        if (ph.hp < ph.max_hp && ph.max_hp > 0) {
            float bw = T * 0.8f;
            DrawRectangleV({c.x - bw / 2, c.y - T * 0.65f}, {bw, 4}, Color{40, 0, 0, 200});
            DrawRectangleV({c.x - bw / 2, c.y - T * 0.65f}, {bw * ph.hp / (float)ph.max_hp, 4}, Color{80, 220, 110, 235});
        }
    }

    // the hero: a paper doll of base body, head and weapon
    {
        const Hero& h = w.hero;
        Vector2 c = v.to_screen(h.x, h.y);
        Color tint = h.flash > 0 ? Color{255, 130, 130, 255} : WHITE;
        if (!h.alive) tint = Color{120, 120, 120, 255};
        bool flip = h.fx < 0;
        draw_doll_gear(art, h.cls, h.gear, c, T * 1.1f, flip, tint);
        int seer = w.gpow("Amulet");
        if (seer > 0 && !w.enemies.empty() && (int)w.enemies.size() <= seer) {
            for (const Enemy& e : w.enemies) {
                if (e.hp <= 0) continue;
                V2 d = V2{e.x - h.x, e.y - h.y}.norm();
                Vector2 tip{c.x + d.x * T * 1.15f, c.y + d.y * T * 1.15f};
                Vector2 b1{tip.x - d.x * 8 - d.y * 5, tip.y - d.y * 8 + d.x * 5};
                Vector2 b2{tip.x - d.x * 8 + d.y * 5, tip.y - d.y * 8 - d.x * 5};
                DrawTriangle(tip, b1, b2, Color{255, 215, 85, 210});
            }
        }
    }

    for (const Shot& shot : w.shots) { // arrows and bolts: a short streak along the flight
        if (!seen(w, shot.x, shot.y)) continue;
        Vector2 c = v.to_screen(shot.x, shot.y);
        V2 d = V2{shot.vx, shot.vy}.norm();
        Color col = shot.from_hero ? (shot.crit ? Color{255, 220, 90, 255} : Color{170, 220, 255, 255}) : Color{255, 90, 60, 255};
        DrawLineEx({c.x - d.x * T * 0.35f, c.y - d.y * T * 0.35f}, c, T * 0.08f, col);
        DrawCircleV(c, T * 0.07f, col);
    }
    for (const Enemy& e : w.enemies) { // a charge about to start: a red line where it will run
        if (e.tele_t <= 0) continue;
        Vector2 a = v.to_screen(e.x, e.y), b = v.to_screen(e.x + e.chg_dx * 2.0f, e.y + e.chg_dy * 2.0f);
        DrawLineEx(a, b, T * 0.12f, Color{255, 40, 40, 140});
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

// ---------- shop and bag ----------

void draw_shop(const World& w, int sw, int sh) {
    if (!w.is_safe) return;
    const char* names[6] = {"+2 ATK", "+6 LIFE", "+1 DEF", "SPEED+SIGHT", "POTION", "BAG +5"};
    int bw = 150, gap = 8, total = 6 * bw + 5 * gap;
    int x0 = sw / 2 - total / 2, y0 = sh - 160; // over the ability bar (main.gd SHOP_Y)
    DrawText("SANCTUARY SHOP  (keys 1 to 6)", x0, y0 - 22, 18, Color{235, 210, 160, 255});
    for (int i = 0; i < 6; i++) {
        int cost = w.shop_cost(i + 1);
        bool can = w.hero.gold >= cost && cost < 999999;
        Rectangle r{(float)(x0 + i * (bw + gap)), (float)y0, (float)bw, 54};
        DrawRectangleRec(r, Color{18, 14, 10, 225});
        DrawRectangleLinesEx(r, 1, can ? Color{200, 160, 80, 255} : Color{90, 70, 50, 255});
        char buf[64];
        std::snprintf(buf, sizeof buf, "%d  %s", i + 1, names[i]);
        DrawText(buf, (int)r.x + 8, (int)r.y + 7, 16, can ? RAYWHITE : Color{130, 120, 110, 255});
        if (cost >= 999999) std::snprintf(buf, sizeof buf, "MAX");
        else std::snprintf(buf, sizeof buf, "%dG", cost);
        DrawText(buf, (int)r.x + 8, (int)r.y + 30, 16, can ? Color{255, 210, 90, 255} : Color{150, 90, 80, 255});
    }
}

// port: main.gd _doll, the layers of a hero from back to front ("~" = mirrored off hand weapon)
std::vector<std::string> doll_layers(const std::string& cls, const std::array<Gear, SLOT_N>& g) {
    std::vector<std::string> out;
    auto tier = [](const Gear& x) { return std::to_string(std::min(6, x.tier)); };
    out.push_back(g[BACK].v > 0 ? "Cloak_" + tier(g[BACK]) : "cape_" + cls);
    out.push_back("base_" + cls);
    out.push_back("legs_" + cls);
    if (g[FEET].v > 0) out.push_back("boots_" + tier(g[FEET]));
    const std::string& ak = g[ARMOR].kind;
    if (g[ARMOR].v > 0 && (ak == "armor" || ak == "Leather" || ak == "Robe"))
        out.push_back(std::string(ak == "armor" ? "armor_" : ak == "Leather" ? "leather_" : "robe_") + tier(g[ARMOR]));
    else {
        int ci = 0;
        for (int k = 0; k < class_count(); k++) if (class_at(k).name == cls) ci = k;
        out.push_back("body_start_" + std::to_string(ci));
    }
    const std::string& hk = g[HEAD].kind;
    if (g[HEAD].v > 0 && (hk == "Helm" || hk == "Hood" || hk == "Hat"))
        out.push_back(std::string(hk == "Helm" ? "helm_" : hk == "Hood" ? "hood_" : "hat_") + tier(g[HEAD]));
    else out.push_back("head_" + cls);
    std::string wk = g[WEAPON].kind.empty() ? std::string(items::class_weapons(cls)[0]) : g[WEAPON].kind;
    out.push_back(wk + "_" + tier(g[WEAPON]));
    const std::string& ok = g[OFF].kind;
    if (g[OFF].v > 0 && (ok == "Shield" || ok == "Buckler")) out.push_back(ok + "_" + tier(g[OFF]));
    else out.push_back("off_" + cls);
    return out;
}

// port: _draw_doll, a dark outline around the whole hero, then the layers
void draw_doll_gear(const Art& art, const std::string& cls, const std::array<Gear, SLOT_N>& gear, Vector2 c, float size, bool flip, Color tint) {
    std::vector<std::string> layers = doll_layers(cls, gear);
    float o = size / 26.0f;
    Color oc{0, 0, 0, (unsigned char)(217 * tint.a / 255)};
    const Vector2 d4[4] = {{o, 0}, {-o, 0}, {0, o}, {0, -o}};
    for (Vector2 d : d4)
        for (const std::string& n : layers) draw_actor(art, n.c_str(), {c.x + d.x, c.y + d.y}, size, oc, flip);
    for (const std::string& n : layers) draw_actor(art, n.c_str(), c, size, tint, flip);
}

// A hero of a class as the menus show it: the starter gear
void draw_doll(const Art& art, const std::string& cls, Vector2 c, float size, bool flip) {
    World tmp;
    tmp.hero.cls = cls;
    std::array<Gear, SLOT_N> g{};
    for (int sl = 0; sl < SLOT_N; sl++) g[(size_t)sl] = tmp.default_gear(sl);
    draw_doll_gear(art, cls, g, c, size, flip, WHITE);
}
