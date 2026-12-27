// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// port: online.gd, the online ranking client without its HTTP (see online.h). No Raylib here.
#include "online.h"

#include <algorithm>
#include <cstdio>
#include "json.h"
#include "rng.h"

void OnlineRank::setup(const std::string& outbox_path, const std::string& url) {
    base = url;
    while (!base.empty() && (base.back() == '/' || base.back() == ' ')) base.pop_back();
    box = OnlineOutbox{};
    box.load(outbox_path, base); // port: _ready, the outbox of another url is not ours
    box.path = outbox_path;
    box.url = base;
    sending = false;
    retry_at = -1;
    boards.clear();
    loading.clear();
    get_due = false;
    error.clear();
}

void OnlineRank::submit(const OnlineScore& s) {
    OnlineScore c = s;
    if (c.name.size() > 14) c.name = c.name.substr(0, 14); // port: hero.substr(0, 14)
    box.enqueue(c);
}

bool OnlineRank::next_send(double now, OnlineReq& out) {
    if (!enabled() || sending || box.queue.empty() || (retry_at >= 0 && now < retry_at)) return false;
    retry_at = -1;
    in_flight = box.queue.begin()->second;
    sending = true;
    out = OnlineReq{true, base + "/submit", online_score_json(in_flight), in_flight.board};
    return true;
}

void OnlineRank::on_sent(bool reached, int code, double now) {
    if (!sending) return;
    sending = false;
    const std::string board = in_flight.board;
    // port: _on_sent. 200 taken; a 4xx the server will never take (but 408 and 429 are "later") is dropped
    bool accepted = reached && code == 200;
    bool rejected = reached && code >= 400 && code < 500 && code != 408 && code != 429;
    if (accepted) {
        sent++;
        if (auto it = boards.find(board); it != boards.end()) it->second.at = -1e9; // the next look asks again
    }
    if (accepted || rejected) {
        auto it = box.queue.find(board);
        // a better score that came while this one flew stays queued
        if (it != box.queue.end() && it->second.score == in_flight.score && it->second.t == in_flight.t &&
            it->second.floor == in_flight.floor && it->second.lv == in_flight.lv)
            box.ack(board);
    } else {
        retry_at = now + ONLINE_RETRY_S;
    }
}

void OnlineRank::fetch(const std::string& board, const std::string& pid, double now) {
    if (!enabled()) { error = "The online ranking is not set up in this build"; return; }
    if (auto it = boards.find(board); it != boards.end() && now - it->second.at < ONLINE_FRESH_S) return;
    if (loading == board) return;
    last_pid = pid;
    loading = board; // port: an older fetch for another board is forgotten (Godot cancels it)
    get_due = true;
    error.clear();
}

bool OnlineRank::next_get(OnlineReq& out) {
    if (!get_due || loading.empty()) return false;
    get_due = false;
    out = OnlineReq{false, base + "/top?board=" + url_encode(loading) + "&pid=" + url_encode(last_pid), "", loading};
    return true;
}

void OnlineRank::on_top(const std::string& board, bool reached, int code, const std::string& body, double now) {
    if (board != loading) return;
    loading.clear();
    if (!reached || code != 200 || body.size() > ONLINE_BODY_MAX) { error = "Could not reach the online ranking"; return; }
    Json d;
    const Json* top = nullptr;
    if (Json::parse(body, d) && d.type == Json::OBJ) top = d.get("top");
    if (!top || top->type != Json::ARR) { error = "The online ranking sent something odd"; return; }
    OnlineBoard b;
    auto num = [](const Json& o, const char* k, int def) {
        const Json* v = o.get(k);
        return v && v->type == Json::NUM ? (int)v->n : def;
    };
    auto str = [](const Json& o, const char* k) {
        const Json* v = o.get(k);
        return v && v->type == Json::STR ? v->s : std::string("?");
    };
    for (const Json& e : top->a) {
        if (e.type != Json::OBJ) continue;
        OnlineRow r;
        r.user = str(e, "user");
        r.name = str(e, "name");
        r.cls = str(e, "cls");
        r.score = num(e, "score", 0);
        r.floor = num(e, "floor", 1);
        r.t = num(e, "t", 0);
        r.lv = num(e, "lv", 1);
        b.top.push_back(r);
    }
    b.players = num(d, "players", 0);
    b.me = num(d, "me", 0);
    b.at = now;
    boards[board] = b;
}

std::string online_board(int tab, const std::string& utc_date) {
    return tab == 1 ? std::string("deep") : "daily-" + utc_date;
}

std::string online_score_json(const OnlineScore& s) {
    Json j = Json::object();
    j.o["board"] = Json::str(s.board);
    j.o["pid"] = Json::str(s.pid);
    j.o["user"] = Json::str(s.user);
    j.o["name"] = Json::str(s.name);
    j.o["cls"] = Json::str(s.cls);
    j.o["floor"] = Json::num(s.floor);
    j.o["score"] = Json::num(s.score);
    j.o["t"] = Json::num(s.t);
    j.o["lv"] = Json::num(s.lv);
    return j.dump();
}

std::string online_new_pid(unsigned long long seed) {
    Rng r(seed);
    char buf[24];
    std::snprintf(buf, sizeof buf, "%08x%08x", (unsigned)r.next(), (unsigned)r.next());
    return buf;
}

bool online_pid_ok(const std::string& pid) {
    if (pid.size() != 16) return false;
    for (char c : pid)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}

std::string url_encode(const std::string& s) {
    static const char* HEX = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') out += (char)c;
        else { out += '%'; out += HEX[c >> 4]; out += HEX[c & 15]; }
    }
    return out;
}
