// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui.h"
#include <cstring>
#include <unordered_map>
#include "rlgl.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "font_metrics.h"
#include "render.h"

namespace ui {

float S = 1;
int LW = (int)BASE_W, LH = (int)BASE_H;

namespace {
// ---- fonts ----
// A face is drawn from an atlas made at the exact pixel size it covers on the window, so a 15 px text
// on a 1080p window (29 px) is rasterized at 29 px: sharp, never scaled. Atlases are kept while used.
enum Face { SANS = 0, TITLE = 1 };
const char* FILES[2] = {"fonts/SourceSans3-Semibold.ttf", "fonts/Cinzel-Bold.ttf"};
// raylib makes a font size N span ascent to descent (hhea), Godot sizes the em: em -> pixel height
// SPAN: (ascent + descent) / em of hhea, 1.424 and 1.348; ASC_FRAC: the baseline below the top of the line
float span(int face) { const FontFace& F = FONT_FACES[face]; return (float)(F.asc + F.desc) / (float)F.upm; }
float asc_frac(int face) { const FontFace& F = FONT_FACES[face]; return (float)F.asc / (float)(F.asc + F.desc); }
std::vector<unsigned char> font_data[2];
struct Cached { int face, px; Font font; long used; std::vector<std::pair<int, Texture2D>> rings; }; // rings: outline atlases by radius
std::vector<Cached> cache;
long frame_no = 0;
Texture2D dot_tex{}; // port: main.gd _dot: 0..63 square, 64..127 circle, 128..191 soft glow, 192..255 fade, 256..319 side fade
Texture2D vig_tex{}; // main.gd _vignette
Camera2D cam{};
bool scissor_on = false;
// port: main.gd _apply_gfx, Low paints the 800 x 560 canvas and lets the window enlarge it
// (content_scale_mode VIEWPORT): the weakest GPUs fill far fewer pixels
RenderTexture2D low_rt{};
bool low_now = false;
bool low_mode = false;

Font* font_at(int face, int px) {
    for (Cached& c : cache)
        if (c.face == face && c.px == px) { c.used = frame_no; return &c.font; }
    if (cache.size() >= 40) { // the window changed size many times: drop what was not used lately
        auto old = std::min_element(cache.begin(), cache.end(), [](const Cached& a, const Cached& b) { return a.used < b.used; });
        UnloadFont(old->font);
        for (auto& r : old->rings) UnloadTexture(r.second);
        cache.erase(old);
    }
    if (font_data[face].empty()) return nullptr;
    Font f = LoadFontFromMemory(".ttf", font_data[face].data(), (int)font_data[face].size(), px, const_cast<int*>(FONT_CPS), FONT_CP_N);
    if (f.texture.id == 0) return nullptr;
    SetTextureFilter(f.texture, TEXTURE_FILTER_POINT);
    cache.push_back({face, px, f, frame_no, {}});
    return &cache.back().font;
}

float snap(float v) { return std::round(v * S) / S; }

// ---- spacing like Godot's HarfBuzz: exact advances plus GPOS kerning (font_metrics.h) ----
// where each letter sits in FONT_CPS (a letter the game never loads is spaced and drawn as '?')
const std::array<short, 256> LOW_SLOT = [] {
    std::array<short, 256> a{};
    a.fill(-1);
    for (int i = 0; i < FONT_CP_N; i++) if (FONT_CPS[i] < 256) a[(size_t)FONT_CPS[i]] = (short)i;
    return a;
}();
int cp_slot(int cp) {
    if (cp >= 0 && cp < 256 && LOW_SLOT[(size_t)cp] >= 0) return LOW_SLOT[(size_t)cp];
    for (int i = 0; i < FONT_CP_N; i++) if (FONT_CPS[i] == cp) return i;
    return LOW_SLOT['?'];
}
int kern_of(int face, int a, int b) {
    const FontFace& F = FONT_FACES[face];
    unsigned short key = (unsigned short)(a << 8 | b);
    const FontKern* end = F.kern + F.kern_n;
    const FontKern* k = std::lower_bound(F.kern, end, key, [](const FontKern& x, unsigned short v) { return x.key < v; });
    return k != end && k->key == key ? k->v : 0;
}
bool control(int cp) { return cp < 32 || cp == 127; } // a line break or a tab inside one line takes no room, like draw_string
// walks the letters of s: fn(codepoint, pen before it in font units); returns the pen after the last letter
template <class Fn> long walk(int face, const std::string& s, Fn fn) {
    const FontFace& F = FONT_FACES[face];
    long pen = 0;
    int prev = -1;
    for (size_t i = 0; i < s.size();) {
        int n = 1;
        int cp = GetCodepointNext(s.c_str() + i, &n);
        i += (size_t)std::max(1, n);
        if (control(cp)) continue;
        int g = cp_slot(cp);
        if (prev >= 0) pen += kern_of(face, prev, g);
        fn(cp, pen);
        pen += F.adv[g];
        prev = g;
    }
    return pen;
}
int raster_px(int face, float em) { return std::max(4, (int)std::lround(em * span(face) * S)); }

// port: Godot draw_string with a width keeps the words that fit (TextLine overrun trim, no ellipsis drawn).
// A text a hair too wide (other font metrics) keeps all its words.
std::string fit_words(int face, float em, const std::string& s, float w) {
    if (w <= 0) return s;
    const FontFace& F = FONT_FACES[face];
    float unit = (float)raster_px(face, em) / S / (float)(F.asc + F.desc);
    auto width = [&](const std::string& x) { return (float)walk(face, x, [](int, long) {}) * unit; };
    if (width(s) <= w + 2.0f) return s;
    for (size_t sp = s.rfind(' '); sp != std::string::npos && sp > 0; sp = s.rfind(' ', sp - 1)) {
        size_t end = sp;
        while (end > 0 && s[end - 1] == ' ') end--;
        if (end > 0 && width(s.substr(0, end)) <= w) return s.substr(0, end);
    }
    std::string out = s; // one long word: cut by letters (never inside a UTF-8 letter)
    while (!out.empty() && width(out) > w)
        while (!out.empty()) { // drop one whole letter: its continuation bytes, then its first byte
            unsigned char b = (unsigned char)out.back();
            out.pop_back();
            if ((b & 0xC0) != 0x80) break;
        }
    return out;
}

// The dark ring of draw_string_outline as its own atlas: every letter's 8 shifted copies (offsets r and
// 0.7 r) merged once per font size and radius, then drawn as one letter instead of eight. Baked once at
// full ink opacity and modulated by the text's alpha at draw time, only over each glyph's tight box.
Texture2D ring_atlas(Font* f, float rpx, float ink) {
    Cached* c = nullptr;
    for (Cached& x : cache) if (&x.font == f) c = &x;
    if (!c || f->glyphPadding < 2) return Texture2D{};
    // Clamp radius to available glyph padding so large titles still use the 1-pass atlas instead of 8x draws.
    float r_clamped = std::clamp(rpx, 0.5f, (float)(f->glyphPadding - 1));
    const int key = std::max(1, (int)std::lround(r_clamped * 4.0f)) * 100 + (int)std::lround(ink * 99.0f);
    for (auto& r : c->rings) if (r.first == key) return r.second;
    const float r = (float)(key / 100) / 4.0f, e = r * 0.7f;
    const int W = f->texture.width, H = f->texture.height;
    if (W <= 0 || H <= 0 || !f->glyphs || !f->recs) return Texture2D{};
    std::vector<unsigned char> cov((size_t)W * H, 0);
    for (int i = 0; i < f->glyphCount; i++) {
        const Image& g = f->glyphs[i].image;
        if (!g.data || g.width <= 0 || g.height <= 0) continue;
        const int step = g.format == PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA ? 2 : g.format == PIXELFORMAT_UNCOMPRESSED_GRAYSCALE ? 1 : 0;
        if (step == 0) return Texture2D{};
        const int ox = (int)f->recs[i].x, oy = (int)f->recs[i].y;
        for (int y = 0; y < g.height; y++)
            for (int x = 0; x < g.width; x++) {
                int tx = ox + x, ty = oy + y;
                if (tx < 0 || ty < 0 || tx >= W || ty >= H) continue;
                cov[(size_t)ty * W + tx] = ((const unsigned char*)g.data)[((size_t)y * g.width + x) * step + step - 1];
            }
    }
    auto alpha = [&](float x, float y) { // bilinear coverage at a fractional texel
        int x0 = (int)std::floor(x), y0 = (int)std::floor(y);
        float fx = x - (float)x0, fy = y - (float)y0;
        auto a = [&](int xx, int yy) { return (xx < 0 || yy < 0 || xx >= W || yy >= H) ? 0.0f : (float)cov[(size_t)yy * W + xx] / 255.0f; };
        float t = a(x0, y0) + fx * (a(x0 + 1, y0) - a(x0, y0));
        float b = a(x0, y0 + 1) + fx * (a(x0 + 1, y0 + 1) - a(x0, y0 + 1));
        return t + fy * (b - t);
    };
    const Vector2 ring[8] = {{r, 0}, {-r, 0}, {0, r}, {0, -r}, {e, e}, {-e, e}, {e, -e}, {-e, -e}};
    std::vector<unsigned char> out((size_t)W * H * 2, 0);
    for (size_t i = 0; i < (size_t)W * H; i++) out[i * 2] = 255;
    const int pad = (int)std::ceil(r) + 1;
    // Convolve only each glyph's tight padded bounding box instead of empty atlas space
    for (int i = 0; i < f->glyphCount; i++) {
        const Rectangle& gr = f->recs[i];
        int x0 = std::max(0, (int)gr.x - pad), x1 = std::min(W - 1, (int)(gr.x + gr.width) + pad);
        int y0 = std::max(0, (int)gr.y - pad), y1 = std::min(H - 1, (int)(gr.y + gr.height) + pad);
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                float clear = 1.0f;
                for (Vector2 o : ring) clear *= 1.0f - ink * alpha((float)x - o.x, (float)y - o.y);
                unsigned char val = (unsigned char)std::lround(std::clamp(1.0f - clear, 0.0f, 1.0f) * 255.0f);
                unsigned char& dst = out[((size_t)y * W + x) * 2 + 1];
                if (val > dst) dst = val;
            }
    }
    Image img{out.data(), W, H, 1, PIXELFORMAT_UNCOMPRESSED_GRAY_ALPHA};
    Texture2D t = LoadTextureFromImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
    c->rings.push_back({key, t});
    return t;
}

// ---- text layouts, kept between frames ----
// A text is laid out once (words that fit, kerning, every letter's quad in the atlas) and reused while it
// keeps being drawn: a frame of the Help screen used to walk each of its ~1400 letters three times
// (fit, align, draw) and draw them one DrawTextCodepoint at a time (a glyph search and a batch check each).
// Now a text is one rlBegin with all its quads. Layouts not drawn for a few seconds are dropped.
// pen: canvas units from the text start (snapped at draw); then the quad with the atlas padding (the outline
// ring spreads into it) and the same quad cut to 1 texel around the letter (the fill: far fewer pixels to
// paint, which is what a PC without a video card pays for)
struct Quad { float ox, oy, w, h, u0, v0, u1, v1; };
struct GlyphQuad { float pen; Quad pad, tight; };
struct Layout { std::string s; int face = 0, px = 0; float em = 0, wbox = 0, scale = 0, m = 0; std::vector<GlyphQuad> q; long used = 0; };
std::unordered_map<uint64_t, Layout> layouts;
std::unordered_map<uint64_t, std::pair<std::string, float>> widths; // width_face, same keys without the box
long layouts_swept = 0;

uint64_t text_key(int face, float em, float w, const std::string& s) {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](uint64_t v) { h ^= v; h *= 1099511628211ull; };
    uint32_t b[3];
    std::memcpy(&b[0], &em, 4); std::memcpy(&b[1], &w, 4); std::memcpy(&b[2], &S, 4);
    mix((uint64_t)face); mix(b[0]); mix(b[1]); mix(b[2]);
    for (unsigned char c : s) mix(c);
    return h;
}

