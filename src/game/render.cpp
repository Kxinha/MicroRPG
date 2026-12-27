// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "render_util.h"
#include "hud.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <unordered_map>
#include "actor_cells.h"
#include "rlgl.h"

bool Art::load(const std::string& dir) {
    std::string t = dir + "/tiles.png", a = dir + "/actors.png", i = dir + "/items.png";
    if (!FileExists(t.c_str()) || !FileExists(a.c_str()) || !FileExists(i.c_str())) return false;
    tiles = LoadTexture(t.c_str());
    tiles_px = LoadTexture(t.c_str());
    actors = LoadTexture(a.c_str());
    icons = LoadTexture(i.c_str());
    // port: main.gd draws with TEXTURE_FILTER_NEAREST (crisp item icons and menu bricks); the ground layer
    // (_ground) is LINEAR and the HD actors are a CanvasTexture with linear filtering
    SetTextureFilter(icons, TEXTURE_FILTER_POINT);
    SetTextureFilter(tiles_px, TEXTURE_FILTER_POINT);
#if defined(MRPG_SOFTWARE)
    // MicroRPG-software.exe: the processor paints every pixel; POINT reads 1 texel instead of 4 (bilinear)
    SetTextureFilter(tiles, TEXTURE_FILTER_POINT);
    SetTextureFilter(actors, TEXTURE_FILTER_POINT);
#else
    SetTextureFilter(tiles, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(actors, TEXTURE_FILTER_BILINEAR);
#endif
    return tiles.id != 0 && tiles_px.id != 0 && actors.id != 0;
}

void Art::unload() {
    unload_ground_cache();
    UnloadTexture(tiles);
    UnloadTexture(tiles_px);
    UnloadTexture(actors);
    UnloadTexture(icons);
}

// rarity colors of the Godot item cards
Color rarity_color(int tier) {
    // port: main.gd _rarity_col (Void is starlight)
    const Color c[RARITY_N] = {{209, 214, 224, 255}, {89, 230, 115, 255}, {89, 166, 255, 255}, {191, 102, 255, 255},
                               {255, 166, 38, 255}, {255, 64, 115, 255}, {255, 235, 89, 255}, {140, 255, 235, 255}};
    return c[std::clamp(tier, 0, RARITY_N - 1)];
}

void draw_icon(const Art& art, int col, int row, Vector2 c, float size, Color tint) {
    Rectangle src{(float)(col * 34 + 1), (float)(row * 34 + 1), 32, 32};
    DrawTexturePro(art.icons, src, {c.x - size / 2, c.y - size / 2, size, size}, {0, 0}, 0, tint);
}

static Vector2 local_hero_pos(const World& w, int pid) {
    if (pid > 1) {
        for (const PartyHero& ph : w.party) if (ph.pid == pid) return {ph.x, ph.y};
    }
    return {w.hero.x, w.hero.y};
}

static float min_hero_dist(const World& w, float x, float y) {
    float best = 9999.0f;
    if (w.hero.alive || w.party.empty()) best = std::hypot(x - w.hero.x, y - w.hero.y);
    for (const PartyHero& ph : w.party) {
        if (!ph.alive) continue;
        float d = std::hypot(x - ph.x, y - ph.y);
        if (d < best) best = d;
    }
    return best;
}

void View::follow(const World& w, int sw, int sh, int pid) {
    local_pid = pid;
    Vector2 p = local_hero_pos(w, pid);
    off = {sw * 0.5f - p.x * tile(), sh * 0.5f - p.y * tile()};
}

// tiles.png: 34 px cells with a 1 px border, a row per biome (12 = sanctuary), row 13 the special tiles
Rectangle tile_cell(int col, int row) { return {(float)(col * 34 + 1), (float)(row * 34 + 1), 32, 32}; }

static int actor_idx(const char* name) {
    static const std::unordered_map<std::string_view, int> map = [] {
        std::unordered_map<std::string_view, int> m;
        m.reserve(std::size(ACTOR_CELLS) * 2);
        for (const ActorCell& c : ACTOR_CELLS) m.emplace(c.name, c.idx);
        return m;
    }();
    auto it = map.find(name);
    return it == map.end() ? -1 : it->second;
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

// port: main.gd _draw_ground_real hs, a fixed number per tile (which floor art, torch, decal)
// the same, stretched and turned around its middle (port: a sprite under draw_set_transform)
void draw_actor_ex(const Art& art, const char* name, Vector2 c, float wd, float ht, float rot_deg, Color tint, bool flip) {
    int i = actor_idx(name);
    if (i < 0) return;
    Rectangle src{(float)(i % ACTOR_COLS * (ACTOR_PX + 2) + 1), (float)(i / ACTOR_COLS * (ACTOR_PX + 2) + 1), (float)ACTOR_PX, (float)ACTOR_PX};
    if (flip) src.width = -src.width;
    DrawTexturePro(art.actors, src, {c.x, c.y, wd, ht}, {wd / 2, ht / 2}, rot_deg, tint);
}

uint32_t hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = ((h ^ (h >> 13)) * 1274126177u) & 0x7fffffffu;
    return (h ^ (h >> 16)) & 0xffffffu;
}

Color shade(Color c, float k) {
    k = std::clamp(k, 0.0f, 1.5f);
    return {(unsigned char)std::min(255.0f, c.r * k), (unsigned char)std::min(255.0f, c.g * k),
            (unsigned char)std::min(255.0f, c.b * k), c.a};
}

// How lit a point is. port: main.gd _draw_map light and _dark_near / _fire_at.
// Unexplored tiles are not drawn at all. Lit floors: seen tiles bright, remembered ones dim.
// Dark floors: a soft circle around the hero plus the light of lit braziers, remembered tiles almost black.
namespace {
std::vector<V2i> g_near_lit;
bool g_near_lit_ready = false;
} // namespace

void prep_near_lit(const World& w, int x0, int x1, int y0, int y1) {
    g_near_lit.clear();
    const int pad = 8; // BRAZIER_RAD (5) + 1.5 + margin
    for (V2i q : w.lit)
        if (q.x >= x0 - pad && q.x <= x1 + pad && q.y >= y0 - pad && q.y <= y1 + pad) g_near_lit.push_back(q);
    g_near_lit_ready = true;
}

float fire_at(const World& w, float x, float y) {
    const auto& src = g_near_lit_ready ? g_near_lit : w.lit;
    constexpr float INV_R = 1.0f / 6.5f;
    constexpr float MAX_D2 = 7.15f * 7.15f; // beyond this, 1.1 - d/6.5 <= 0
    float best = 0.0f;
    for (V2i q : src) {
        float dx = x - (float)q.x - 0.5f, dy = y - (float)q.y - 0.5f;
        float d2 = dx * dx + dy * dy;
        if (d2 >= MAX_D2) continue;
        float v = 1.1f - std::sqrt(d2) * INV_R;
        if (v > best) {
            best = v;
            if (best >= 1.0f) return 1.0f;
        }
    }
    return best;
}
float light_at(const World& w, float x, float y) {
    bool vis = w.is_visible((int)x, (int)y);
    if (!w.dark) return vis ? 1.0f : 0.55f;
    if (!vis) return 0.07f;
    float r = (float)w.sight();
    float d = min_hero_dist(w, x, y);
    float near = std::pow(std::clamp(1.0f - d / (r + 0.6f), 0.0f, 1.0f), 1.3f);
    return std::min(1.0f, 0.07f + std::max(near, fire_at(w, x, y)) * 1.5f);
}
bool seen(const World& w, float x, float y) { return w.is_visible((int)x, (int)y); }

// ---------- the ground ----------
// port: main.gd _draw_ground_real. Tiles take the Godot light: seen tiles of a lit floor are drawn
// brighter than the art (x1.2 to x1.7 near the hero), remembered ones at 0.6; on a dark floor only the
// hero's torch and the lit braziers show anything. Walls get a dark face with a lit top edge, the floor
// a soft shade at the foot of the walls, lit floors torches on the walls, every biome its bones and moss.
namespace {
// port: main.gd DECALS, a list per tiles row (biome)
const char* const DECALS[12][4] = {{"d_bone", "blood0", "d_moss1", nullptr}, {"d_moss1", "d_moss2", "d_bone", nullptr},
    {"d_moss3", "d_moss4", "d_mold1", nullptr}, {"d_bone", "d_bone", "blood2", nullptr}, {"d_bone", "d_moss2", nullptr, nullptr},
    {"d_mold2", "d_mold3", "d_moss1", nullptr}, {"d_bone", "blood3", nullptr, nullptr}, {"d_bone", "blood1", "d_mold4", nullptr},
    {"blood4", "blood5", "d_mold1", "goo1"}, {"d_bone", "blood0", "blood6", nullptr}, {"d_bone", "blood2", "blood5", "d_bone"},
    {"d_bone", "d_mold4", "d_bone", "blood6"}};
struct Liquid { const char* name; int col; Color glow; };
const Liquid LIQUIDS[5] = {{"ACID", 4, {102, 255, 77, 255}}, {"TAR", 5, {191, 153, 89, 255}}, {"FROST", 6, {128, 217, 255, 255}},
                           {"LAVA", 7, {255, 140, 38, 255}}, {"VOID", 8, {153, 89, 255, 255}}};
struct Anim { Vector2 at; float rad, speed; Color col; bool soft; };
Color lc_col(float r, float g, float b, float k) { // a light color for the x2 shader (1.0 = the art as it is)
    auto c = [k](float v) { return (unsigned char)std::lround(std::clamp(v * k * 0.5f, 0.0f, 1.0f) * 255); };
    return {c(r), c(g), c(b), 255};
}
} // namespace
Shader mod2x_shader() {
    static Shader sh{};
    static bool tried = false;
    if (!tried) {
        tried = true;
        if (rlGetVersion() == RL_OPENGL_SOFTWARE) return sh; // the software renderer has no shaders: plain tints
        const char* fs =
#if defined(GRAPHICS_API_OPENGL_ES2)
            "#version 100\nprecision mediump float;\n"
#else
            "#version 120\n"
#endif
            "varying vec2 fragTexCoord;\nvarying vec4 fragColor;\nuniform sampler2D texture0;\nuniform vec4 colDiffuse;\n"
            "void main() {\n    vec4 t = texture2D(texture0, fragTexCoord);\n"
            "    gl_FragColor = vec4(t.rgb * fragColor.rgb * 2.0, t.a * fragColor.a) * colDiffuse;\n}\n";
        sh = LoadShaderFromMemory(nullptr, fs);
    }
    return sh;
}

// Static ground cache: bakes tiles, walls, wall shades, torches, decals, and static overlays into one
// RenderTexture2D so combat frames draw the entire dungeon floor in a single DrawTexturePro call.
namespace {
struct GroundCache {
    RenderTexture2D rt{};
    int x0 = 0, y0 = 0, tw = 0, th = 0; // cached tile rectangle [x0..x0+tw) x [y0..y0+th)
    int cell_px = 0;
    int map_rev = -1, vis_rev = -1, floor_num = -1, hx = -999, hy = -999;
    bool stairs_open = false, hi = true, dark = false;
    std::vector<Anim> anims; // breathing lights kept for High graphics overlay
    bool valid = false;
} g_gcache;
bool g_last_filter_hi = true;
} // namespace

void unload_ground_cache() {
    if (g_gcache.rt.id) UnloadRenderTexture(g_gcache.rt);
    g_gcache.rt = {};
    g_gcache.valid = false;
    g_gcache.anims.clear();
}

static void draw_ground_tiles(const World& w, const Art& art, const View& v, int x0, int x1, int y0, int y1, std::vector<Anim>& anims_out, bool bake_static_glows) {
    const float T = v.tile(), k = T / 36.0f; // Godot draws the world in 36 px tiles, here k canvas units each
    const int row = w.is_safe ? SANCTUARY_ROW : w.biome_idx();
    const bool dark = w.dark, hi = v.hi;
    const bool vd_stars = w.biome_idx() == VOID_BIOME && hi; // stardust only on the high graphics
    const float rad = (float)w.sight();
    // Collect light centers for host + all alive party heroes so guests illuminate floors too
    Vector2 lights[6];
    int light_n = 0;
    if (w.hero.alive || w.party.empty()) lights[light_n++] = {std::floor(w.hero.x) + 0.5f, std::floor(w.hero.y) + 0.5f};
    for (const PartyHero& ph : w.party) {
        if (ph.alive && light_n < 6) lights[light_n++] = {std::floor(ph.x) + 0.5f, std::floor(ph.y) + 0.5f};
    }
    auto nearest_light = [&](float ax, float ay) {
        float best = 9999.0f;
        for (int i = 0; i < light_n; i++) {
            float dx = ax - lights[i].x, dy = ay - lights[i].y;
            float d2 = dx * dx + dy * dy;
            if (d2 < best) best = d2;
        }
        return std::sqrt(best);
    };
    // every realm of 100 floors tints the stone its own way
    static const float REALM_TINT[5][3] = {{1, 1, 1}, {1.12f, 0.86f, 0.94f}, {0.84f, 1.1f, 0.92f}, {1.14f, 1.04f, 0.78f}, {0.86f, 0.94f, 1.2f}};
    const float* tint = REALM_TINT[((w.floor_num - 1) / 100) % 5];
    const Liquid* liq = &LIQUIDS[3];
    std::string_view lq = biome_def(w.biome_idx()).liquid;
    for (const Liquid& l : LIQUIDS) if (lq == l.name) liq = &l;
    struct Shade { Rectangle r; ui::DotPart part; Color col; bool flip; };
    struct Over { char kind; int x, y; uint32_t hs; Color col; };
    static std::vector<Shade> shades;
    static std::vector<Over> over;
    struct Torch { Rectangle r; bool lit; };
    static std::vector<Torch> torches;
    shades.clear(); over.clear(); anims_out.clear(); torches.clear();
    const Shader sh = mod2x_shader();
    // Skip custom GLSL fragment shader in Low/software mode: saves shader switches & per-pixel LLVM cost
    const bool shader_on = hi && sh.id > 0;
    if (shader_on) BeginShaderMode(sh);
    auto wallish = [&](int x, int y) { char c = w.map.at(x, y); return c == tile::WALL || c == tile::SECRET; };
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            if (!w.is_explored(x, y)) continue; // never seen: black
            const Vector2 pos{v.off.x + (float)x * T, v.off.y + (float)y * T};
            const Vector2 mid{pos.x + T * 0.5f, pos.y + T * 0.5f};
            const bool vis = w.is_visible(x, y);
            const float ax = (float)x + 0.5f, ay = (float)y + 0.5f;
            float light = 0.6f, warm = 0.0f, fire = 0.0f;
            if (dark) {
                light = 0.05f; // remembered but unseen: almost black
                if (vis) { // port: _dark_near, the hero's torch and the lit braziers
                    float d = nearest_light(ax, ay);
                    fire = fire_at(w, ax, ay);
                    float near = std::max(std::pow(std::clamp(1.0f - d / (rad + 0.6f), 0.0f, 1.0f), 1.3f), fire);
                    light = 0.07f + near * 1.5f;
                    warm = near * 0.3f;
                }
            } else if (vis) {
                float d = nearest_light(ax, ay);
                light = std::clamp(1.75f - d / (rad + 1.0f) * 0.5f, 1.2f, 1.7f);
            }
            const float lr = light * (1.0f + warm * 0.5f) * tint[0], lg = light * tint[1], lb = light * (1.0f - warm) * tint[2];
            const Color lc = shader_on ? lc_col(lr, lg, lb, 1.0f) : shade(WHITE, std::min(light, 1.0f));
            const char ch = w.map.at(x, y);
            const uint32_t hs = hash2(x, y);
            const Rectangle rc{pos.x, pos.y, T, T};
            if (ch == tile::WALL || ch == tile::SECRET) {
                Color wc = shader_on ? lc_col(lr, lg, lb, 0.8f) : shade(WHITE, std::min(light, 1.0f) * 0.8f);
                DrawTexturePro(art.tiles, tile_cell(6 + (int)(hs % 19 < 17 ? hs % 3 : 3), row), rc, {0, 0}, 0, wc);
                bool front = y + 1 < w.map.h && !wallish(x, y + 1);
                if (front) { // the face of the wall: darker, with a lit edge on top, so walls stand up from the floor
                    shades.push_back({{pos.x, pos.y + T - 12 * k, T, 12 * k}, ui::DOT_SOLID, Color{0, 0, 0, 128}, false});
                    auto e = [](float c) { return (unsigned char)std::lround(std::clamp(c, 0.0f, 1.0f) * 255); };
                    shades.push_back({{pos.x, pos.y + T - 13 * k, T, 1.5f * k}, ui::DOT_SOLID, Color{e(lr), e(lg), e(lb), 56}, false});
                    if (!dark && !w.is_safe && hs % 9 == 0 && ch == tile::WALL && w.is_explored(x, y + 1)) { // torches on lit floors
                        torches.push_back({rc, vis});
                        anims_out.push_back({{mid.x, mid.y + 6 * k}, 62, 9, Color{255, 153, 51, (unsigned char)(vis ? 66 : 26)}, true});
                    }
                }
                if (ch == tile::SECRET && vis) over.push_back({'%', x, y, hs, lc});
                continue;
            }
            Rectangle cell = tile_cell(hs % 17 < 14 ? (int)(hs % 3) : 3 + (int)(hs % 3), row);
            if (ch == tile::POOL) {
                cell = tile_cell(liq->col, SPECIAL_ROW);
                if (vis && hs % 3 == 0) anims_out.push_back({mid, 30, 2, ui::alpha(liq->glow, 0.22f), true});
                else if (vis) anims_out.push_back({{pos.x + T * 0.3f, pos.y + T * 0.6f}, 2.5f, 3, ui::alpha(liq->glow, 0.5f), false});
            }
            DrawTexturePro(art.tiles, cell, rc, {0, 0}, 0, lc);
            if (ch == tile::DOOR) DrawTexturePro(art.tiles, tile_cell(0, SPECIAL_ROW), rc, {0, 0}, 0, lc);
            else if (ch == tile::DOOR_OPEN) DrawTexturePro(art.tiles, tile_cell(1, SPECIAL_ROW), rc, {0, 0}, 0, lc);
            else if (ch == tile::STAIRS) {
                bool open = w.stairs_unlocked();
                float m = std::max(light, 0.7f);
                Color sc = !open ? lc : shader_on ? lc_col(1.2f, 1.0f, 0.45f, m) : Color{255, 230, 120, 255};
                DrawTexturePro(art.tiles, tile_cell(open ? 2 : 3, SPECIAL_ROW), rc, {0, 0}, 0, sc);
            }
            // the walls around throw a soft shade on the floor
            if (y > 0 && wallish(x, y - 1)) shades.push_back({{pos.x, pos.y, T, 16 * k}, ui::DOT_FADE_DOWN, Color{0, 0, 0, 140}, false});
            if (x > 0 && wallish(x - 1, y)) shades.push_back({{pos.x, pos.y, 12 * k, T}, ui::DOT_FADE_RIGHT, Color{0, 0, 0, 102}, false});
            if (x + 1 < w.map.w && wallish(x + 1, y)) shades.push_back({{pos.x + T - 12 * k, pos.y, 12 * k, T}, ui::DOT_FADE_RIGHT, Color{0, 0, 0, 102}, true});
            // bones, mould and moss lie around, the kind follows the biome
            if (ch == tile::FLOOR && hi && hs % 100 < 7 && !w.is_safe) over.push_back({'d', x, y, hs, lc});
            switch (ch) {
            case tile::STAIRS:
                if (w.stairs_unlocked()) anims_out.push_back({mid, 34, 3, Color{255, 217, 77, 77}, true});
                over.push_back({'>', x, y, hs, lc});
                break;
            case tile::TRAP: if (vis) over.push_back({ch, x, y, hs, lc}); break;
            case tile::SHRINE: over.push_back({ch, x, y, hs, lc}); anims_out.push_back({mid, 30, 4.5f, Color{64, 230, 242, 89}, true}); break;
            case tile::SPRING: over.push_back({ch, x, y, hs, lc}); anims_out.push_back({mid, 30, 3.8f, Color{77, 140, 255, 102}, true}); break;
            case tile::BRAZIER: over.push_back({ch, x, y, hs, lc}); break;
            case tile::BRAZIER_LIT: over.push_back({ch, x, y, hs, lc}); anims_out.push_back({mid, 120, 7, Color{255, 140, 46, 77}, true}); break;
            case tile::STAR: // port: a fallen star of the Void, cold light that breathes
                over.push_back({ch, x, y, hs, lc});
                anims_out.push_back({mid, 150, 2.2f + (float)(hs % 5) * 0.3f, Color{140, 217, 255, 77}, true});
                anims_out.push_back({mid, 46, 6, Color{242, 250, 255, 140}, true});
                break;
            case tile::FLOOR: // stardust twinkles on the floor around the stars
                if (vd_stars && vis && hs % 4 == 0 && (dark ? fire : fire_at(w, ax, ay)) > 0.4f)
                    anims_out.push_back({{pos.x + ((float)(hs % 28) + 2) * k, pos.y + ((float)((hs >> 5) % 28) + 2) * k},
                                     1.2f + (float)(hs % 3) * 0.5f, 4.0f + (float)(hs % 7), Color{204, 242, 255, 217}, false});
                break;
            default: break;
            }
        }
    }
    if (shader_on) EndShaderMode();
    // the Godot order: tiles, shades, torches, then what lies on top
    for (const Shade& sd : shades) ui::dot(sd.part, sd.r, sd.col, sd.flip);
    for (const Torch& tc : torches) DrawTexturePro(art.tiles, tile_cell(9, SPECIAL_ROW), tc.r, {0, 0}, 0, tc.lit ? WHITE : Color{153, 153, 153, 255});
    if (shader_on) BeginShaderMode(sh); // decals keep the light of their tile, brighter than the art near the hero
    for (const Over& o : over) {
        if (o.kind != 'd') continue;
        const auto& dl = DECALS[row % 12];
        int n = 0;
        while (n < 4 && dl[n]) n++;
        const char* dn = dl[(o.hs >> 8) % (uint32_t)n];
        Color dc = o.col;
        if (std::strncmp(dn, "d_mold", 6) == 0) { // it glows a little
            unsigned char lo = (unsigned char)(shader_on ? 77 : 153);
            dc = {std::max(dc.r, lo), std::max(dc.g, lo), std::max(dc.b, lo), 255};
        }
        Vector2 at{v.off.x + ((float)o.x + 0.5f) * T + ((float)((o.hs >> 4) % 9) - 4.0f) * k,
                   v.off.y + ((float)o.y + 0.5f) * T + ((float)((o.hs >> 12) % 9) - 4.0f) * k};
        draw_actor(art, dn, at, 30 * k, dc, (o.hs & 1) == 1);
    }
    if (shader_on) EndShaderMode();
    // Batch actor-sheet overlays together before geometry overlays (cracks, stars, X) to avoid texture flushes.
    for (const Over& o : over) {
        const Vector2 pos{v.off.x + (float)o.x * T, v.off.y + (float)o.y * T};
        const Vector2 mid{pos.x + T * 0.5f, pos.y + T * 0.5f};
        switch (o.kind) {
        case tile::TRAP: draw_actor(art, "spikes", mid, 36 * k, WHITE); break;
        case tile::SHRINE: draw_actor(art, "shrine", {mid.x, mid.y - 4 * k}, 38 * k, WHITE); break;
        case tile::SPRING: draw_actor(art, "spring", {mid.x, mid.y - 2 * k}, 38 * k, WHITE); break;
        case tile::BRAZIER: draw_actor(art, "brazier", mid, 34 * k, Color{191, 191, 204, 255}); break;
        case tile::BRAZIER_LIT: {
            static const char* const FIRE[3] = {"fire0", "fire1", "fire2"};
            draw_actor(art, FIRE[(o.x + o.y) % 3], {mid.x, mid.y - 4 * k}, 36 * k, WHITE);
            break;
        }
        default: break;
        }
    }
    for (const Over& o : over) {
        const Vector2 pos{v.off.x + (float)o.x * T, v.off.y + (float)o.y * T};
        const Vector2 mid{pos.x + T * 0.5f, pos.y + T * 0.5f};
        switch (o.kind) {
        case '%': { // a hint for the attentive player
            Color ck{0, 0, 0, 191};
            auto P = [&](float a, float b) { return Vector2{pos.x + a * k, pos.y + b * k}; };
            DrawLineEx(P(9, 3), P(16, 11), 3 * k, ck);
            DrawLineEx(P(16, 11), P(12, 18), 3 * k, ck);
            DrawLineEx(P(12, 18), P(21, 30), 3 * k, ck);
            DrawLineEx(P(16, 11), P(27, 8), 2 * k, ck);
            break;
        }
        case '>':
            if (!w.stairs_unlocked()) ui::t_em({pos.x + 12 * k, pos.y + 26 * k}, "X", 20 * k, Color{255, 115, 102, 255});
            break;
        case tile::STAR: { // an eight point star with a white heart
            Vector2 pts[9];
            pts[0] = mid;
            for (int i = 0; i < 8; i++) {
                float a = (float)i * 2.0f * PI / 8.0f - PI * 0.5f, rr = (i % 2 == 0 ? 14.0f : 4.0f) * k;
                pts[i + 1] = {mid.x + std::cos(a) * rr, mid.y + std::sin(a) * rr};
            }
            for (int i = 0; i < 8; i++) DrawTriangle(mid, pts[(i + 1) % 8 + 1], pts[i + 1], Color{191, 235, 255, 242});
            DrawCircleV(mid, 4 * k, WHITE);
            break;
        }
        default: break;
        }
    }
    if (bake_static_glows) {
        for (const Anim& an : anims_out)
            if (an.soft) ui::glow(an.at, std::min(an.rad, 48.0f) * k, an.col);
    }
}

