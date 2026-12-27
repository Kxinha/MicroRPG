/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The look of every screen. port: main.gd UI kit (_box, _grad, _frame, _panel, _btn, _btn_text, _key,
// _bar, _inset, _rule, _diamond, _t, _to, _title, _menu_back) and the way Godot stretches the game:
// every screen is laid out on an 800 x 560 canvas that grows with the window (canvas_items + expand),
// so 16:9, 21:9, 1080p and 4K all show the same layout, only sharper. Text is drawn from fonts made at
// the real pixel size, so it never looks blurry or pixelated.
#pragma once
#include <string>
#include "raylib.h"

struct Art; // render.h

namespace ui {

// port: main.gd UI_* colors
inline constexpr Color UI_BG{15, 14, 18, 245}, UI_CARD{28, 26, 33, 245}, UI_HOVER{51, 41, 31, 250}, UI_LINE{82, 69, 51, 255};
inline constexpr Color UI_TEXT{242, 237, 224, 255}, UI_DIM{173, 163, 145, 255}, UI_BLUE{102, 199, 255, 255};
inline constexpr Color UI_GOLD{255, 209, 82, 255}, UI_GREEN{102, 235, 140, 255}, UI_RED{255, 102, 107, 255};
inline constexpr Color UI_VIOLET{173, 115, 255, 255}, UI_NONE{0, 0, 0, 0};

// ---- the canvas ----
inline constexpr float BASE_W = 800, BASE_H = 560; // project.godot viewport
extern float S;   // drawn pixels per canvas unit (window pixels; 1 on the Low canvas)
extern int LW, LH; // canvas size of the window (995 x 560 at 16:9)
// reads the window size, scales the mouse and starts drawing on the canvas. low: port of Godot's Low
// graphics, the canvas is drawn at its own size (800 x 560 and wider) and stretched to the window
void begin_frame(bool low = false, Color clear = Color{8, 10, 15, 255});
void end_frame();
bool low_canvas(); // this frame is drawn on the small Low canvas
bool low_gfx();    // true while drawing with Low graphics (even when window == LW x LH)
void pause_canvas();  // temporarily leave active canvas/camera to bake an offscreen RenderTexture2D
void resume_canvas(); // restore active canvas/camera after offscreen bake
void scissor(Rectangle r); // canvas units
void scissor_end();

// ---- fonts: Source Sans 3 Semibold for every text, Cinzel Bold for titles (both OFL, assets/fonts) ----
bool load(const std::string& assets_dir); // fonts and the soft dot texture; false if a font is missing
void unload();
int fs(int size);                                   // port: main.gd fs(), the layout size -> font size
float tw(const std::string& s, int size);           // width of a text at a layout size
// text with its baseline at p; al 0 left, 1 center, 2 right inside width w (port: _t)
void t(Vector2 p, const std::string& s, int size, Color col, float w = -1, int al = 0);
void to(Vector2 p, const std::string& s, int size, Color col, float w = -1, int al = 0); // with a dark outline (_to)
float title_w(const std::string& s, int size);
void title(Vector2 p, const std::string& s, int size, Color col, float w = -1, int al = 0); // Cinzel (_title)
// text at a font size given straight (no fs()), for world numbers that scale with the zoom
void t_em(Vector2 p, const std::string& s, float em, Color col, float w = -1, int al = 0, bool outline = false);
float tw_em(const std::string& s, float em);
// the same with a dark outline ow canvas units thick (port: draw_string_outline with a size)
void t_ol(Vector2 p, const std::string& s, float em, Color col, float ow, float w = -1, int al = 0);
void t_ring(Vector2 p, const std::string& s, float em, Color col, float ow, float w = -1, int al = 0);
// Text of the screens ported with DrawText calls: y is the top of the line, size the Godot layout size
void text_top(const std::string& s, float x, float y, int size, Color col);
int measure_top(const std::string& s, int size);

// ---- shapes ----
Color alpha(Color c, float a);
Color mix(Color a, Color b, float k);
Color lighter(Color c, float k);
Color darker(Color c, float k);
Rectangle grow(Rectangle r, float g);
bool hovered(Rectangle r);
bool clicked(Rectangle r);
void box(Rectangle r, Color bg, Color line = UI_NONE, float rad = 6, float bw = 1);   // _box
void grad(Rectangle r, Color top, Color bottom);                                   // _grad
void inset(Rectangle r);                                                            // _inset
void diamond(Vector2 c, float s, Color col);                                       // _diamond
void rule(Vector2 p, float w);                                                      // _rule
void frame(Rectangle r, Color accent = UI_GOLD);                                       // _frame
void panel(Rectangle r, const std::string& title, Color accent = UI_BLUE, float dim = 0); // _panel
bool btn(Rectangle r, bool sel = false, Color accent = UI_BLUE);                      // _btn, true while hovered
float key(Vector2 p, const std::string& k, float w = 32);                           // _key, returns its width
// _btn_text: a button with a key cap, a label and a dim line on the right; true when clicked
bool btn_text(Rectangle r, const std::string& key, const std::string& label, bool sel = false, Color accent = UI_BLUE,
              const std::string& extra = "");
void bar(Rectangle r, float ratio, Color col, const std::string& label = "");      // _bar
void glow(Vector2 c, float rad, Color col);   // _glow, a soft round light
void circ(Vector2 c, float rad, Color col);   // _circ, a filled circle from the same texture
void shadow(Vector2 c, float w);              // _shadow, the oval under a hero
// parts of main.gd _dot: solid square, hard circle, soft glow, fade from the top, fade from the left
enum DotPart { DOT_SOLID, DOT_CIRCLE, DOT_GLOW, DOT_FADE_DOWN, DOT_FADE_RIGHT };
void dot(DotPart part, Rectangle dst, Color col, bool flip_x = false);
void vignette();                              // the dark edges of the screen (high graphics)
void dim(float a);                            // darkens the whole canvas
void kite(Vector2 c, float s, float wide, float drop, Color col); // a 4 point flame shape (top, sides at drop, bottom)
void ember(Vector2 c, float s);               // eternal.gd ember_icon, the Soul Ember flame
// draw_multiline_string: wraps at width w, font size given straight (no fs()), p = first baseline
int multiline(Vector2 p, const std::string& s, int font_size, float w, int max_lines, Color col, int al = 0);
float line_h(int font_size);                  // height of one line of multiline()
float multiline_h(const std::string& s, int font_size, float w); // height multiline() would use
// port: main.gd _vol_slider + _vol_row: a volume bar inside a button row, drag or wheel 5% a step.
// drag holds which bar is held (0 none), id names this one; changed turns true when the value moved.
void vol_row(Rectangle row, int& vol, int id, int& drag, bool& changed);
std::string vol_name(int v);
// port: _menu_back, the dungeon wall with two braziers behind every menu screen
void menu_back(const Art& art);

} // namespace ui
