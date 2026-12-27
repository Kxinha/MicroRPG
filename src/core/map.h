/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The tile grid of a floor. One char per tile, same letters as the Godot version:
// '#' wall, '.' floor, '+' closed door, '/' open door, '>' stairs, '=' liquid pool,
// '^' spike trap, '&' shrine, '~' mana spring, 'b' unlit brazier, 'B' lit brazier, '*' fallen star (Void arenas).
#pragma once
#include <string>
#include <vector>
#include "geom.h"

namespace tile {
constexpr char WALL = '#', FLOOR = '.', DOOR = '+', DOOR_OPEN = '/', STAIRS = '>', POOL = '=',
               TRAP = '^', SHRINE = '&', SPRING = '~', BRAZIER = 'b', BRAZIER_LIT = 'B', SECRET = '%',
               STAR = '*'; // walkable, shines like a lit brazier
// Bodies cannot stand here
inline bool solid(char c) { return c == WALL || c == '%' || c == DOOR; }
// A path may go through here once the door is opened (used by reachability and the bot)
inline bool passable(char c) { return !solid(c) || c == DOOR; }
} // namespace tile

struct Map {
    int w = 0, h = 0;
    std::vector<char> t;
    int rev = 0;                   // grows on every change, so the sight knows when to look again

    void reset(int nw, int nh, char fill) { w = nw; h = nh; t.assign((size_t)(w * h), fill); rev++; }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    char at(int x, int y) const { return inside(x, y) ? t[(size_t)(y * w + x)] : tile::WALL; }
    void set(int x, int y, char c) { if (inside(x, y)) { t[(size_t)(y * w + x)] = c; rev++; } }
    bool solid(int x, int y) const { return tile::solid(at(x, y)); }
    std::string row(int y) const { return std::string(t.begin() + y * w, t.begin() + (y + 1) * w); }
};