static void draw_ground(const World& w, const Art& art, const View& v, int x0, int x1, int y0, int y1) {
    const float T = v.tile(), k = T / 36.0f;
    Vector2 lp = local_hero_pos(w, v.local_pid);
    const int hx = (int)std::floor(lp.x), hy = (int)std::floor(lp.y);
    const bool open = w.stairs_unlocked();
    const int cell_px = std::max(8, (int)std::lround(T * ui::S));
    const int need_w = std::max(1, x1 - x0), need_h = std::max(1, y1 - y0);

    bool ok = g_gcache.valid && g_gcache.rt.id != 0 &&
              g_gcache.cell_px == cell_px && g_gcache.map_rev == w.map.rev &&
              g_gcache.vis_rev == w.vis_rev && g_gcache.floor_num == w.floor_num &&
              g_gcache.hx == hx && g_gcache.hy == hy && g_gcache.stairs_open == open &&
              g_gcache.hi == v.hi && g_gcache.dark == w.dark &&
              x0 >= g_gcache.x0 && y0 >= g_gcache.y0 &&
              x1 <= g_gcache.x0 + g_gcache.tw && y1 <= g_gcache.y0 + g_gcache.th;

    if (!ok && rlGetVersion() != RL_OPENGL_SOFTWARE) { // rlsw has no fast FBO blit; keep ground cache for OpenGL/Mesa
        const int pad = 2;
        int bx0 = std::max(0, x0 - pad), by0 = std::max(0, y0 - pad);
        int bx1 = std::min(w.map.w, x1 + pad), by1 = std::min(w.map.h, y1 + pad);
        int tw = std::max(1, bx1 - bx0), th = std::max(1, by1 - by0);
        int rw = tw * cell_px, rh = th * cell_px;
        if (rw > 0 && rh > 0 && rw <= 4096 && rh <= 4096) {
            if (g_gcache.rt.id == 0 || g_gcache.rt.texture.width < rw || g_gcache.rt.texture.height < rh) {
                if (g_gcache.rt.id) UnloadRenderTexture(g_gcache.rt);
                g_gcache.rt = LoadRenderTexture(rw + cell_px * 2, rh + cell_px * 2);
            }
            if (g_gcache.rt.id != 0) {
                SetTextureFilter(g_gcache.rt.texture, v.hi ? TEXTURE_FILTER_BILINEAR : TEXTURE_FILTER_POINT);
                ui::pause_canvas();
                BeginTextureMode(g_gcache.rt);
                ClearBackground(Color{8, 10, 15, 255});
                View bv = v;
                bv.zoom = (float)cell_px / 36.0f;
                bv.off = {-(float)bx0 * (float)cell_px, -(float)by0 * (float)cell_px};
                draw_ground_tiles(w, art, bv, bx0, bx1, by0, by1, g_gcache.anims, !v.hi);
                EndTextureMode();
                ui::resume_canvas();
                g_gcache.x0 = bx0; g_gcache.y0 = by0; g_gcache.tw = tw; g_gcache.th = th;
                g_gcache.cell_px = cell_px;
                g_gcache.map_rev = w.map.rev; g_gcache.vis_rev = w.vis_rev; g_gcache.floor_num = w.floor_num;
                g_gcache.hx = hx; g_gcache.hy = hy; g_gcache.stairs_open = open;
                g_gcache.hi = v.hi; g_gcache.dark = w.dark;
                g_gcache.valid = true;
                ok = true;
            }
        }
    }

    if (ok) {
        // Blit the cached ground chunk in ONE single DrawTexturePro call (y-flipped OpenGL FBO)
        float src_x = (float)((x0 - g_gcache.x0) * g_gcache.cell_px);
        float src_y = (float)(g_gcache.rt.texture.height - (y1 - g_gcache.y0) * g_gcache.cell_px);
        float src_w = (float)(need_w * g_gcache.cell_px);
        float src_h = -(float)(need_h * g_gcache.cell_px);
        Rectangle dst{v.off.x + (float)x0 * T, v.off.y + (float)y0 * T, (float)need_w * T, (float)need_h * T};
        DrawTexturePro(g_gcache.rt.texture, {src_x, src_y, src_w, src_h}, dst, {0, 0}, 0, WHITE);
        // High graphics still draw breathing living lights on top; Low baked static glows into the cache
        if (v.hi) {
            float scale = T / (float)g_gcache.cell_px;
            float ox = v.off.x + (float)g_gcache.x0 * T;
            float oy = v.off.y + (float)g_gcache.y0 * T;
            for (const Anim& an : g_gcache.anims) {
                Vector2 at{ox + an.at.x * scale, oy + an.at.y * scale};
                float wob = std::sin(w.time_s * an.speed + (at.x - v.off.x) / k);
                if (an.soft) ui::glow(at, (an.rad + wob * 4) * k, an.col);
                else ui::circ(at, (an.rad + wob * 1.6f) * k, an.col);
            }
        }
        return;
    }

    // Fallback when FBOs are unavailable
    static std::vector<Anim> anims;
    draw_ground_tiles(w, art, v, x0, x1, y0, y1, anims, !v.hi);
    if (v.hi) {
        for (const Anim& an : anims) {
            float wob = std::sin(w.time_s * an.speed + (an.at.x - v.off.x) / k);
            if (an.soft) ui::glow(an.at, (an.rad + wob * 4) * k, an.col);
            else ui::circ(an.at, (an.rad + wob * 1.6f) * k, an.col);
        }
    }
}