void sweep_layouts() { // every ~5 s, drop what was not drawn in the last ~5 s (and everything if far too many)
    if (frame_no - layouts_swept < 300 && layouts.size() < 20000) return;
    layouts_swept = frame_no;
    for (auto it = layouts.begin(); it != layouts.end();) it = (frame_no - it->second.used > 300) ? layouts.erase(it) : std::next(it);
    if (layouts.size() >= 20000) layouts.clear();
    if (widths.size() > 20000) widths.clear();
}

const Layout* layout_of(int face, float em, const std::string& s0, float w) {
    const uint64_t key = text_key(face, em, w, s0);
    auto it = layouts.find(key);
    if (it != layouts.end() && it->second.s == s0 && it->second.em == em && it->second.wbox == w && it->second.scale == S) {
        it->second.used = frame_no;
        return &it->second;
    }
    Layout L;
    L.s = s0; L.face = face; L.em = em; L.wbox = w; L.scale = S; L.used = frame_no;
    const std::string s = fit_words(face, em, s0, w);
    const FontFace& F = FONT_FACES[face];
    L.px = raster_px(face, em);
    Font* f = font_at(face, L.px);
    if (!f || f->texture.width <= 0) return nullptr;
    const float size = (float)L.px / S, unit = size / (float)(F.asc + F.desc), sc = size / (float)f->baseSize;
    const float tw = (float)f->texture.width, th = (float)f->texture.height, pad = (float)f->glyphPadding;
    long end = walk(face, s, [&](int cp, long pen) {
        if (cp == ' ' || cp == 0xA0) return;
        int g = cp_slot(cp); // the atlas holds FONT_CPS in order: glyph index = slot
        if (g < 0 || g >= f->glyphCount) return;
        const Rectangle& rc = f->recs[g];
        const GlyphInfo& gi = f->glyphs[g];
        auto quad = [&](float p) {
            return Quad{((float)gi.offsetX - p) * sc, ((float)gi.offsetY - p) * sc, (rc.width + 2 * p) * sc, (rc.height + 2 * p) * sc,
                        (rc.x - p) / tw, (rc.y - p) / th, (rc.x + rc.width + p) / tw, (rc.y + rc.height + p) / th};
        };
        L.q.push_back({(float)pen * unit, quad(pad), quad(std::min(pad, 1.0f))});
    });
    L.m = (float)end * unit;
    sweep_layouts();
    return &(layouts[key] = std::move(L));
}

