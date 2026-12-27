/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The in-game updates of MicroRPG 7 (port of updater.gd + boot.gd), the rules only: no Raylib, no network.
// A new version is published by putting its zips and update/manifest.json on the v7 branch of both
// forges (tools/publish-update.sh), never as a release. The game reads the manifest at the start, and while
// a newer version exists the menu offers only Update and Quit. The update lands in the data folder
// (updates/<version>/), so it needs no password even for deb, rpm, pacman and AppImage installs, and the
// installed executable starts it on every launch (src/game/update_boot.cpp).
#pragma once
#include <map>
#include <string>
#include <vector>
#include "updater.h"

struct UpdFile {
    std::string file;   // "MicroRPG-7.3.0-windows-x86_64.zip", a plain name inside update/
    std::string sha256; // 64 hex digits
    long long size = 0;
};

struct Manifest7 {
    std::string version;
    std::string date;
    std::vector<std::string> notes;
    std::map<std::string, UpdFile> files; // platform ("windows", "windows32", "linux", "linux32") -> zip
};

// only a manifest whose every field has the expected shape is trusted (port: valid_manifest)
bool parse_manifest7(const std::string& text, Manifest7& out);
std::string manifest7_json(const Manifest7& m);
bool update_safe_name(const std::string& s);
bool update_is_sha(const std::string& s);

// this executable's platform key in the manifest
const char* update_platform();
// where update/manifest.json and the zips are read: the v7 branch on GitHub, then GitLab
// (MICRORPG_UPDATE_URL points at a test server)
std::vector<UpdateMirror> update_mirrors();

enum class UpdState { Off, Checking, Current, Offline, Needed, Downloading, Installing, Restarting, Failed };
// true while no run may start or be joined (port: blocks_play)
bool update_blocks_play(UpdState s);

// One answer per mirror: ok with its manifest, or the error text.
struct MirrorAnswer {
    bool ok = false;
    Manifest7 m;
    std::string error;
};
struct UpdDecision {
    UpdState state = UpdState::Offline;
    Manifest7 m;          // the manifest the decision is about
    int source = -1;      // mirror that had it (-1 = the remembered one)
    bool remember = false; // write m as the pending update (pending.json)
    bool forget = false;   // the remembered one is done with (delete pending.json)
    std::string note;      // one quiet line for the menu (offline)
    std::string error;     // why it failed
};
// port: updater.gd _check_finished. `pending` is the remembered requirement (has_pending false if none),
// `bad` a version that failed to start three times on this PC.
UpdDecision update_decide(const std::vector<MirrorAnswer>& answers, const std::vector<std::string>& mirror_names,
                          bool has_pending, const Manifest7& pending, const std::string& running, const std::string& bad);

// ---- the installed update in the data folder (updates/state.json), read before the window opens ----
struct BootState {
    std::string version; // the update in updates/<version>/
    int tries = 0;       // starts that never reached the menu
    std::string bad;     // a version that failed to start three times (never started again)
};
bool boot_state_parse(const std::string& text, BootState& out);
std::string boot_state_json(const BootState& b);
constexpr int BOOT_MAX_TRIES = 3;
// What to start: the update's version when it is newer than `own` and its executable exists, "" for this
// executable. Counts the try; the third failed start marks it bad and falls back to `own`.
std::string boot_pick(BootState& b, const std::string& own, bool update_exe_exists);