// ---------- marks on the floor ----------
// port: main.gd _draw, the boss ground attacks, the portals, the runes and the Trial Altar
static void draw_marks(const Pen& P) {
    const World& w = P.w;
    const float k = P.k, t = P.time, TT = 36.0f, PI_F = 3.14159265f, TAU = 6.2831853f;
    for (const Zone& z : w.zones) { // the circle fills up and hits when it is full
        if (!w.is_explored((int)z.x, (int)z.y)) continue;
        Vector2 zc = P.at(z.x, z.y);
        float zr = z.rad * TT, zf = std::clamp(1.0f - z.t / std::max(0.01f, z.max), 0.0f, 1.0f);
        if (z.soak) {
            P.circ(zc, zr, gcol(1.0f, 0.82f, 0.3f, 0.22f));
            P.ring(zc, zr, ui::UI_GOLD, 3);
            P.ring(zc, zr * (1.0f - zf), gcol(1, 1, 1, 0.8f), 2);
            P.words({zc.x - 70 * k, zc.y - (zr + 6) * k}, "SHARE THE BURDEN", 17, ui::UI_GOLD, 140, 1);
            continue;
        }
        Color zcol = z.slow ? gcol(0.4f, 0.8f, 1.0f) : gcol(1.0f, 0.25f, 0.15f);
        if (z.dwk == 'h') zcol = gcol(1.0f, 0.5f + 0.15f * std::sin(t * 14 + z.x), 0.05f); // Hellbound: flickering fire
        else if (z.dwk == 'v') zcol = gcol(0.66f, 0.24f, 1.0f);                           // Voidbound: violet
        P.circ(zc, zr, ui::alpha(zcol, 0.16f));
        P.circ(zc, zr * zf, ui::alpha(zcol, 0.32f));
        P.ring(zc, zr, ui::alpha(zcol, 0.95f), 2);
        if (z.dwk == 'v') P.ring(zc, zr * (0.35f + 0.65f * (1.0f - zf)), gcol(0.1f, 0.0f, 0.2f, 0.8f), 2); // the dark closes in
        else if (z.dwk == 'h') P.ring(zc, zr + 3 + std::sin(t * 18) * 1.5f, gcol(1.0f, 0.85f, 0.3f, 0.6f), 1.5f);
    }
    for (const Portal& po : w.portals) {
        if (!w.is_explored((int)po.x, (int)po.y)) continue;
        Vector2 pp = P.at(po.x, po.y);
        const Color PCOL[3] = {gcol(0.3f, 0.8f, 1.0f), gcol(1.0f, 0.6f, 0.2f), gcol(0.85f, 0.4f, 1.0f)};
        Color pc = PCOL[po.pair % 3];
        P.glow(pp, 30, ui::alpha(pc, 0.45f));
        P.sprite("portal", pp, 36, false, ui::lighter(pc, 0.35f));
        for (int i = 0; i < 2; i++) {
            float a0 = t * (3.0f - (float)i) + (float)i;
            P.arc(pp, 10.0f + (float)i * 5.0f, a0, a0 + 3.0f, pc, 2);
        }
    }
    for (const Rune& ru : w.runes) {
        if (!w.is_explored((int)ru.x, (int)ru.y)) continue;
        Vector2 rc = P.at(ru.x, ru.y);
        Color rcol = ru.st == 1 ? gcol(1.0f, 0.3f, 0.3f) : ru.st == 2 ? gcol(0.35f, 1.0f, 0.85f) : gcol(0.45f, 0.62f, 0.85f);
        P.glow(rc, 26, ui::alpha(rcol, ru.st == 0 ? 0.35f : 0.6f));
        P.sprite("rune", {rc.x, rc.y - 6 * k}, 40, false, ui::lighter(rcol, 0.4f));
        P.ring({rc.x, rc.y + 10 * k}, 15, ui::alpha(rcol, 0.7f), 2);
        if (ru.st == 0) {
            if (ru.chg > 0) P.arc(rc, 21, -PI_F * 0.5f, -PI_F * 0.5f + TAU * ru.chg / 1.5f, ui::UI_GOLD, 3); // events.cpp RUNE_CHARGE
            else if (seen(w, ru.x, ru.y)) P.words({rc.x - 80 * k, rc.y - 24 * k}, "Stand here to wake", 15, rcol, 160, 1);
        }
    }
    if (w.trial.present && w.is_explored((int)w.trial.x, (int)w.trial.y)) {
        Vector2 ac = P.at(w.trial.x, w.trial.y);
        bool active = w.trial.wave > 0;
        Color acol = active ? gcol(1.0f, 0.3f, 0.3f) : gcol(0.78f, 0.5f, 1.0f);
        P.glow(ac, 30 + std::sin(t * 4) * 2, ui::alpha(acol, 0.5f));
        P.sprite("trial", {ac.x, ac.y - 5 * k}, 40, false, ui::lighter(acol, 0.5f));
        if (!active && seen(w, w.trial.x, w.trial.y)) {
            float chg = w.trial.chg / 1.5f;
            if (chg > 0) P.arc(ac, 22, -PI_F * 0.5f, -PI_F * 0.5f + TAU * chg, gcol(1.0f, 0.9f, 0.4f), 4);
            std::string tx = "TRIAL OF " + std::to_string(w.trial_waves()) + " WAVES, stand here";
            ui::t_ol({ac.x - 140 * k, ac.y - 26 * k}, tx, 18 * k, gcol(0.9f, 0.75f, 1.0f), 2 * k, 280 * k, 1);
        }
    }
}