// one batch of quads for the whole text (port of DrawTextCodepoint's math, letters on whole window pixels)
void emit(const Layout& L, unsigned int tex, float x, float y, Vector2 off, Color col, bool tight) {
    if (L.q.empty() || tex == 0) return;
    rlCheckRenderBatchLimit(4 * (int)L.q.size());
    rlSetTexture(tex);
    rlBegin(RL_QUADS);
    rlColor4ub(col.r, col.g, col.b, col.a);
    rlNormal3f(0.0f, 0.0f, 1.0f);
    for (const GlyphQuad& g : L.q) {
        const Quad& q = tight ? g.tight : g.pad;
        float x0 = snap(x + g.pen) + off.x + q.ox, y0 = y + off.y + q.oy, x1 = x0 + q.w, y1 = y0 + q.h;
        rlTexCoord2f(q.u0, q.v0); rlVertex2f(x0, y0);
        rlTexCoord2f(q.u0, q.v1); rlVertex2f(x0, y1);
        rlTexCoord2f(q.u1, q.v1); rlVertex2f(x1, y1);
        rlTexCoord2f(q.u1, q.v0); rlVertex2f(x1, y0);
    }
    rlEnd();
    rlSetTexture(0);
}

void draw_face(int face, float em, Vector2 p, const std::string& s0, Color col, float w, int al, float outline, bool fill = true) {
    if (s0.empty() || col.a == 0) return;
    const Layout* L = layout_of(face, em, s0, w);
    if (!L || L->q.empty()) return;
    Font* f = font_at(face, L->px);
    if (!f) return;
    float x = p.x;
    if (w > 0 && al != 0) x += al == 1 ? (w - L->m) * 0.5f : w - L->m;
    const float y = snap(p.y - std::floor(asc_frac(face) * (float)L->px) / S); // raylib truncates the ascent of each glyph
    if (outline > 0) { // port: draw_string_outline, a dark ring under the letters
        const float ink = face == TITLE ? 0.8f : 0.85f;
        Texture2D rt = ring_atlas(f, outline * S, ink);
        if (rt.id != 0) { // the ring atlas has the same layout as the letters: one pass, alpha from the text
            emit(*L, rt.id, x, y, {0, 0}, Color{0, 0, 0, col.a}, false);
        } else {
            Color o{0, 0, 0, (unsigned char)(col.a * ink)};
            const float d = outline, e = outline * 0.7f;
            const Vector2 ring[8] = {{d, 0}, {-d, 0}, {0, d}, {0, -d}, {e, e}, {-e, e}, {e, -e}, {-e, -e}};
            for (Vector2 r : ring) emit(*L, f->texture.id, x, y, r, o, true);
        }
    }
    if (fill) emit(*L, f->texture.id, x, y, {0, 0}, col, true);
}

