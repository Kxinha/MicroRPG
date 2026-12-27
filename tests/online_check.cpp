// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Plays the online ranking client against a real server (tests/online.sh starts the Godot worker.js in
// podman): queues scores like the game does, sends them with curl, reads the boards back.
//   microrpg_online_check URL [curl|wget]
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include "../src/core/online.h"
#include "../src/game/online_net.h"

static int fails = 0;
static void ok(bool c, const char* what) {
    std::printf("%s %s\n", c ? "[PASS]" : "[FAIL]", what);
    if (!c) fails++;
}

// send what OnlineRank wants until it has nothing left, like the game's frame loop
static void pump(OnlineRank& o, const std::string& dir, double& now) {
    for (int i = 0; i < 20; i++) {
        OnlineReq r;
        bool any = false;
        if (o.next_send(now, r)) { OnlineAnswer a = OnlineNet::run(r, dir); o.on_sent(a.reached, a.code, now); any = true; }
        if (o.next_get(r)) { OnlineAnswer a = OnlineNet::run(r, dir); o.on_top(a.req.board, a.reached, a.code, a.body, now); any = true; }
        now += 1;
        if (!any) return;
    }
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: %s URL [today]\n", argv[0]); return 2; }
    std::string url = argv[1], today = argc > 2 ? argv[2] : "";
    std::string dir = "/tmp/mrpg7-online-check";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    double now = 0;
    OnlineRank me;
    me.setup(dir + "/outbox.json", url);
    OnlineScore s;
    s.board = "deep"; s.pid = "0123456789abcdef"; s.user = "kxinha"; s.name = "Zé"; s.cls = "Mage";
    s.floor = 40; s.score = online_deep_score(40, 0); s.t = 900; s.lv = 20;
    me.submit(s);
    pump(me, dir, now);
    ok(me.sent == 1 && me.box.queue.empty(), "a run reaches the server and leaves the outbox");
    OnlineRank ana;
    ana.setup(dir + "/outbox2.json", url);
    OnlineScore b = s;
    b.pid = "fedcba9876543210"; b.user = "ana"; b.name = "Lyra"; b.cls = "Rogue"; b.floor = 55; b.score = 255; b.lv = 30;
    ana.submit(b); // two ascensions and floor 55
    pump(ana, dir, now);
    ok(ana.sent == 1, "a second player too");
    me.fetch("deep", s.pid, now);
    pump(me, dir, now);
    const OnlineBoard& d = me.boards["deep"];
    ok(d.top.size() == 2 && d.top[0].user == "ana" && d.top[0].score == 255 && d.top[1].name == "Zé", "the deepest board comes back, accents and all");
    ok(d.players == 2 && d.me == 2, "with my place: 2 of 2");
    OnlineScore bad = s;
    bad.score = 42; bad.floor = 40; // not floor + whole ascensions: the server refuses it for good
    me.submit(bad);
    pump(me, dir, now);
    ok(me.box.queue.empty() && me.sent == 1, "a score the server refuses is dropped, not retried");
    if (!today.empty()) {
        OnlineScore dl = s;
        dl.board = "daily-" + today; dl.floor = 12; dl.score = 12; dl.t = 800;
        me.submit(dl);
        pump(me, dir, now);
        me.fetch(dl.board, s.pid, now);
        pump(me, dir, now);
        const OnlineBoard& db = me.boards[dl.board];
        ok(db.top.size() == 1 && db.top[0].t == 800 && db.me == 1, "today's Daily board");
    }
    OnlineRank gone;
    gone.setup(dir + "/outbox3.json", "http://127.0.0.1:9");
    gone.submit(s);
    pump(gone, dir, now);
    ok(gone.box.queue.size() == 1 && gone.retry_at > 0, "no server: the score waits on disk for the next try");
    gone.fetch("deep", s.pid, now);
    pump(gone, dir, now);
    ok(gone.error == "Could not reach the online ranking", "and the board says so");
    std::printf("=== ONLINE CLIENT: %d failures ===\n", fails);
    std::filesystem::remove_all(dir);
    return fails ? 1 : 0;
}
