/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Online ranking client rules (port of online.gd): the outbox of best scores, when to send, what the
// server's answer means and the boards it sends back. Only scores travel, the game stays on LAN.
// No HTTP and no Raylib here: src/game/online_net.cpp runs the requests (with the system's curl) and
// hands the answers back to these functions, so the tests can play the server.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "ranking.h"

// port: online.gd URL, the public endpoint. Empty: off, like Godot 6.8.0 (MICRORPG_RANK_URL sets a beta one)
constexpr const char* ONLINE_URL = "";
constexpr double ONLINE_RETRY_S = 45.0;  // port: _retry.wait_time
constexpr double ONLINE_FRESH_S = 20.0;  // port: fetch, a board younger than this is not asked again
constexpr size_t ONLINE_BODY_MAX = 65536; // port: _get.body_size_limit

struct OnlineRow {
    std::string user, name, cls;
    int score = 0, floor = 1, t = 0, lv = 1;
};

struct OnlineBoard {
    std::vector<OnlineRow> top;
    int players = 0, me = 0;
    double at = 0; // when it came (seconds on the caller's clock)
};

// one request for the transport: POST base/submit with a JSON body, or GET base/top?board=..&pid=..
struct OnlineReq {
    bool post = false;
    std::string url, body, board;
};

struct OnlineRank {
    std::string base;             // endpoint without the last "/", "" = off
    OnlineOutbox box;             // best unsent score of every board, kept on disk
    bool sending = false;
    OnlineScore in_flight;        // the score being sent
    double retry_at = -1;         // a failed send waits until then (port: _retry)
    std::map<std::string, OnlineBoard> boards;
    std::string loading;          // board being fetched
    bool get_due = false;         // the fetch of `loading` still has to go out
    std::string error;
    std::string last_pid;
    int sent = 0;                 // scores the server took this session

    // url: MICRORPG_RANK_URL or ONLINE_URL; the outbox is read only when it was made for the same url
    void setup(const std::string& outbox_path, const std::string& url);
    bool enabled() const { return !base.empty(); }
    // port: submit. Keeps the best score of each board until the server answers
    void submit(const OnlineScore& s);
    // port: _pump. The next score to POST, when nothing is in flight and no retry wait runs
    bool next_send(double now, OnlineReq& out);
    // the answer to that POST. reached = the server answered (code is its HTTP status)
    void on_sent(bool reached, int code, double now);
    // port: fetch. Asks for a board unless it came less than 20 s ago
    void fetch(const std::string& board, const std::string& pid, double now);
    bool next_get(OnlineReq& out);
    // port: _on_top. An answer for a board no longer wanted is dropped
    void on_top(const std::string& board, bool reached, int code, const std::string& body, double now);
};

// port: online.gd deep_score, each ascension is worth 100 floors
inline int online_deep_score(int floor_n, int asc) { return asc * 100 + floor_n; }
// port: main.gd _rank_board, tab 1 the deepest, tab 2 today's Daily
std::string online_board(int tab, const std::string& utc_date);
// the JSON body of one score, as online.gd sends it
std::string online_score_json(const OnlineScore& s);
// a random 16 hex digit id for this PC (port: main.gd player_id "%08x%08x")
std::string online_new_pid(unsigned long long seed);
bool online_pid_ok(const std::string& pid);
std::string url_encode(const std::string& s);
