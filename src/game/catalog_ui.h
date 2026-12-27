/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Item Catalog screen (menu/game key C) and rare/new find card. port: catalog.gd.
#pragma once
#include <string>
#include "../core/catalog.h"
#include "render.h"

struct CatalogUI {
    int page = 0; // 0 Items, 1 Rarity guide, 2 The Void
    int sel_x = 0; // rarity 0..7
    int sel_y = 0; // kind index 0..NAMES_N-1
    int fl = 1;    // floor for odds preview
};

// Draws the Item Catalog screen; returns false on Esc or C.
bool draw_catalog_screen(const Catalog& cat, const Art& art, CatalogUI& ui, const std::string& hero_cls, int sw, int sh);

// Draws the pop-up card when a new or Epic+ item is found during play.
void draw_catalog_card(const Catalog& cat, const Art& art, int sw, int sh);