// port: main.gd _draw_pets, the bat flaps over every hero who owns one
static void draw_pet(const Pen& P) {
    const World& w = P.w;
    if (!w.is_safe && w.curse_has("betrayal")) return;
    float flap = 1.0f + std::sin(P.time * 18.0f) * 0.06f;
    auto one = [&](float hx, float px, float py) {
        if (!seen(w, px, py)) return;
        Vector2 c = P.at(px, py);
        P.shadow({c.x, c.y + 16 * P.k}, 10);
        P.sprite("pet_bat", c, 26 * flap, hx < px);
    };
    if (w.hero.has_pet) one(w.hero.x, w.hero.pet_x, w.hero.pet_y);
    for (const PartyHero& ph : w.party)
        if (ph.full.has_pet) one(ph.x, ph.full.pet_x, ph.full.pet_y);
}

// port: main.gd PING_COL, PING_TXT and _draw_pings: two rings spread out, a bobbing diamond, the words,
// and an arrow on the edge of the screen when the mark is out of sight
Color ping_color(const std::string& k) {
    if (k == "go") return gcol(1.0f, 0.85f, 0.3f);
    if (k == "foe") return gcol(1.0f, 0.35f, 0.3f);
    if (k == "help") return gcol(0.4f, 1.0f, 0.55f);
    if (k == "loot") return gcol(0.7f, 0.5f, 1.0f);
    return WHITE;
}
static const char* ping_text(const std::string& k) {
    if (k == "go") return "GO HERE";
    if (k == "foe") return "ATTACK";
    if (k == "help") return "HELP ME";
    if (k == "loot") return "LOOT";
    return "";
}
static void draw_pings(const Pen& P, int sw, int sh) {
    const float k = P.k, TAU = 6.2831853f;
    for (const Ping& g : P.w.pings) {
        Vector2 c = P.at(g.x, g.y);
        Color col = ping_color(g.k);
        float age = 6.0f - g.t, fade = std::clamp(g.t / 1.5f, 0.0f, 1.0f);
        for (int i = 0; i < 2; i++) {
            float ph = std::fmod(age * 1.2f + (float)i * 0.5f, 1.0f);
            P.arc(c, 10.0f + ph * 26.0f, 0, TAU, ui::alpha(col, (1.0f - ph) * 0.8f * fade), 3);
        }
        ui::diamond({c.x, c.y - (26.0f + std::sin(age * 6.0f) * 3.0f) * k}, 8.0f * k, ui::alpha(col, fade));
        P.words({c.x - 100 * k, c.y - 40 * k}, std::string(ping_text(g.k)) + "  " + g.nm, 15, ui::alpha(col, fade), 200, 1);
        Rectangle view{40, 40, (float)sw - 80, (float)sh - 80};
        if (!CheckCollisionPointRec(c, view)) { // off screen: an arrow at the edge points to it
            Vector2 mid{(float)sw * 0.5f, (float)sh * 0.5f}, d{c.x - mid.x, c.y - mid.y};
            float len = std::sqrt(d.x * d.x + d.y * d.y);
            if (len < 0.001f) continue;
            d = {d.x / len, d.y / len};
            float tx = std::fabs(d.x) > 0.001f ? std::fabs(view.width * 0.5f / d.x) : 1e9f;
            float ty = std::fabs(d.y) > 0.001f ? std::fabs(view.height * 0.5f / d.y) : 1e9f;
            float tt = std::min(tx, ty);
            Vector2 at{mid.x + d.x * tt, mid.y + d.y * tt}, n{-d.y, d.x};
            DrawTriangle({at.x + d.x * 14, at.y + d.y * 14}, {at.x - d.x * 6 - n.x * 9, at.y - d.y * 6 - n.y * 9},
                         {at.x - d.x * 6 + n.x * 9, at.y - d.y * 6 + n.y * 9}, ui::alpha(col, fade));
            DrawTriangle({at.x + d.x * 14, at.y + d.y * 14}, {at.x - d.x * 6 + n.x * 9, at.y - d.y * 6 + n.y * 9},
                         {at.x - d.x * 6 - n.x * 9, at.y - d.y * 6 - n.y * 9}, ui::alpha(col, fade)); // either winding
        }
    }
}