float width_face(int face, float em, const std::string& s) {
    if (s.empty()) return 0;
    const uint64_t key = text_key(face, em, -7.0f, s); // -7: never a real box width, so no clash with layouts
    auto it = widths.find(key);
    if (it != widths.end() && it->second.first == s) return it->second.second;
    const FontFace& F = FONT_FACES[face];
    float v = (float)walk(face, s, [](int, long) {}) * (float)raster_px(face, em) / S / (float)(F.asc + F.desc);
    if (widths.size() > 20000) widths.clear();
    widths[key] = {s, v};
    return v;
}

Color fcol(float r, float g, float b, float a = 1) {
    return {(unsigned char)std::lround(std::clamp(r, 0.0f, 1.0f) * 255), (unsigned char)std::lround(std::clamp(g, 0.0f, 1.0f) * 255),
            (unsigned char)std::lround(std::clamp(b, 0.0f, 1.0f) * 255), (unsigned char)std::lround(std::clamp(a, 0.0f, 1.0f) * 255)};
}

void dot_region(Rectangle src, Rectangle dst, Color col) {
    if (dot_tex.id == 0 || col.a == 0) return;
    DrawTexturePro(dot_tex, src, dst, {0, 0}, 0, col);
}
} // namespace

// ---------- canvas ----------
void begin_frame(bool low, Color clear) {
    frame_no++;
    float sw = (float)std::max(1, GetScreenWidth()), sh = (float)std::max(1, GetScreenHeight());
    float ws = std::max(0.25f, std::min(sw / BASE_W, sh / BASE_H)); // window pixels per canvas unit
    LW = std::max(1, (int)std::floor(sw / ws + 0.01f));
    LH = std::max(1, (int)std::floor(sh / ws + 0.01f));
    SetMouseScale((float)LW / sw, (float)LH / sh);
    low_mode = low;
    low_now = low && ((int)sw > LW + 1 || (int)sh > LH + 1); // skip redundant 1:1 FBO blit when window already matches LW x LH
    if (low_now) { // draw on a canvas of LW x LH pixels (800 x 560, 995 x 560 at 16:9), stretched at the end
        if (low_rt.id == 0 || low_rt.texture.width != LW || low_rt.texture.height != LH) {
            if (low_rt.id) UnloadRenderTexture(low_rt);
            low_rt = LoadRenderTexture(LW, LH);
            SetTextureFilter(low_rt.texture, TEXTURE_FILTER_POINT);
        }
        if (low_rt.id == 0) low_now = false; // no render texture on this driver: draw full size
    }
    if (low_now) {
        S = 1;
        BeginTextureMode(low_rt);
        ClearBackground(clear);
    } else {
        S = low ? 1.0f : ws;
        SetMouseScale(1.0f / S, 1.0f / S);
    }
    cam = Camera2D{{0, 0}, {0, 0}, 0, S};
    BeginMode2D(cam);
}

void end_frame() {
    if (scissor_on) scissor_end();
    EndMode2D();
    if (!low_now) return;
    EndTextureMode();
    // the canvas is upside down in the texture (OpenGL); it fills the whole window, like Godot's viewport
    DrawTexturePro(low_rt.texture, {0, 0, (float)LW, -(float)LH}, {0, 0, (float)GetScreenWidth(), (float)GetScreenHeight()}, {0, 0}, 0, WHITE);
}

bool low_canvas() { return low_now; }
bool low_gfx() { return low_mode; }

void pause_canvas() {
    if (scissor_on) EndScissorMode();
    EndMode2D();
    if (low_now) EndTextureMode();
}

void resume_canvas() {
    if (low_now) BeginTextureMode(low_rt);
    BeginMode2D(cam);
}

void scissor(Rectangle r) {
    BeginScissorMode((int)std::floor(r.x * S), (int)std::floor(r.y * S), (int)std::ceil(r.width * S), (int)std::ceil(r.height * S));
    scissor_on = true;
}
void scissor_end() {
    EndScissorMode();
    scissor_on = false;
}

