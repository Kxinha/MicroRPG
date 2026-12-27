/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The HTTP of the online ranking (port: online.gd's HTTPRequest nodes), done in the background by the
// system's curl (Windows 10 and 11 ship curl.exe; wget as a second choice on Linux), like the audio
// download. One request at a time; the game asks OnlineRank (src/core/online.h) what to send.
#pragma once
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "../core/online.h"

struct OnlineAnswer {
    OnlineReq req;
    bool reached = false; // the server answered (code is its HTTP status)
    int code = 0;
    std::string body;
};

struct OnlineNet {
    OnlineNet() = default;
    OnlineNet(const OnlineNet&) = delete;
    OnlineNet& operator=(const OnlineNet&) = delete;
    ~OnlineNet() { stop(); }

    // dir: a folder of the game's own where the request and answer files live
    void start(const std::string& dir);
    void send(const OnlineReq& r);
    bool take(OnlineAnswer& out);
    void stop(); // the game closes: a request still running is stopped at once

    // one request, waiting for it (the worker thread and tests/online_check.cpp use it)
    static OnlineAnswer run(const OnlineReq& r, const std::string& dir, long long* child_slot = nullptr, std::mutex* mu = nullptr);

private:
    void work();
    bool running = false;
    std::string dir;
    std::thread th;
    std::mutex mu;
    std::condition_variable cv;
    bool cancel = false;
    std::deque<OnlineReq> todo;
    std::deque<OnlineAnswer> done;
    long long child = 0;
};

// Runs a program (no shell) and waits for it: stdout and stderr go to files ("" = nowhere).
// Returns its exit code, or -1 when it could not start (missing). child_slot (under mu) holds its
// pid or process handle while it runs, so stop() can end it.
int run_program(const std::vector<std::string>& args, const std::string& out_file, const std::string& err_file,
                long long* child_slot, std::mutex* mu);
void stop_program(long long child);