void draw_world(const World& w, const Art& art, const View& v, int sw, int sh) {
    // Switch world atlas filtering dynamically: POINT in Low/software saves 4x CPU texel reads vs BILINEAR
    if (v.hi != g_last_filter_hi) {
        g_last_filter_hi = v.hi;
#if !defined(MRPG_SOFTWARE)
        int filt = v.hi ? TEXTURE_FILTER_BILINEAR : TEXTURE_FILTER_POINT;
        if (art.tiles.id) SetTextureFilter(art.tiles, filt);
        if (art.actors.id) SetTextureFilter(art.actors, filt);
#endif
    }
    const float T = v.tile();
    int x0 = std::max(0, (int)std::floor(-v.off.x / T) - 1), x1 = std::min(w.map.w, (int)std::ceil((sw - v.off.x) / T) + 1);
    int y0 = std::max(0, (int)std::floor(-v.off.y / T) - 1), y1 = std::min(w.map.h, (int)std::ceil((sh - v.off.y) / T) + 1);
    prep_near_lit(w, x0, x1, y0, y1);
    draw_ground(w, art, v, x0, x1, y0, y1);
    // port: the order of main.gd _draw: marks, items, pets, shots and slashes, monsters, minions, heroes, numbers
    const Pen P{w, art, v, T / 36.0f, T, w.time_s};
    draw_marks(P);
    draw_items(P);
    draw_pet(P);
    draw_pings(P, sw, sh);
    draw_blows(P);
    draw_bodies(P);
    draw_numbers(P);
    g_near_lit_ready = false;
}