// ---------- fonts ----------
bool load(const std::string& dir) {
    for (int i = 0; i < 2; i++) {
        std::string p = dir + "/" + FILES[i];
        int bytes = 0;
        unsigned char* raw = LoadFileData(p.c_str(), &bytes);
        if (!raw || bytes <= 0) {
            if (raw) UnloadFileData(raw);
            return false;
        }
        font_data[i].assign(raw, raw + bytes);
        UnloadFileData(raw);
    }
    // the soft shapes texture, made like main.gd _gfx_setup
    // Every cell keeps a transparent/clamped border so bilinear filtering never bleeds into a neighbor
    // (previously DOT_FADE_DOWN at x=192 bled a yellow/orange vertical line into DOT_GLOW's right edge).
    Image img = GenImageColor(320, 64, Color{255, 255, 255, 0});
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 62; x++) ImageDrawPixel(&img, x, y, WHITE);
        for (int x = 0; x < 64; x++) {
            // DOT_CIRCLE (64..127): radius 29 leaves a 2 px transparent margin all around
            if (std::hypot((float)x - 31.5f, (float)y - 31.5f) <= 29.0f)
                ImageDrawPixel(&img, 64 + x, y, WHITE);
            // DOT_GLOW (128..191): radius 29 leaves a 2 px transparent margin all around
            float g = std::clamp(1.0f - std::hypot((float)x - 31.5f, (float)y - 31.5f) / 29.0f, 0.0f, 1.0f);
            ImageDrawPixel(&img, 128 + x, y, Color{255, 255, 255, (unsigned char)std::lround(255.0f * g * g * (3.0f - 2.0f * g))});
            // DOT_FADE_DOWN (192..255): sampled with 2 px horizontal inset & 1 px vertical inset
            float f = std::clamp(1.0f - (float)(y - 1) / 61.0f, 0.0f, 1.0f);
            ImageDrawPixel(&img, 192 + x, y, Color{255, 255, 255, (unsigned char)std::lround(255.0f * f * f)});
            // DOT_FADE_RIGHT (256..319): sampled with 1 px horizontal inset & 2 px vertical inset
            float h = std::clamp(1.0f - (float)(x - 1) / 61.0f, 0.0f, 1.0f);
            ImageDrawPixel(&img, 256 + x, y, Color{255, 255, 255, (unsigned char)std::lround(255.0f * h * h)});
        }
    }
    dot_tex = LoadTextureFromImage(img);
    UnloadImage(img);
#if defined(MRPG_SOFTWARE)
    SetTextureFilter(dot_tex, TEXTURE_FILTER_POINT);
#else
    SetTextureFilter(dot_tex, TEXTURE_FILTER_BILINEAR);
#endif
    Image vg = GenImageColor(128, 128, Color{0, 0, 0, 0});
    for (int y = 0; y < 128; y++)
        for (int x = 0; x < 128; x++) {
            float d = std::hypot((x - 63.5f) / 63.5f, (y - 63.5f) / 63.5f);
            float v = std::clamp((d - 0.55f) / 0.75f, 0.0f, 1.0f);
            ImageDrawPixel(&vg, x, y, Color{0, 0, 0, (unsigned char)std::lround(255 * v * v * 0.85f)});
        }
    vig_tex = LoadTextureFromImage(vg);
    UnloadImage(vg);
    SetTextureFilter(vig_tex, TEXTURE_FILTER_BILINEAR);
    return true;
}

void unload() {
    if (low_rt.id) UnloadRenderTexture(low_rt);
    low_rt = RenderTexture2D{};
    for (Cached& c : cache) {
        UnloadFont(c.font);
        for (auto& r : c.rings) UnloadTexture(r.second);
    }
    cache.clear();
    font_data[0].clear();
    font_data[1].clear();
    if (dot_tex.id) UnloadTexture(dot_tex);
    if (vig_tex.id) UnloadTexture(vig_tex);
    dot_tex = Texture2D{};
    vig_tex = Texture2D{};
}

int fs(int size) { return size >= 11 ? size + 2 : size + 3; }
float tw(const std::string& s, int size) { return width_face(SANS, (float)fs(size), s); }
void t(Vector2 p, const std::string& s, int size, Color col, float w, int al) { draw_face(SANS, (float)fs(size), p, s, col, w, al, 0); }
void to(Vector2 p, const std::string& s, int size, Color col, float w, int al) { draw_face(SANS, (float)fs(size), p, s, col, w, al, 1.0f); }
float title_w(const std::string& s, int size) { return width_face(TITLE, (float)size, s); }
void title(Vector2 p, const std::string& s, int size, Color col, float w, int al) { draw_face(TITLE, (float)size, p, s, col, w, al, 1.25f); }

void t_ol(Vector2 p, const std::string& s, float em, Color col, float ow, float w, int al) { draw_face(SANS, em, p, s, col, w, al, std::max(0.4f, ow)); }
void t_ring(Vector2 p, const std::string& s, float em, Color col, float ow, float w, int al) { draw_face(SANS, em, p, s, col, w, al, std::max(0.4f, ow), false); }
void t_em(Vector2 p, const std::string& s, float em, Color col, float w, int al, bool outline) {
    draw_face(SANS, em, p, s, col, w, al, outline ? std::max(0.6f, em * 0.065f) : 0.0f);
}
float tw_em(const std::string& s, float em) { return width_face(SANS, em, s); }

