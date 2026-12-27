/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Downloads the missing audio packs once, in the background, with the system's curl (wget as a
// second choice on Linux; Windows 10 and 11 ship curl.exe). The game has no HTTP code of its own.
// port: game_audio.gd _download/_downloaded (GitHub first, GitLab second, retry after 60 s).
#pragma once
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "../core/audio_pack.h"

struct PackFetch {
    PackFetch() = default;
    PackFetch(const PackFetch&) = delete;
    PackFetch& operator=(const PackFetch&) = delete;
    ~PackFetch() { stop(); }

    // starts once: downloads every pack of `packs` into dir (the audio packs, or Mesa on Windows)
    void start(const std::string& dir, const std::vector<AudioPack>& packs);
    bool started() const { return run; }
    // full paths of the packs that finished since the last call
    std::vector<std::string> take_ready();
    // one line for the menu while a pack downloads, empty otherwise
    std::string status() const;
    // the game closes: the download stops at once (the .part file is left for the next start to redo)
    void stop();

private:
    void work(std::string dir);
    int download(const std::string& url, const std::string& out); // exit code, -1 = no curl or wget
    int spawn_wait(std::vector<std::string> args);                  // -1 = the program is missing
    bool pause(int seconds);                                          // false when stopped meanwhile

    bool run = false;
    std::thread th;
    mutable std::mutex mu;
    std::condition_variable cv;
    bool cancel = false;
    std::vector<std::string> ready;
    std::vector<AudioPack> list;
    int cur = -1;          // index in list downloading now
    std::string cur_part;  // its .part file
    long long child = 0;   // curl's pid (Linux) or process handle (Windows)
};
