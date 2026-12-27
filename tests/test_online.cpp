// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Online ranking client (online.gd): outbox, retries, what the server's answers mean, the boards.
// The tests play the server: no network here (tests/online.sh runs the real worker.js).
#include <cstdio>
#include "../src/core/json.h"
#include "../src/core/online.h"
#include "check.h"

namespace {
OnlineScore score(const std::string& board, int floor, int t) {
    OnlineScore s;
    s.board = board; s.pid = "0123456789abcdef"; s.user = "kxinha"; s.name = "Zé the Long Named Hero"; s.cls = "Mage";
    s.floor = floor; s.score = board == "deep" ? floor : floor; s.t = t; s.lv = 20;
    return s;
}
}

TEST(online_off_without_an_address) {
    OnlineRank o;
    o.setup("/tmp/mrpg7_test_online_off.json", ONLINE_URL);
    CHECK(!o.enabled()); // port: Godot 6.8.0 ships an empty URL too
    o.submit(score("deep", 10, 100));
    OnlineReq r;
    CHECK(!o.next_send(0, r));
    o.fetch("deep", "0123456789abcdef", 0);
    CHECK(o.error == "The online ranking is not set up in this build");
    CHECK(!o.next_get(r));
}

TEST(online_sends_the_best_and_retries) {
    const std::string p = "/tmp/mrpg7_test_online.json";
    std::remove(p.c_str());
    OnlineRank o;
    o.setup(p, "http://127.0.0.1:8787/");
    CHECK(o.enabled() && o.base == "http://127.0.0.1:8787");
    o.submit(score("deep", 40, 900));
    o.submit(score("deep", 30, 100)); // worse: never replaces the better one
    OnlineReq r;
    CHECK(o.next_send(0, r));
    CHECK(r.post && r.url == "http://127.0.0.1:8787/submit" && r.board == "deep");
    Json b;
    CHECK(Json::parse(r.body, b) && b.get("floor")->n == 40 && b.get("score")->n == 40 && b.get("lv")->n == 20);
    CHECK(b.get("name")->s.size() <= 14); // port: hero.substr(0, 14)
    CHECK(!o.next_send(0, r)); // one at a time
    o.submit(score("deep", 41, 950)); // a better one arrives while the first flies
    o.on_sent(true, 200, 1);
    CHECK(o.sent == 1);
    CHECK(o.box.queue.count("deep") == 1 && o.box.queue["deep"].floor == 41); // still waits its turn
    CHECK(o.next_send(1, r));
    o.on_sent(false, 0, 2); // no network: 45 s of rest, kept on disk meanwhile
    CHECK(!o.next_send(30, r));
    OnlineRank again; // the game closed and opened again
    again.setup(p, "http://127.0.0.1:8787");
    CHECK(again.box.queue.count("deep") == 1);
    OnlineRank other; // another server never gets this outbox
    other.setup(p, "https://rank.example.com");
    CHECK(other.box.queue.empty());
    CHECK(o.next_send(48, r));
    o.on_sent(true, 429, 48); // busy: later
    CHECK(o.box.queue.count("deep") == 1);
    CHECK(o.next_send(100, r));
    o.on_sent(true, 400, 100); // refused for good: dropped
    CHECK(o.box.queue.empty());
    CHECK(o.sent == 1);
    std::remove(p.c_str());
}

TEST(online_boards_from_the_server) {
    OnlineRank o;
    o.setup("/tmp/mrpg7_test_online_b.json", "http://h");
    o.fetch("daily-2026-12-18", "0123456789abcdef", 0);
    OnlineReq r;
    CHECK(o.next_get(r));
    CHECK(!r.post && r.url == "http://h/top?board=daily-2026-12-18&pid=0123456789abcdef");
    CHECK(!o.next_get(r));
    o.on_top("daily-2026-12-18", true, 200,
             R"({"board":"daily-2026-12-18","top":[{"user":"ana","name":"Lyra","cls":"Mage","score":12,"floor":12,"t":500,"lv":9},)"
             R"({"user":"kxinha","name":"Zé","cls":"Rogue","score":12,"floor":12,"t":800,"lv":8}],"players":2,"me":2})", 0.5);
    const OnlineBoard& b = o.boards["daily-2026-12-18"];
    CHECK(b.top.size() == 2 && b.top[0].user == "ana" && b.top[1].name == "Zé" && b.top[1].t == 800);
    CHECK(b.players == 2 && b.me == 2 && o.loading.empty());
    o.fetch("daily-2026-12-18", "0123456789abcdef", 10); // fresh: not asked again
    CHECK(!o.next_get(r));
    o.fetch("daily-2026-12-18", "0123456789abcdef", 25);
    CHECK(o.next_get(r));
    o.fetch("deep", "0123456789abcdef", 25); // the player switched tabs before the answer
    o.on_top("daily-2026-12-18", true, 200, R"({"top":[],"players":0,"me":0})", 26);
    CHECK(o.boards["daily-2026-12-18"].top.size() == 2); // the old answer is dropped
    CHECK(o.next_get(r) && r.board == "deep");
    o.on_top("deep", true, 200, "<html>oops</html>", 27);
    CHECK(o.error == "The online ranking sent something odd");
    o.fetch("deep", "0123456789abcdef", 28);
    CHECK(o.next_get(r));
    o.on_top("deep", false, 0, "", 29);
    CHECK(o.error == "Could not reach the online ranking");
}

TEST(online_ids_and_boards) {
    std::string a = online_new_pid(1), b = online_new_pid(2);
    CHECK(online_pid_ok(a) && online_pid_ok(b) && a != b);
    CHECK(!online_pid_ok("0123") && !online_pid_ok("0123456789ABCDEF"));
    CHECK(online_board(1, "2026-12-18") == "deep" && online_board(2, "2026-12-18") == "daily-2026-12-18");
    CHECK(online_deep_score(37, 2) == 237);
    CHECK(url_encode("a b/é") == "a%20b%2F%C3%A9");
}
