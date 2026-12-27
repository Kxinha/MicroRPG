/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The recorded music and sound packs of the game (the same files as Godot 6.8.0), downloaded once
// into the data folder. port: game_audio.gd PACK_N/PACK_SHA, AMB_N/AMB_SHA, _file and _downloaded.
// No Raylib and no network here: src/game/pack_fetch.cpp runs the download.
#pragma once
#include <string>
#include <vector>

struct AudioPack {
    const char* file;   // "audio-2.zip"
    const char* sha;    // sha256 of the whole file
    long long size;     // bytes, for the percentage on the menu
    const char* what;   // "music and sounds"
    bool v7 = false;    // on the v7 branch's update/ (MicroRPG 7 files), else on main's (the Godot packs)
};
constexpr int AUDIO_PACK_N = 2;
extern const AudioPack AUDIO_PACKS[AUDIO_PACK_N];

// where it comes from: update/<file> of the GitHub mirror, then GitLab (MICRORPG_UPDATE_URL for tests)
std::vector<std::string> audio_pack_urls(const AudioPack& p);
// a finished download with the right sha256 becomes final_path and older packs of the same kind in
// that folder go away (audio-1.zip); a wrong or broken file is deleted. True when final_path is ready.
bool audio_pack_install(const std::string& part, const std::string& final_path, const std::string& sha);
// one line for the menu while it downloads: "Downloading music and sounds: 42%"
std::string audio_pack_status(const AudioPack& p, long long have);