// The DrawText calls of the port kept Godot's layout sizes and put y about 0.84 of a size over the baseline
void text_top(const std::string& s, float x, float y, int size, Color col) {
    draw_face(SANS, (float)fs(size), {x, y + (float)size * 0.84f}, s, col, -1, 0, 0);
}
int measure_top(const std::string& s, int size) { return (int)std::ceil(width_face(SANS, (float)fs(size), s)); }

// ---------- shapes ----------
Color alpha(Color c, float a) { c.a = (unsigned char)std::lround(std::clamp(a, 0.0f, 1.0f) * 255); return c; }
Color mix(Color a, Color b, float k) {
    k = std::clamp(k, 0.0f, 1.0f);
    auto m = [k](unsigned char x, unsigned char y) { return (unsigned char)std::lround(x + (y - x) * k); };
    return {m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a)};
}
Color lighter(Color c, float k) { return mix(c, Color{255, 255, 255, c.a}, k); }
Color darker(Color c, float k) { return mix(c, Color{0, 0, 0, c.a}, k); }
Rectangle grow(Rectangle r, float g) { return {r.x - g, r.y - g, r.width + 2 * g, r.height + 2 * g}; }
bool hovered(Rectangle r) { return CheckCollisionPointRec(GetMousePosition(), r); }
bool clicked(Rectangle r) { return hovered(r) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT); }

void box(Rectangle r, Color bg, Color line, float rad, float bw) {
    if (r.width <= 0 || r.height <= 0) return;
    if (low_mode) {
        if (bg.a) DrawRectangleRec(r, bg);
        if (line.a && bw > 0) DrawRectangleLinesEx(r, bw, line);
        return;
    }
    float m = std::min(r.width, r.height);
    float rr = std::min(rad, m * 0.5f);
    float k = rr * 2 / m;
    int seg = std::clamp((int)(rr * S / 2.5f), 3, 10);
    if (bg.a) {
        if (rr * S > 1) DrawRectangleRounded(r, k, seg, bg);
        else DrawRectangleRec(r, bg);
    }
    if (line.a && bw > 0) {
        if (rr * S > 1) DrawRectangleRoundedLinesEx(r, k, seg, bw, line);
        else DrawRectangleLinesEx(r, bw, line);
    }
}

void grad(Rectangle r, Color top, Color bottom) { DrawRectangleGradientEx(r, top, bottom, bottom, top); }

void inset(Rectangle r) {
    box(r, fcol(0.03f, 0.028f, 0.035f, 0.75f), fcol(0.22f, 0.18f, 0.13f), 6, 1);
    DrawRectangleRec({r.x + 2, r.y + 1, r.width - 4, 2}, fcol(0, 0, 0, 0.5f));
}

void diamond(Vector2 c, float s, Color col) {
    DrawTriangle({c.x, c.y - s}, {c.x - s, c.y}, {c.x + s, c.y}, col);
    DrawTriangle({c.x - s, c.y}, {c.x, c.y + s}, {c.x + s, c.y}, col);
}

void rule(Vector2 p, float w) {
    DrawLineEx(p, {p.x + w, p.y}, 1.0f, fcol(0.55f, 0.42f, 0.2f, 0.7f));
    diamond({p.x + w * 0.5f, p.y}, 3.5f, UI_GOLD);
}

void frame(Rectangle r, Color accent) {
    box(grow(r, 3), fcol(0, 0, 0, 0.55f), UI_NONE, 9);
    grad(r, fcol(0.10f, 0.09f, 0.11f, 0.98f), fcol(0.035f, 0.03f, 0.04f, 0.98f));
    box(r, UI_NONE, fcol(0.62f, 0.48f, 0.24f), 4, 2);
    box(grow(r, -4), UI_NONE, alpha(accent, 0.22f), 3, 1);
    const Vector2 cs[4] = {{r.x, r.y}, {r.x + r.width, r.y}, {r.x + r.width, r.y + r.height}, {r.x, r.y + r.height}};
    for (Vector2 c : cs) {
        diamond(c, 6, fcol(0.1f, 0.08f, 0.06f));
        diamond(c, 4, accent);
    }
}

void panel(Rectangle r, const std::string& name, Color accent, float dim_a) {
    if (dim_a > 0) dim(dim_a);
    frame(r, accent);
    grad({r.x + 2, r.y + 2, r.width - 4, 40}, alpha(accent, 0.14f), alpha(accent, 0));
    title({r.x + 22, r.y + 33}, name, 20, accent);
    diamond({r.x + 30 + title_w(name, 20), r.y + 25}, 3, alpha(accent, 0.7f));
}

bool btn(Rectangle r, bool sel, Color accent) {
    bool hov = hovered(r);
    bool on = hov || sel;
    grad(r, on ? mix(UI_HOVER, accent, 0.12f) : lighter(UI_CARD, 0.04f), on ? darker(UI_HOVER, 0.5f) : darker(UI_CARD, 0.45f));
    box(r, UI_NONE, on ? accent : UI_LINE, 5, on ? 2.0f : 1.0f);
    DrawRectangleRec({r.x + 3, r.y + 1, r.width - 6, 1}, fcol(1, 1, 1, on ? 0.12f : 0.05f));
    if (sel) DrawRectangleRec({r.x + 2, r.y + 4, 3, r.height - 8}, accent);
    return hov;
}