// ---------- over the world, under the HUD ----------

// port: main.gd _draw_boss_bar, a long bar under the objective for every boss found
void draw_boss_bar(const World& w, int sw, int) {
    int row = 0;
    for (const Enemy& e : w.enemies) {
        if (!e.boss || !w.is_explored((int)e.x, (int)e.y)) continue;
        float bw = (float)sw - 216.0f - 210.0f;
        Vector2 pos{216.0f, 62.0f + (float)row * 34.0f};
        row++;
        float ratio = std::clamp((float)e.hp / std::max(1.0f, (float)e.max_hp), 0.0f, 1.0f);
        ui::dot(ui::DOT_SOLID, {pos.x - 2, pos.y - 2, bw + 4, 16}, gcol(0, 0, 0, 0.8f));
        ui::dot(ui::DOT_SOLID, {pos.x, pos.y, bw, 12}, gcol(0.25f, 0.05f, 0.08f));
        Color fill = e.enr ? gcol(1.0f, 0.2f, 0.2f) : gcol(0.8f, 0.2f, 0.55f);
        if (e.dwk == 'h') fill = e.enr ? gcol(1.0f, 0.62f, 0.1f) : gcol(1.0f, 0.38f, 0.06f); // Hellbound: fire
        else if (e.dwk == 'v') fill = e.enr ? gcol(0.8f, 0.45f, 1.0f) : gcol(0.5f, 0.18f, 0.9f); // Voidbound: violet
        ui::dot(ui::DOT_SOLID, {pos.x, pos.y, bw * ratio, 12}, fill);
        DrawLineEx({pos.x + bw * 0.5f, pos.y}, {pos.x + bw * 0.5f, pos.y + 12}, 1, gcol(1, 1, 1, 0.5f));
        std::string tag = enemy_affix_tag(e);
        for (char& ch : tag) ch = (char)std::toupper((unsigned char)ch);
        float tag_w = tag.empty() ? 0.0f : ui::tw(tag, 14) + 16.0f;
        float max_w = std::max(60.0f, bw - tag_w - 8.0f);
        std::string base = e.name + (e.enr ? "  Enraged" : "") + "  " + short_num(e.hp) + "/" + short_num(e.max_hp);
        std::string full = base + "   " + type_words(e);
        const std::string& line = (ui::tw(full, 15) <= max_w) ? full : base;
        ui::t_em({pos.x + 4, pos.y + 28}, line, 15, gcol(1.0f, 0.85f, 0.85f), max_w);
        if (!tag.empty()) ui::t_em({pos.x + 4, pos.y + 28}, tag, 14, gcol(1.0f, 0.8f, 0.25f), bw - 8, 2);
    }
}

