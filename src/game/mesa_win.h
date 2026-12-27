/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Windows with no GPU driver (Microsoft Basic Display Adapter, virtual machines) has no OpenGL. Godot 6.8.0
// carried ANGLE for that; MicroRPG 7 downloads Mesa's OpenGL (llvmpipe: every core of the processor, the
// official mesa-dist-win 26.3.2 MSVC build) once into the data folder and loads it from there, so the
// game folder is never touched and no administrator is needed. Until it is there, MicroRPG-software.exe
// (Raylib's single core software renderer) plays and downloads it. Everything here is a no-op elsewhere.
#pragma once
#include <string>
#include "../core/audio_pack.h"

constexpr int EXIT_MESA_READY = 42; // MicroRPG-software.exe: Mesa is in place, start the OpenGL game with it

const AudioPack* mesa_pack();                    // this PC's Mesa zip on the v7 branch, nullptr off Windows
std::string mesa_dir(const std::string& data);   // <data>/mesa
bool mesa_ready(const std::string& data);        // unpacked, and it never failed on this PC
bool mesa_bad(const std::string& data);
void mesa_mark_bad(const std::string& data);     // it could not open a window either: never again
// the downloaded zip: unpack it next to it and delete it. True when ready.
bool mesa_unpack(const std::string& zip, const std::string& data);
// MRPG_MESA=1 (set by mesa_relaunch): Windows looks for opengl32.dll in the Mesa folder first. Call before InitWindow.
bool mesa_use(const std::string& data);
// starts this executable again with MRPG_MESA=1 and waits: its exit code, or -1
int mesa_relaunch(int argc, char** argv);
