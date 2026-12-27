/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The in-game updater (port: updater.gd): asks both forges for update/manifest.json of the v7 branch,
// downloads this PC's zip with the system's curl (wget on Linux), checks its sha256, unpacks it into
// <data>/updates/<version>/ and restarts. src/game/update_boot.cpp starts that version from then on.
// The rules (which state, what blocks the menu) are in src/core/update7.h.
#pragma once
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "../core/update7.h"

// updates are on in the packaged builds (MRPG_UPDATES) or when MICRORPG_UPDATE_URL names a test server;
// MICRORPG_NO_UPDATE=1 turns them off
bool updates_enabled();

struct GameUpdater {
    GameUpdater() = default;
    GameUpdater(const GameUpdater&) = delete;
    GameUpdater& operator=(const GameUpdater&) = delete;
    ~GameUpdater() { stop(); }

    // data: the save folder (updates/ goes inside)
    void setup(const std::string& data);
    // asks the forges in the background; silent keeps what the menu shows until the answer (re-checks)
    void check(bool silent = false);
    // checks again when the last answer is older than RECHECK_SECONDS (the menu opens, every 15 minutes)
    void check_if_stale(double now);
    void install();
    void stop();
    void fail(const std::string& msg); // the screen shows it and offers Try again

    // a copy of what the screens need, safe to read every frame
    struct View {
        UpdState state = UpdState::Off;
        Manifest7 m;
        std::string error, note, from;
        long long done = 0, total = 0;
    };
    View view() const;
    void show(const View& fake) { std::lock_guard<std::mutex> lk(mu); v = fake; } // --screen update pictures
    bool blocks_play() const { return update_blocks_play(view().state); }

    // wait for the running check or install (the --check-update and --update command line)
    void wait();

    static constexpr double RECHECK_SECONDS = 15.0 * 60.0;

private:
    void run_check();
    void run_install(Manifest7 m, int source);
    void set_state(UpdState s);
    void join();

    std::string dir;          // <data>/updates
    mutable std::mutex mu;
    std::thread th;
    bool busy = false;
    bool cancel = false;
    long long child = 0;
    std::vector<long long> check_slots; // the manifest requests running now
    View v;
    int source = -1;
    std::string part;         // the download in progress, for the progress bar
    double last_check = -1e9;
};

// Starts the game again after an update (the AppImage file, or the executable the player started, which
// then picks the new version). True when the new copy started: the caller closes the window and exits.
bool update_restart(int argc, char** argv);