// port: main.gd _draw_floor_banner, "FLOOR 12 | Frozen Depths" for three seconds on a new floor
void draw_floor_banner(const World& w, int sw, int sh) {
    static int shown = -1;
    static double start = 0;
    double now = GetTime();
    if (w.floor_num != shown) { shown = w.floor_num; start = now; }
    float age = (float)(now - start);
    if (age > 3.2f) return;
    float a = std::clamp(std::min(age * 4.0f, (3.2f - age) * 2.0f), 0.0f, 1.0f);
    const int fl = w.floor_num;
    bool is_boss = w.is_boss_floor(fl) && !w.is_safe;
    std::string title = "FLOOR " + std::to_string(fl) + "  |  " + w.biome_name();
    if (!w.layout.empty()) title += "  |  " + w.layout;
    std::string sub = is_boss ? "Boss floor" : (w.is_safe ? "Sanctuary. Life and mana restored" : "");
    Color tcol = is_boss ? gcol(1.0f, 0.35f, 0.4f, a) : gcol(0.9f, 0.95f, 1.0f, a);
    if (fl == 31 || fl == 51 || fl == 101) sub = "The deep weakens potions and life steal. Bring a tank and a healer";
    if (w.dark) sub = "Dark floor. Light the braziers";
    if (fl > 1 && fl % 10 == 1) {
        if (sub.empty()) sub = "A new region. Its monsters are tougher";
        tcol = gcol(1.0f, 0.85f, 0.4f, a);
    }
    if (w.is_hell(fl)) { // the bad luck of the deep
        sub = w.is_hell_end(fl) ? "The Archdemon Malgoroth waits for you"
            : fl % 10 == 1 ? "You fell into Hell. Brutal demons, the best loot there is" : "Brutal demons, the best loot there is";
        tcol = gcol(1.0f, 0.28f, 0.12f, a);
    }
    if (w.is_void(fl)) { // even worse luck
        sub = w.is_void_end(fl) ? "Nhal'Zeth the Unmaker waits in the dark"
            : fl % 10 == 1 ? "The Void. Stay near a lit brazier or the dark eats you" : "Stay in the light. Potions are weak, nothing heals you here";
        tcol = gcol(0.7f, 0.4f, 1.0f, a);
    }
    if (!w.mutator.empty() && !w.is_hell_end(fl) && !w.is_void_end(fl)) {
        sub = w.mutator_desc();
        tcol = is_deadly_mutator(w.mutator) ? gcol(1.0f, 0.35f, 0.25f, a) : gcol(1.0f, 0.75f, 0.3f, a);
    }
    if (w.mode == "TRIAL" && fl == 50 && w.goal_floor() > 50) {
        sub = "This is not the end. The gate of Hell opened below you";
        tcol = gcol(1.0f, 0.28f, 0.12f, a);
        if (w.is_void(51)) { sub = "This is not the end. The Void opened below you"; tcol = gcol(0.7f, 0.4f, 1.0f, a); }
    }
    if (w.won) { sub = w.mode_name() + " complete"; tcol = gcol(1.0f, 0.85f, 0.35f, a); }
    std::string curse;
    if (w.curse_heat() > 0 && !w.is_safe) {
        std::vector<std::string> cn = w.curse_names_held();
        for (size_t i = 0; i < cn.size(); i++) curse += (i == 0 ? "" : i + 1 == cn.size() ? " and " : ", ") + cn[i];
        if (!curse.empty()) curse = "Cursed by " + curse;
    }
    float y = (float)sh * 0.32f, W = (float)sw;
    ui::dot(ui::DOT_SOLID, {0, y - 34, W, (sub.empty() ? 44.0f : 62.0f) + (curse.empty() ? 0.0f : 22.0f)}, gcol(0, 0, 0, 0.55f * a));
    ui::t_ol({0, y}, title, 26, tcol, 2.5f, W, 1);
    if (!sub.empty()) ui::t_em({0, y + 22}, sub, 16, gcol(1.0f, 0.88f, 0.6f, a), W, 1);
    if (!curse.empty()) ui::t_em({0, y + (sub.empty() ? 22.0f : 44.0f)}, curse, 16, gcol(0.85f, 0.6f, 1.0f, a), W, 1);
}

