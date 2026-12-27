// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Multiplayer stress test with no window: one host or one guest per process, bots play, every second one
// line of numbers. tests/net_stress.sh starts a host and 5 guests (6 heroes), on this PC or in podman
// containers with a slow link (tc netem).
//   microrpg_netstress host PORT --guests 5 --seconds 60 [--floor 31] [--curses horde,splitter] [--seed 7]
//   microrpg_netstress join IP PORT --name G2 [--seconds 70] [--class Mage]
// Host line:  t, sim ms (avg/max), net ms (avg/max), enemies, items, floats, per guest KB/s sent and backlog KB
// Guest line: t, poll ms (avg/max), KB/s read, lag ms (how far behind the host's clock the newest state is)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#include "core/bot.h"
#include "core/net.h"
#include "core/world.h"

namespace {
using Clock = std::chrono::steady_clock;
double now_s() { return std::chrono::duration<double>(Clock::now().time_since_epoch()).count(); }

struct Stat {
    double sum = 0, mx = 0; int n = 0;
    void add(double v) { sum += v; mx = std::max(mx, v); n++; }
    double avg() const { return n ? sum / n : 0; }
    void reset() { *this = Stat{}; }
};

bool g_strong = false; // --strong: every hero hits for thousands, so monsters die (and split, drop gold) all the time
void god(World& w) {
    w.hero.alive = true; w.hero.hp = w.hero.max_hp;
    if (g_strong) { w.hero.atk = 4000; for (PartyHero& ph : w.party) { ph.atk = 4000; if (ph.full_init) ph.full.atk = 4000; } }
    for (PartyHero& ph : w.party) {
        ph.alive = true; ph.hp = ph.max_hp;
        if (ph.full_init) { ph.full.alive = true; ph.full.hp = ph.full.max_hp; }
    }
}

std::vector<std::string> split(const std::string& s, char c) {
    std::vector<std::string> out; std::string cur;
    for (char ch : s) { if (ch == c) { if (!cur.empty()) out.push_back(cur); cur.clear(); } else cur += ch; }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

int run_host(uint16_t port, int guests, double seconds, int floor, const std::string& curses, uint64_t seed, const std::string& mode) {
    World w;
    w.init_game(seed, "Paladin", floor, mode);
    NetSession net;
    if (!net.host(port)) { std::fprintf(stderr, "host: cannot listen on %u\n", port); return 1; }
    std::printf("host listening on %u, waiting for %d guests\n", net.port, guests);
    std::fflush(stdout);
    Input idle{};
    double t_wait = now_s();
    while ((int)w.party.size() < guests && now_s() - t_wait < 60) {
        net.poll(TICK_DT, w, idle);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    std::printf("host: %zu guests in\n", w.party.size());
    if (!curses.empty()) { // the sigils, then the floor again so they shape it (like a run that bound them)
        w.curses = split(curses, ',');
        w.gen_floor();
    }
    Bot bot;
    Stat sim, netp;
    std::vector<uint64_t> tx0(net.peers.size());
    for (size_t i = 0; i < net.peers.size(); i++) tx0[i] = net.peers[i].tx_total;
    const double t0 = now_s();
    double next = t0, last_line = t0;
    int sec = 0;
    while (now_s() - t0 < seconds) {
        double a = now_s();
        god(w);
        w.tick(bot.think(w));
        god(w);
        double b = now_s();
        net.poll(TICK_DT, w, idle);
        double c = now_s();
        sim.add((b - a) * 1000); netp.add((c - b) * 1000);
        if (c - last_line >= 1.0) {
            last_line = c; sec++;
            std::printf("H t=%d k=%d hp=%.0f,%.0f fl=%d sim=%.2f/%.2f net=%.2f/%.2f en=%zu it=%zu fl=%zu sh=%zu |", sec, w.floor_kills, (double)w.hero.x, (double)w.hero.y, w.floor_num, sim.avg(), sim.mx,
                        netp.avg(), netp.mx, w.enemies.size(), w.items.size(), w.floats.size(), w.shots.size());
            if (tx0.size() < net.peers.size()) tx0.resize(net.peers.size(), 0);
            for (size_t i = 0; i < net.peers.size(); i++) {
                NetPeer& p = net.peers[i];
                std::printf(" g%d %.0fKB/s q%.0fKB", p.pid, (double)(p.tx_total - tx0[i]) / 1024.0, (double)p.tx.size() / 1024.0);
                tx0[i] = p.tx_total;
            }
            std::printf(" | parts KB/s:");
            static uint64_t pb0[7] = {0, 0, 0, 0, 0, 0, 0};
            for (int k = 0; k < 7; k++) { std::printf(" %.0f", (double)(net.part_bytes[k] - pb0[k]) / 1024.0); pb0[k] = net.part_bytes[k]; }
            std::printf("\n");
            std::fflush(stdout);
            sim.reset(); netp.reset();
        }
        next += (double)TICK_DT;
        double sl = next - now_s();
        if (sl > 0) std::this_thread::sleep_for(std::chrono::duration<double>(sl));
        else if (sl < -0.5) next = now_s(); // fell far behind: do not try to catch up forever
    }
    net.close();
    return 0;
}

// The guest plays like a person: walks to the nearest monster and hits it, casts now and then, follows
// the host when nothing is around. It only sees its own copy of the world, like the real game.
Input guest_think(const World& w, int pid, uint32_t& rng) {
    auto rnd = [&]() { rng = rng * 1664525u + 1013904223u; return (float)(rng >> 8) / 16777216.0f; };
    Input in{};
    const PartyHero* me = nullptr;
    for (const PartyHero& ph : w.party) if (ph.pid == pid) me = &ph;
    if (!me) return in;
    const Enemy* best = nullptr; float bd = 14.0f;
    for (const Enemy& e : w.enemies) {
        if (e.hp <= 0) continue;
        float d = std::hypot(e.x - me->x, e.y - me->y);
        if (d < bd) { bd = d; best = &e; }
    }
    float tx = w.hero.x, ty = w.hero.y;
    if (best) { tx = best->x; ty = best->y; }
    float dx = tx - me->x, dy = ty - me->y, d = std::hypot(dx, dy);
    if (d > (best ? 1.1f : 3.0f)) { in.dx = dx / d; in.dy = dy / d; }
    if (best) { in.attack = true; in.aim_x = dx; in.aim_y = dy; }
    float r = rnd();
    if (r < 0.01f) in.spell = 1 + (int)(rnd() * 5);
    else if (r < 0.015f) in.skill = true;
    else if (r < 0.02f) in.dash = true;
    return in;
}

int run_guest(const std::string& ip, uint16_t port, const std::string& name, const std::string& cls, double seconds) {
    World w;
    NetSession net;
    net.local_name = name; net.local_cls = cls; net.local_owner = "stress-" + name;
    bool ok = false;
    for (int i = 0; i < 100 && !ok; i++) { // the host may start a moment later (containers)
        ok = net.join(ip, port);
        if (!ok) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    if (!ok) { std::fprintf(stderr, "%s: cannot reach %s:%u\n", name.c_str(), ip.c_str(), port); return 1; }
    uint32_t rng = 12345u + (uint32_t)std::hash<std::string>{}(name);
    Stat poll;
    double t0 = now_s(), last_line = t0, base_wall = -1; long base_tick = -1;
    double lag_max = 0, frame = 1.0 / 250.0; // a guest drawing at 250 FPS
    uint64_t rx0 = 0;
    int sec = 0;
    while (now_s() - t0 < seconds && net.running) {
        double a = now_s();
        Input in = guest_think(w, net.local_pid, rng);
        net.poll((float)frame, w, in);
        double b = now_s();
        poll.add((b - a) * 1000);
        if (net.snapshots_rx > 0) {
            if (base_tick < 0 || w.tick_n < base_tick) { base_tick = w.tick_n; base_wall = b; }
            double lag = (b - base_wall) * 1000.0 - (double)(w.tick_n - base_tick) * 1000.0 / 60.0;
            if (lag < 0) { base_wall = b - (double)(w.tick_n - base_tick) / 60.0; lag = 0; } // a faster packet resets the base
            lag_max = std::max(lag_max, lag);
        }
        if (b - last_line >= 1.0) {
            last_line = b; sec++;
            const PartyHero* me = nullptr;
            for (const PartyHero& ph : w.party) if (ph.pid == net.local_pid) me = &ph;
            std::printf("G %s at=%.0f,%.0f t=%d poll=%.2f/%.2f rx=%.0fKB/s lag=%.0fms en=%zu it=%zu fl=%zu snaps=%d\n", name.c_str(), me ? (double)me->x : -1.0, me ? (double)me->y : -1.0, sec, poll.avg(), poll.mx,
                        (double)(net.server.rx_total - rx0) / 1024.0, lag_max, w.enemies.size(), w.items.size(), w.floats.size(), net.snapshots_rx);
            std::fflush(stdout);
            rx0 = net.server.rx_total; poll.reset(); lag_max = 0;
        }
        double sl = frame - (now_s() - a);
        if (sl > 0) std::this_thread::sleep_for(std::chrono::duration<double>(sl));
    }
    if (!net.running) std::printf("G %s disconnected: %s\n", name.c_str(), net.error.c_str());
    net.close();
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: see the top of src/headless/net_stress.cpp\n"); return 1; }
    std::string role = argv[1];
    for (int i = 1; i < argc; i++) if (std::strcmp(argv[i], "--strong") == 0) g_strong = true;
    auto opt = [&](const char* k, const char* def) -> std::string {
        for (int i = 1; i + 1 < argc; i++) if (std::strcmp(argv[i], k) == 0) return argv[i + 1];
        return def;
    };
    if (role == "host")
        return run_host((uint16_t)std::atoi(argv[2]), std::atoi(opt("--guests", "5").c_str()), std::atof(opt("--seconds", "60").c_str()),
                        std::atoi(opt("--floor", "31").c_str()), opt("--curses", ""), (uint64_t)std::atoll(opt("--seed", "7").c_str()), opt("--mode", "ENDLESS"));
    if (role == "join" && argc >= 4)
        return run_guest(argv[2], (uint16_t)std::atoi(argv[3]), opt("--name", "G"), opt("--class", "Warrior"), std::atof(opt("--seconds", "70").c_str()));
    std::fprintf(stderr, "unknown role\n");
    return 1;
}