float key(Vector2 p, const std::string& k, float w) {
    w = std::max(w, std::ceil(tw(k, 11)) + 8);
    box({p.x, p.y + 2, w, 18}, fcol(0, 0, 0, 0.7f), UI_NONE, 4);
    box({p.x, p.y, w, 18}, fcol(0.07f, 0.06f, 0.07f, 0.98f), fcol(0.5f, 0.4f, 0.22f), 4);
    t({p.x, p.y + 13}, k, 11, UI_GOLD, w, 1);
    return w;
}

bool btn_text(Rectangle r, const std::string& k, const std::string& label, bool sel, Color accent, const std::string& extra) {
    btn(r, sel, accent);
    float my = r.y + r.height * 0.5f + 5;
    float kw = 0;
    if (!k.empty()) kw = key({r.x + 10, r.y + r.height * 0.5f - 9}, k);
    t({r.x + (!k.empty() ? std::max(52.0f, kw + 20) : 14.0f), my}, label, 15, UI_TEXT);
    if (!extra.empty()) t({r.x, my}, extra, 12, UI_DIM, r.width - 14, 2);
    return clicked(r);
}

void bar(Rectangle r, float ratio, Color col, const std::string& label) {
    DrawRectangleRec(r, fcol(0, 0, 0, 0.65f));
    Rectangle f{r.x + 1, r.y + 1, (r.width - 2) * std::clamp(ratio, 0.0f, 1.0f), r.height - 2};
    DrawRectangleRec(f, col);
    if (r.height >= 8) DrawRectangleRec({f.x, f.y, f.width, f.height * 0.4f}, fcol(1, 1, 1, 0.18f));
    if (!label.empty()) to({r.x, r.y + r.height * 0.5f + 4}, label, 11, UI_TEXT, r.width, 1);
}

void glow(Vector2 c, float rad, Color col) { dot_region({129, 1, 62, 62}, {c.x - rad, c.y - rad, rad * 2, rad * 2}, col); }
void circ(Vector2 c, float rad, Color col) { dot_region({65, 1, 62, 62}, {c.x - rad, c.y - rad, rad * 2, rad * 2}, col); }
void shadow(Vector2 c, float w) { dot_region({65, 1, 62, 62}, {c.x - w, c.y - w * 0.32f, w * 2, w * 0.64f}, fcol(0, 0, 0, 0.38f)); }
void dot(DotPart part, Rectangle dst, Color col, bool flip_x) {
    const Rectangle src[5] = {{8, 8, 40, 40}, {65, 1, 62, 62}, {129, 1, 62, 62}, {194, 1, 60, 62}, {257, 2, 62, 60}};
    Rectangle sr = src[part];
    if (flip_x) sr.width = -sr.width;
    dot_region(sr, dst, col);
}

void vignette() {
    if (vig_tex.id == 0) return;
    float w = (float)LW, h = (float)LH;
    DrawTexturePro(vig_tex, {0, 0, 128, 128}, {-w * 0.1f, -h * 0.1f, w * 1.2f, h * 1.2f}, {0, 0}, 0, WHITE);
}

void dim(float a) { DrawRectangleRec({-1, -1, (float)LW + 2, (float)LH + 2}, fcol(0, 0, 0, a)); }

void kite(Vector2 c, float s, float wide, float drop, Color col) {
    Vector2 top{c.x, c.y - s}, l{c.x - s * wide, c.y + s * drop}, r{c.x + s * wide, c.y + s * drop}, b{c.x, c.y + s * 0.8f};
    DrawTriangle(top, l, r, col);
    DrawTriangle(l, b, r, col);
}

void ember(Vector2 c, float s) {
    glow(c, s * 1.5f, fcol(1, 0.45f, 0.1f, 0.55f));
    kite(c, s, 0.62f, 0.05f, fcol(1, 0.42f, 0.08f));
    Vector2 top{c.x, c.y - s * 0.45f}, l{c.x - s * 0.3f, c.y + s * 0.15f}, r{c.x + s * 0.3f, c.y + s * 0.15f}, b{c.x, c.y + s * 0.55f};
    DrawTriangle(top, l, r, fcol(1, 0.9f, 0.45f));
    DrawTriangle(l, b, r, fcol(1, 0.9f, 0.45f));
}

// port: a Godot line is its ascent plus its descent, each rounded up to a whole pixel at the font size
float line_h(int font_size) {
    const FontFace& F = FONT_FACES[SANS];
    return (float)((F.asc * font_size + F.upm - 1) / F.upm + (F.desc * font_size + F.upm - 1) / F.upm);
}

// the lines of a text wrapped at width w ('\n' starts a new line)
static std::vector<std::string> wrap_lines_raw(const std::string& s, int font_size, float w);
// the same text wrapped at the same width every frame: kept (cleared with the layouts when it grows)
static const std::vector<std::string>& wrap_lines(const std::string& s, int font_size, float w) {
    static std::unordered_map<uint64_t, std::pair<std::string, std::vector<std::string>>> wraps;
    const uint64_t key = text_key(SANS, (float)font_size, w + 0.5f, s);
    auto it = wraps.find(key);
    if (it != wraps.end() && it->second.first == s) return it->second.second;
    if (wraps.size() > 4000) wraps.clear();
    auto& e = wraps[key];
    e = {s, wrap_lines_raw(s, font_size, w)};
    return e.second;
}