// port: main.gd _draw_enemy_radar, with a Seer's amulet arrows at the edge of the screen point at the last foes
void draw_enemy_radar(const World& w, int sw, int sh, int local_pid) {
    if (w.is_safe || w.enemies.empty()) return;
    int n = w.gpow("Amulet");
    int left = w.enemies_left();
    if (n <= 0 || !((int)w.enemies.size() <= n || (left > 0 && left <= n))) return;
    Vector2 lp = local_hero_pos(w, local_pid);
    std::vector<const Enemy*> hidden;
    for (const Enemy& e : w.enemies) if (!w.is_visible((int)e.x, (int)e.y)) hidden.push_back(&e);
    auto d2 = [&](const Enemy* e) { return (e->x - lp.x) * (e->x - lp.x) + (e->y - lp.y) * (e->y - lp.y); };
    std::sort(hidden.begin(), hidden.end(), [&](const Enemy* a, const Enemy* b) { return d2(a) < d2(b); });
    if ((int)hidden.size() > n) hidden.resize((size_t)n);
    Vector2 center{(float)sw * 0.5f, (float)sh * 0.5f};
    float pulse = 0.6f + std::sin(w.time_s * 5.0f) * 0.4f;
    for (const Enemy* e : hidden) {
        Vector2 d{e->x - lp.x, e->y - lp.y};
        float len = std::max(0.001f, std::hypot(d.x, d.y));
        Vector2 dir{d.x / len, d.y / len};
        float r = std::min((float)sw * 0.5f - 30.0f, (float)sh * 0.5f - 60.0f);
        Vector2 edge{center.x + dir.x * r, center.y + dir.y * r};
        Vector2 tip{edge.x + dir.x * 12, edge.y + dir.y * 12};
        Vector2 side{-dir.y * 8, dir.x * 8};
        auto tri = [](Vector2 a, Vector2 b, Vector2 c, Color col) {
            if ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) > 0) std::swap(b, c);
            DrawTriangle(a, b, c, col);
        };
        tri({tip.x + dir.x * 2, tip.y + dir.y * 2}, {edge.x - side.x * 1.3f, edge.y - side.y * 1.3f}, {edge.x + side.x * 1.3f, edge.y + side.y * 1.3f}, gcol(0, 0, 0, 0.8f));
        tri(tip, {edge.x - side.x, edge.y - side.y}, {edge.x + side.x, edge.y + side.y}, gcol(0.45f, 1.0f, 0.85f, pulse));
        ui::t_ol({edge.x - dir.x * 18 - 8, edge.y - dir.y * 18 + 5}, std::to_string((int)len) + "m", 14, gcol(0.75f, 1.0f, 0.9f), 1.5f);
    }
}

// ---------- shop and bag ----------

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
