/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// port: boot.gd. Before the window opens, the installed executable looks in <data>/updates/state.json:
// a newer version installed by the in-game updater starts instead (same arguments), and this process
// ends with its exit code. Three starts in a row that never reach the menu mark that version bad and
// the installed one plays again. No Raylib here (it runs before InitWindow).
#pragma once
#include <string>

// -1: carry on with this executable; otherwise the exit code to return from main
int update_boot(const std::string& data_dir, int argc, char** argv);
// the menu showed: this version starts fine (resets the try counter)
void update_boot_ok(const std::string& data_dir);