static std::vector<std::string> wrap_lines_raw(const std::string& s, int font_size, float w) {
    std::vector<std::string> lines;
    std::string line, word;
    auto push_word = [&]() {
        if (word.empty()) return;
        std::string next = line.empty() ? word : line + " " + word;
        if (!line.empty() && width_face(SANS, (float)font_size, next) > w) { lines.push_back(line); line = word; }
        else line = next;
        word.clear();
    };
    for (char ch : s) {
        if (ch == ' ') push_word();
        else if (ch == '\n') { push_word(); lines.push_back(line); line.clear(); }
        else word += ch;
    }
    push_word();
    if (!line.empty()) lines.push_back(line);
    return lines;
}

int multiline(Vector2 p, const std::string& s, int font_size, float w, int max_lines, Color col, int al) {
    const std::vector<std::string>& lines = wrap_lines(s, font_size, w);
    int n = std::min((int)lines.size(), max_lines > 0 ? max_lines : 99);
    for (int i = 0; i < n; i++) draw_face(SANS, (float)font_size, {p.x, p.y + (float)i * line_h(font_size)}, lines[(size_t)i], col, w, al, 0);
    return n;
}

float multiline_h(const std::string& s, int font_size, float w) { // port: get_multiline_string_size().y
    return (float)wrap_lines(s, font_size, w).size() * line_h(font_size);
}

std::string vol_name(int v) { return v > 0 ? std::to_string(v) + "%" : "OFF"; }

void vol_row(Rectangle row, int& vol, int id, int& drag, bool& changed) {
    Rectangle r{row.x + row.width * 0.38f, row.y + row.height * 0.5f - 8, row.width * 0.44f, 16};
    Vector2 mp = GetMousePosition();
    Rectangle hit{r.x - 8, r.y - 10, r.width + 16, r.height + 20};
    bool over = CheckCollisionPointRec(mp, hit);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && over) drag = id;
    if (drag == id) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            int nv = (int)std::lround(std::clamp((mp.x - r.x) / r.width, 0.0f, 1.0f) * 20.0f) * 5; // 5% a step
            if (nv != vol) { vol = nv; changed = true; }
        } else { drag = 0; changed = true; }
    } else if (over) {
        float wheel = GetMouseWheelMove();
        if (wheel != 0) {
            int nv = std::clamp(vol + (wheel > 0 ? 5 : -5), 0, 100);
            if (nv != vol) { vol = nv; changed = true; }
        }
    }
    float f = (float)std::clamp(vol, 0, 100) / 100.0f;
    bool hot = drag == id || over;
    float mid = r.y + r.height * 0.5f;
    Rectangle tr{r.x, mid - 3, r.width, 6};
    box(tr, fcol(0.02f, 0.02f, 0.03f, 0.95f), fcol(0.3f, 0.26f, 0.2f), 3, 1);
    if (f > 0) box({tr.x, tr.y, tr.width * f, tr.height}, hot ? UI_GOLD : UI_BLUE, UI_NONE, 3);
    for (float q : {0.25f, 0.5f, 0.75f}) DrawRectangleRec({tr.x + tr.width * q - 0.5f, mid - 6, 1, 12}, fcol(1, 1, 1, 0.18f));
    Vector2 kc{tr.x + tr.width * f, mid};
    float kr = hot ? 8.0f : 7.0f;
    DrawCircleV({kc.x, kc.y + 1.5f}, kr, fcol(0, 0, 0, 0.6f));
    DrawCircleV(kc, kr, hot ? fcol(1, 0.9f, 0.6f) : fcol(0.85f, 0.85f, 0.9f));
    DrawCircleV(kc, 3, hot ? UI_GOLD : UI_BLUE);
    t({row.x, row.y + row.height * 0.5f + 5}, vol_name(vol), 12, vol > 0 ? UI_TEXT : UI_RED, row.width - 12, 2);
}

void menu_back(const Art& art) {
    const float ts = 48, vx = (float)LW, vy = (float)LH;
    for (int j = 0; j <= (int)(vy / ts); j++)
        for (int i = 0; i <= (int)(vx / ts); i++) {
            int hs = (i * 73 + j * 151) % 23;
            float k = 0.30f + (float)(hs % 5) * 0.02f;
            int col = 6 + (hs < 20 ? hs % 3 : 3);
            DrawTexturePro(art.tiles_px, {(float)(col * 34 + 1), 1, 32, 32}, {i * ts, j * ts, ts, ts}, {0, 0}, 0, fcol(k, k * 0.95f, k * 1.05f));
        }
    grad({0, vy * 0.62f, vx, vy * 0.38f + 1}, fcol(0, 0, 0, 0), fcol(0, 0, 0, 0.75f));
    grad({0, 0, vx, vy * 0.25f}, fcol(0, 0, 0, 0.6f), fcol(0, 0, 0, 0));
    for (float x : {vx * 0.52f, vx - 46.0f}) {
        Vector2 c{x, vy * 0.3f};
        glow(c, 150, fcol(1, 0.55f, 0.2f, 0.22f));
        glow(c, 60, fcol(1, 0.7f, 0.3f, 0.35f));
        draw_actor(art, "fire0", {c.x, c.y - 8}, 40, WHITE);
        DrawRectangleRec({c.x - 10, c.y + 12, 20, 6}, fcol(0.25f, 0.2f, 0.15f));
        DrawRectangleRec({c.x - 3, c.y + 18, 6, 26}, fcol(0.18f, 0.14f, 0.1f));
    }
}

} // namespace ui
