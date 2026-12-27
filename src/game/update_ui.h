/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// port: main.gd _draw_update, shown instead of the main menu while an update blocks play:
// no run can start until it is installed. Keys U / Enter / Space update, Q / Esc quit.
#pragma once
#include "update_net.h"

struct Art;
enum UpdateAct { UPD_NONE, UPD_INSTALL, UPD_QUIT };
int draw_update(const Art& art, const GameUpdater::View& u, const std::string& version_line, int sw, int sh);
// "3.4 MB" / "12 KB" (port: _size_text)
std::string size_text(long long n);
