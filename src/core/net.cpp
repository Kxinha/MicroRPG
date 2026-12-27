// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Authoritative LAN Multiplayer over non-blocking POSIX TCP sockets.
#include "net.h"
#include "json.h"
#include "save.h"
#include "world.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <tuple>
#include <type_traits>
#include <unordered_map>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstring>
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#else
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {
void wsa_init() {
#ifdef _WIN32
    static bool done = false;
    if (!done) { WSADATA wd; WSAStartup(MAKEWORD(2, 2), &wd); done = true; }
#endif
}

void close_sock(int fd) {
    if (fd < 0) return;
#ifdef _WIN32
    closesocket((SOCKET)fd);
#else
    ::close(fd);
#endif
}

bool sock_would_block() {
#ifdef _WIN32
    int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS;
#endif
}

void set_nonblock(int fd) {
#ifdef _WIN32
    u_long nb = 1;
    ioctlsocket((SOCKET)fd, FIONBIO, &nb);
#else
    int fl = fcntl(fd, F_GETFL, 0);
    if (fl >= 0) fcntl(fd, F_SETFL, fl | O_NONBLOCK);
#endif
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&one), sizeof(one));
}

void queue_msg(NetPeer& p, const std::string& payload) {
    uint32_t len = (uint32_t)payload.size();
    uint8_t hdr[4] = {
        (uint8_t)((len >> 24) & 0xFF),
        (uint8_t)((len >> 16) & 0xFF),
        (uint8_t)((len >> 8) & 0xFF),
        (uint8_t)(len & 0xFF),
    };
    p.tx.insert(p.tx.end(), hdr, hdr + 4);
    p.tx.insert(p.tx.end(), payload.begin(), payload.end());
    p.tx_total += 4 + payload.size();
}

bool flush_tx(NetPeer& p) {
    if (p.fd < 0 || p.tx.empty()) return true;
    while (!p.tx.empty()) {
        auto n = send(p.fd, reinterpret_cast<const char*>(p.tx.data()), (int)p.tx.size(), MSG_NOSIGNAL);
        if (n > 0) p.tx.erase(p.tx.begin(), p.tx.begin() + (ptrdiff_t)n);
        else if (n < 0 && sock_would_block()) break;
        else return false;
    }
    return true;
}

bool pump_rx(NetPeer& p) {
    if (p.fd < 0) return false;
    uint8_t buf[4096];
    for (;;) {
        auto n = recv(p.fd, reinterpret_cast<char*>(buf), (int)sizeof(buf), 0);
        if (n > 0) { p.rx.insert(p.rx.end(), buf, buf + n); p.rx_total += (uint64_t)n; }
        else if (n == 0) return false;
        else if (sock_would_block()) break;
        else return false;
    }
    return true;
}

int64_t steady_now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void send_rtt_probe(NetPeer& p, int64_t now) {
    if (p.rtt_sent_ms > 0 && now - p.rtt_sent_ms < 3000) return; // wait for in-flight probe (3s timeout)
    p.rtt_seq++;
    p.rtt_sent_ms = now;
    queue_msg(p, "RTT " + std::to_string(p.rtt_seq));
}

void handle_rtt_ack(NetPeer& p, const std::string& tail, int64_t now) {
    if (p.rtt_sent_ms <= 0) return;
    uint32_t seq = (uint32_t)std::strtoul(tail.c_str(), nullptr, 10);
    if (seq != p.rtt_seq) return;
    p.rtt_ms = (int)std::clamp<int64_t>(now - p.rtt_sent_ms, 0, 9999);
    p.rtt_sent_ms = 0;
}

bool pop_msg(NetPeer& p, std::string& out) {
    if (p.rx.size() < 4) return false;
    uint32_t len = ((uint32_t)p.rx[0] << 24) | ((uint32_t)p.rx[1] << 16) | ((uint32_t)p.rx[2] << 8) | (uint32_t)p.rx[3];
    if (len > 4u * 1024u * 1024u) { p.rx.clear(); return false; }
    if (p.rx.size() < 4u + len) return false;
    out.assign(reinterpret_cast<const char*>(p.rx.data() + 4), len);
    p.rx.erase(p.rx.begin(), p.rx.begin() + (ptrdiff_t)(4u + len));
    return true;
}

// ---------- compact binary delta sync (SYNC) & private guest sync (MY) ----------
// Sends 0 bytes for unchanged/sleeping enemies, unchanged stats/buffs/log_line, and quantizes
// coordinates (1/64 tile = 0.56 px) so 6 players at 60 Hz uses a fraction of the old 20 Hz bandwidth.
struct BinWr {
    std::string buf;
    template <class T> void pod(const T& v) {
        static_assert(std::is_trivially_copyable_v<T>);
        const char* p = reinterpret_cast<const char*>(&v);
        buf.append(p, sizeof(T));
    }
    void i8(int8_t v) { pod(v); }
    void u8(uint8_t v) { pod(v); }
    void i16(int16_t v) { pod(v); }
    void u16(uint16_t v) { pod(v); }
    void u32(uint32_t v) { pod(v); }
    void i32(int32_t v) { pod(v); }
    void f32(float v) { pod(v); }
    void str(const std::string& s) {
        uint16_t n = (uint16_t)std::min<size_t>(s.size(), 65535);
        u16(n);
        buf.append(s.data(), n);
    }
    void str8(const std::string& s) {
        uint8_t n = (uint8_t)std::min<size_t>(s.size(), 255);
        u8(n);
        buf.append(s.data(), n);
    }
};

struct BinRd {
    const char* p = nullptr;
    size_t len = 0, pos = 0;
    bool ok = true;
    template <class T> T pod() {
        static_assert(std::is_trivially_copyable_v<T>);
        T v{};
        if (pos + sizeof(T) > len) { ok = false; return v; }
        std::memcpy(&v, p + pos, sizeof(T));
        pos += sizeof(T);
        return v;
    }
    int8_t i8() { return pod<int8_t>(); }
    uint8_t u8() { return pod<uint8_t>(); }
    int16_t i16() { return pod<int16_t>(); }
    uint16_t u16() { return pod<uint16_t>(); }
    uint32_t u32() { return pod<uint32_t>(); }
    int32_t i32() { return pod<int32_t>(); }
    float f32() { return pod<float>(); }
    std::string str() {
        uint16_t n = u16();
        if (!ok || pos + n > len) { ok = false; return {}; }
        std::string s(p + pos, n);
        pos += n;
        return s;
    }
    std::string str8() {
        uint8_t n = u8();
        if (!ok || pos + n > len) { ok = false; return {}; }
        std::string s(p + pos, n);
        pos += n;
        return s;
    }
};

uint16_t qpos(float v) { return (uint16_t)std::lround(std::clamp(v, 0.0f, 1023.9f) * 64.0f); }
float uqpos(uint16_t q) { return (float)q / 64.0f; }
int8_t qdir(float v) { return (int8_t)std::lround(std::clamp(v, -1.0f, 1.0f) * 127.0f); }
float uqdir(int8_t q) { return (float)q / 127.0f; }
int16_t qvel(float v) { return (int16_t)std::lround(std::clamp(v, -500.0f, 500.0f) * 64.0f); }
float uqvel(int16_t q) { return (float)q / 64.0f; }
uint16_t qcs(float sec) { return (uint16_t)std::lround(std::clamp(sec, 0.0f, 655.0f) * 100.0f); }
float uqcs(uint16_t q) { return (float)q / 100.0f; }
uint8_t qcs8(float sec) { return (uint8_t)std::lround(std::clamp(sec, 0.0f, 2.55f) * 100.0f); }
float uqcs8(uint8_t q) { return (float)q / 100.0f; }

void fnv_mix(uint64_t& h, uint64_t v) { h ^= v; h *= 1099511628211ull; }
void fnv_str(uint64_t& h, const std::string& s) {
    fnv_mix(h, (uint64_t)s.size());
    for (unsigned char c : s) fnv_mix(h, c);
}

uint64_t hash_items_sig(const std::vector<Item>& items) {
    uint64_t h = 14695981039346656037ull ^ (uint64_t)items.size();
    for (const Item& it : items) {
        fnv_mix(h, (uint64_t)(unsigned char)it.k);
        fnv_mix(h, (uint64_t)qpos(it.x));
        fnv_mix(h, (uint64_t)qpos(it.y));
        fnv_mix(h, (uint64_t)it.v);
        fnv_mix(h, (uint64_t)it.sec | ((uint64_t)it.mim << 1));
        fnv_mix(h, (uint64_t)it.bought_mask);
        fnv_mix(h, (uint64_t)it.owner_pid | ((uint64_t)it.gift_pid << 16));
    }
    return h;
}

void write_gear_brief(BinWr& w, const Gear& g) {
    w.u8((uint8_t)std::clamp(g.slot, 0, 255));
    w.u8((uint8_t)g.lk);
    w.str8(g.kind);
    w.u8((uint8_t)std::clamp(g.tier, 0, 255));
    w.i32(g.v);
    w.u8((uint8_t)std::clamp(g.up, 0, 255));
    w.i32(g.v0);
    w.str8(g.asp); w.str8(g.set_k); w.str8(g.rs); w.str8(g.name);
}

void read_gear_brief(BinRd& r, Gear& g) {
    g.slot = (int)r.u8(); g.lk = r.u8() != 0; g.kind = r.str8();
    g.tier = (int)r.u8(); g.v = r.i32(); g.up = (int)r.u8(); g.v0 = r.i32();
    g.asp = r.str8(); g.set_k = r.str8(); g.rs = r.str8(); g.name = r.str8();
}

void write_gear_full(BinWr& w, const Gear& g) {
    write_gear_brief(w, g);
    uint16_t mm = 0;
    for (int i = 0; i < MOD_N; i++) if (g.mods[(size_t)i] != 0) mm |= (uint16_t)(1u << i);
    w.u16(mm);
    for (int i = 0; i < MOD_N; i++) if (mm & (1u << i)) w.i16((int16_t)std::clamp(g.mods[(size_t)i], -32767, 32767));
    w.u8((uint8_t)std::min<size_t>(g.so.size(), 16));
    for (size_t i = 0; i < g.so.size() && i < 16; i++) w.str8(g.so[i]);
    w.u8((uint8_t)std::min<size_t>(g.sps.size(), 8));
    for (size_t i = 0; i < g.sps.size() && i < 8; i++) w.str8(g.sps[i]);
}

void read_gear_full(BinRd& r, Gear& g) {
    g = Gear{};
    read_gear_brief(r, g);
    uint16_t mm = r.u16();
    for (int i = 0; i < MOD_N; i++) g.mods[(size_t)i] = (mm & (1u << i)) ? (int)r.i16() : 0;
    uint8_t sn = r.u8();
    if (!r.ok) return;
    g.so.resize(sn);
    for (uint8_t i = 0; i < sn; i++) g.so[i] = r.str8();
    uint8_t spn = r.u8();
    if (!r.ok) return;
    g.sps.resize(spn);
    for (uint8_t i = 0; i < spn; i++) g.sps[i] = r.str8();
}

void hash_gear_into(uint64_t& h, const Gear& g) {
    fnv_mix(h, (uint64_t)g.slot); fnv_mix(h, (uint64_t)g.tier); fnv_mix(h, (uint64_t)g.v);
    fnv_mix(h, (uint64_t)g.up); fnv_mix(h, (uint64_t)g.lk);
    fnv_str(h, g.kind); fnv_str(h, g.asp); fnv_str(h, g.set_k); fnv_str(h, g.rs); fnv_str(h, g.name);
    for (int m : g.mods) fnv_mix(h, (uint64_t)m);
    for (const std::string& s : g.so) fnv_str(h, s);
    for (const std::string& s : g.sps) fnv_str(h, s);
}

uint16_t enemy_flags(const Enemy& e) {
    return (uint16_t)((e.chase ? 1 : 0) | (e.asleep ? 2 : 0) | (e.boss ? 4 : 0) | (e.elite ? 8 : 0) |
                      (e.enr ? 16 : 0) | (e.mim ? 32 : 0) | (e.wanted ? 64 : 0) | (e.minion ? 128 : 0) |
                      (e.stk ? 256 : 0) | (e.dwk == 'h' ? 512 : 0) | (e.dwk == 'v' ? 1024 : 0));
}

uint16_t enemy_tmask(const Enemy& e) {
    return (uint16_t)((e.flash > 0.0f ? 1 : 0) | (e.stun_t > 0.0f ? 2 : 0) | (e.burn_t > 0.0f ? 4 : 0) |
                      (e.psn_t > 0.0f ? 8 : 0) | (e.slow_t > 0.0f ? 16 : 0) | (e.tele_t > 0.0f ? 32 : 0) |
                      (e.chg_t > 0.0f ? 64 : 0) | (e.fuse > 0.0f ? 128 : 0) | (e.cr_t > 0.0f ? 256 : 0));
}

EnemyNetSnap make_enemy_snap(const Enemy& e) {
    EnemyNetSnap s;
    s.x = qpos(e.x); s.y = qpos(e.y);
    s.fx = qdir(e.face_x); s.fy = qdir(e.face_y);
    s.hp = e.hp; s.shd = e.shd;
    s.flags = enemy_flags(e);
    uint64_t h = 14695981039346656037ull ^ (uint64_t)enemy_tmask(e);
    if (e.flash > 0.0f) fnv_mix(h, qcs(e.flash));
    if (e.stun_t > 0.0f) fnv_mix(h, qcs(e.stun_t));
    if (e.burn_t > 0.0f) fnv_mix(h, qcs(e.burn_t));
    if (e.psn_t > 0.0f) fnv_mix(h, qcs(e.psn_t));
    if (e.slow_t > 0.0f) fnv_mix(h, qcs(e.slow_t));
    if (e.tele_t > 0.0f) fnv_mix(h, qcs(e.tele_t));
    if (e.chg_t > 0.0f) { fnv_mix(h, qcs(e.chg_t)); fnv_mix(h, (uint8_t)qdir(e.chg_dx)); fnv_mix(h, (uint8_t)qdir(e.chg_dy)); }
    if (e.fuse > 0.0f) fnv_mix(h, qcs(e.fuse));
    if (e.cr_t > 0.0f) { fnv_mix(h, qcs(e.cr_t)); fnv_mix(h, (uint64_t)e.cr_pid); }
    s.thash = (uint32_t)(h ^ (h >> 32));
    return s;
}

uint16_t hero_buff_mask(const Hero& h) {
    return (uint16_t)((h.poison_t > 0.0f ? 1 : 0) | (h.slow_t > 0.0f ? 2 : 0) | (h.rage_t > 0.0f ? 4 : 0) |
                      (h.haste_t > 0.0f ? 8 : 0) | (h.guard_t > 0.0f ? 16 : 0) | (h.hide_t > 0.0f ? 32 : 0) |
                      (h.angel_t > 0.0f ? 64 : 0) | (h.ward_t > 0.0f ? 128 : 0) | (h.renew_t > 0.0f ? 256 : 0) |
                      (h.spirit_t > 0.0f ? 512 : 0) | (h.grace_t > 0.0f ? 1024 : 0) | (h.wind_t > 0.0f ? 2048 : 0) |
                      (h.prot_t > 0.0f ? 4096 : 0) | (h.bone_t > 0.0f || h.bone > 0 ? 8192 : 0) |
                      (h.doom_t > 0.0f ? 16384 : 0));
}

void write_hero_buffs(BinWr& b, const Hero& h) {
    uint16_t bm = hero_buff_mask(h);
    b.u16(bm);
    if (bm & 1) b.u16(qcs(h.poison_t));
    if (bm & 2) b.u16(qcs(h.slow_t));
    if (bm & 4) b.u16(qcs(h.rage_t));
    if (bm & 8) b.u16(qcs(h.haste_t));
    if (bm & 16) b.u16(qcs(h.guard_t));
    if (bm & 32) b.u16(qcs(h.hide_t));
    if (bm & 64) b.u16(qcs(h.angel_t));
    if (bm & 128) b.u16(qcs(h.ward_t));
    if (bm & 256) b.u16(qcs(h.renew_t));
    if (bm & 512) b.u16(qcs(h.spirit_t));
    if (bm & 1024) b.u16(qcs(h.grace_t));
    if (bm & 2048) b.u16(qcs(h.wind_t));
    if (bm & 4096) b.u16(qcs(h.prot_t));
    if (bm & 8192) { b.i32(h.bone); b.u16(qcs(h.bone_t)); }
    if (bm & 16384) b.u16(qcs(h.doom_t));
}

void read_hero_buffs(BinRd& r, Hero& h) {
    uint16_t bm = r.u16();
    h.poison_t = (bm & 1) ? uqcs(r.u16()) : 0.0f;
    h.slow_t   = (bm & 2) ? uqcs(r.u16()) : 0.0f;
    h.rage_t   = (bm & 4) ? uqcs(r.u16()) : 0.0f;
    h.haste_t  = (bm & 8) ? uqcs(r.u16()) : 0.0f;
    h.guard_t  = (bm & 16) ? uqcs(r.u16()) : 0.0f;
    h.hide_t   = (bm & 32) ? uqcs(r.u16()) : 0.0f;
    h.angel_t  = (bm & 64) ? uqcs(r.u16()) : 0.0f;
    h.ward_t   = (bm & 128) ? uqcs(r.u16()) : 0.0f;
    h.renew_t  = (bm & 256) ? uqcs(r.u16()) : 0.0f;
    h.spirit_t = (bm & 512) ? uqcs(r.u16()) : 0.0f;
    h.grace_t  = (bm & 1024) ? uqcs(r.u16()) : 0.0f;
    h.wind_t   = (bm & 2048) ? uqcs(r.u16()) : 0.0f;
    h.prot_t   = (bm & 4096) ? uqcs(r.u16()) : 0.0f;
    if (bm & 8192) { h.bone = r.i32(); h.bone_t = uqcs(r.u16()); } else { h.bone = 0; h.bone_t = 0.0f; }
    h.doom_t   = (bm & 16384) ? uqcs(r.u16()) : 0.0f;
}

uint64_t hash_hero_buffs(const Hero& h) {
    uint64_t v = 14695981039346656037ull ^ (uint64_t)hero_buff_mask(h);
    fnv_mix(v, qcs(h.poison_t)); fnv_mix(v, qcs(h.slow_t)); fnv_mix(v, qcs(h.rage_t));
    fnv_mix(v, qcs(h.haste_t)); fnv_mix(v, qcs(h.guard_t)); fnv_mix(v, qcs(h.hide_t));
    fnv_mix(v, qcs(h.angel_t)); fnv_mix(v, qcs(h.ward_t)); fnv_mix(v, qcs(h.renew_t));
    fnv_mix(v, qcs(h.spirit_t)); fnv_mix(v, qcs(h.grace_t)); fnv_mix(v, qcs(h.wind_t));
    fnv_mix(v, qcs(h.prot_t)); fnv_mix(v, (uint64_t)h.bone); fnv_mix(v, qcs(h.bone_t));
    fnv_mix(v, qcs(h.doom_t));
    return v;
}

void reset_sync_baseline(NetSession& ns, const World& w) {
    ns.last_sync_floor = w.floor_num;
    ns.last_sync_seed = w.map_seed;
    ns.last_sync_tick = w.tick_n;
    ns.last_sync_tiles = w.map.t;
    ns.last_sync_map_rev = w.map.rev;
    ns.last_floor_kills = w.floor_kills;
    ns.last_need_kills = w.need_kills;
    ns.last_fx_seq = w.fx_seq;
    ns.last_float_seq = w.fx_seq;
    ns.last_void_t = w.void_t;
    ns.last_won = w.won;
    ns.last_log_line = w.log_line;
    ns.last_hero_stats_h = 0;
    ns.last_hero_mp_h = 0;
    ns.last_hero_cd_h = 0;
    ns.last_hero_buff_h = 0;
    ns.last_rules_h = 0;
    ns.last_party_stats_h.clear();
    ns.last_party_gear_h.clear();
    ns.last_sync_eids.clear();
    ns.last_sync_eids.reserve(w.enemies.size());
    ns.last_enemies.clear();
    ns.last_enemies.reserve(w.enemies.size() * 2 + 16);
    for (const Enemy& e : w.enemies) {
        ns.last_sync_eids.push_back(e.id);
        ns.last_enemies[e.id] = make_enemy_snap(e);
    }
    std::sort(ns.last_sync_eids.begin(), ns.last_sync_eids.end());
    ns.last_sync_items_sig = hash_items_sig(w.items);
}

std::string build_sync_delta(NetSession& ns, const World& w) {
    BinWr b;
    b.buf.reserve(512);
    b.buf.append("SYNC ", 5);
    size_t part_at = 0;

    // 1. World scalars (bitmask: 0 bytes for unchanged fields)
    b.i32((int32_t)w.tick_n);
    b.f32(w.time_s);
    uint64_t rules_h = 14695981039346656037ull ^ (uint64_t)w.curses.size();
    for (const std::string& ck : w.curses) fnv_str(rules_h, ck);
    fnv_mix(rules_h, (uint64_t)w.hell_wish);
    fnv_mix(rules_h, (uint64_t)w.void_wish);
    fnv_str(rules_h, w.pact);
    fnv_mix(rules_h, (uint64_t)w.last_sanctuary);
    fnv_mix(rules_h, (uint64_t)(w.curse_vote.active ? 1 : 0));
    if (w.curse_vote.active) {
        fnv_str(rules_h, w.curse_vote.key);
        fnv_mix(rules_h, (uint64_t)w.curse_vote.by_pid);
        fnv_str(rules_h, w.curse_vote.by_name);
        fnv_mix(rules_h, (uint64_t)qcs(w.curse_vote.end_t));
        fnv_mix(rules_h, (uint64_t)w.curse_vote.yes_pids.size());
        for (int p : w.curse_vote.yes_pids) fnv_mix(rules_h, (uint64_t)p);
        fnv_mix(rules_h, (uint64_t)w.curse_vote.no_pids.size());
        for (int p : w.curse_vote.no_pids) fnv_mix(rules_h, (uint64_t)p);
    }
    fnv_str(rules_h, w.vote_out.key);
    fnv_mix(rules_h, (uint64_t)(w.vote_out.ok ? 1 : 0));
    fnv_mix(rules_h, (uint64_t)w.vote_out.yes);
    fnv_mix(rules_h, (uint64_t)w.vote_out.no);
    fnv_mix(rules_h, (uint64_t)std::lround((double)w.vote_out.t * 10.0));

    uint8_t wmask = 0;
    if (w.floor_kills != ns.last_floor_kills || w.need_kills != ns.last_need_kills) wmask |= 1;
    if (w.fx_seq != ns.last_fx_seq || w.won != ns.last_won || std::fabs(w.void_t - ns.last_void_t) > 0.05f) wmask |= 2;
    if (w.log_line != ns.last_log_line) wmask |= 4;
    if (w.reaper.active) wmask |= 8;
    if (w.trial.present) wmask |= 16;
    if (!w.bounty.k.empty()) wmask |= 32;
    if (!w.event.k.empty()) wmask |= 64;
    if (rules_h != ns.last_rules_h) { wmask |= 128; ns.last_rules_h = rules_h; }
    b.u8(wmask);
    if (wmask & 1) {
        b.i32(w.floor_kills); b.i32(w.need_kills);
        ns.last_floor_kills = w.floor_kills; ns.last_need_kills = w.need_kills;
    }
    if (wmask & 2) {
        b.f32(w.void_t); b.u32(w.fx_seq); b.u8((uint8_t)w.won);
        ns.last_void_t = w.void_t; ns.last_fx_seq = w.fx_seq; ns.last_won = w.won;
    }
    if (wmask & 4) { b.str(w.log_line); ns.last_log_line = w.log_line; }
    if (wmask & 8) { b.u8((uint8_t)(w.reaper.active | (w.reaper.on << 1))); b.u16(qcs(w.reaper.left)); b.u16(qpos(w.reaper.x)); b.u16(qpos(w.reaper.y)); }
    if (wmask & 16) { b.u16(qcs(w.trial.chg)); b.u8((uint8_t)w.trial.wave); b.i32(w.trial.left); }
    if (wmask & 32) { b.i32(w.bounty.have); b.u8((uint8_t)(w.bounty.done | (w.bounty.fail << 1))); }
    if (wmask & 64) {
        b.u16(qcs(w.event.t)); b.u8((uint8_t)w.event.wave); b.i32(w.event.left); b.u8((uint8_t)w.event.done);
        b.u32(w.event.offer_mask);
    }
    if (wmask & 128) {
        b.u8((uint8_t)std::min<size_t>(w.curses.size(), 255));
        for (size_t i = 0; i < w.curses.size() && i < 255; i++) b.str8(w.curses[i]);
        b.i16((int16_t)std::clamp(w.hell_wish, 0, 32767));
        b.i16((int16_t)std::clamp(w.void_wish, 0, 32767));
        b.str8(w.pact);
        b.i32(w.last_sanctuary);
        uint8_t vflags = (uint8_t)((w.curse_vote.active ? 1 : 0) | (!w.vote_out.key.empty() ? 2 : 0));
        b.u8(vflags);
        if (vflags & 1) {
            b.str8(w.curse_vote.key);
            b.u8((uint8_t)std::clamp(w.curse_vote.by_pid, 1, 255));
            b.str8(w.curse_vote.by_name);
            b.f32(w.curse_vote.end_t);
            b.u8((uint8_t)std::min<size_t>(w.curse_vote.yes_pids.size(), 32));
            for (size_t i = 0; i < w.curse_vote.yes_pids.size() && i < 32; i++) b.u8((uint8_t)std::clamp(w.curse_vote.yes_pids[i], 1, 255));
            b.u8((uint8_t)std::min<size_t>(w.curse_vote.no_pids.size(), 32));
            for (size_t i = 0; i < w.curse_vote.no_pids.size() && i < 32; i++) b.u8((uint8_t)std::clamp(w.curse_vote.no_pids[i], 1, 255));
        }
        if (vflags & 2) {
            b.str8(w.vote_out.key);
            b.u8((uint8_t)(w.vote_out.ok ? 1 : 0));
            b.u8((uint8_t)std::clamp(w.vote_out.yes, 0, 255));
            b.u8((uint8_t)std::clamp(w.vote_out.no, 0, 255));
            b.f32(w.vote_out.t);
        }
    }

    // 2. Host hero live state (quantized + bitmasked deltas)
    const Hero& h = w.hero;
    b.u16(qpos(h.x)); b.u16(qpos(h.y)); b.i8(qdir(h.fx)); b.i8(qdir(h.fy));
    b.u8((uint8_t)(h.alive | (h.has_pet << 1) | (h.winded << 2)));

    const WeaponDef* hwd = weapon_def(w.weapon_type());
    int h_disp_atk = std::max(1, (int)std::lround((float)h.atk * (hwd ? hwd->mult : 1.0f) * w.dual_main_mult() +
                                                  (float)w.gear_stat("atk") + (float)(h.m_atk - 1)));
    int h_disp_def = h.def + w.gear_stat("def") + h.m_def - 1;

    uint64_t hs_h = 14695981039346656037ull;
    fnv_mix(hs_h, (uint64_t)h.hp); fnv_mix(hs_h, (uint64_t)h.max_hp); fnv_mix(hs_h, (uint64_t)h.atk);
    fnv_mix(hs_h, (uint64_t)h.def); fnv_mix(hs_h, (uint64_t)h_disp_atk); fnv_mix(hs_h, (uint64_t)h_disp_def);
    fnv_mix(hs_h, (uint64_t)h.lv); fnv_mix(hs_h, (uint64_t)h.xp);
    fnv_mix(hs_h, (uint64_t)h.gold); fnv_mix(hs_h, (uint64_t)h.kills); fnv_mix(hs_h, (uint64_t)h.pot);
    fnv_mix(hs_h, (uint64_t)h.ult); fnv_mix(hs_h, (uint64_t)h.combo);

    uint64_t hm_h = 14695981039346656037ull;
    fnv_mix(hm_h, (uint64_t)(int)(h.mp * 10.0f)); fnv_mix(hm_h, (uint64_t)(int)(h.max_mp * 10.0f));
    fnv_mix(hm_h, (uint64_t)(int)(h.sta * 10.0f));

    uint64_t hc_h = 14695981039346656037ull;
    fnv_mix(hc_h, qcs(h.flash)); fnv_mix(hc_h, qcs(h.cd)); fnv_mix(hc_h, qcs(h.invuln));
    fnv_mix(hc_h, qcs(h.dash_t)); fnv_mix(hc_h, qcs(h.skill_cd));
    for (float sc : h.sp_cd) fnv_mix(hc_h, qcs(sc));

    uint64_t hb_h = hash_hero_buffs(h);

    uint8_t hmask = 0;
    if (hs_h != ns.last_hero_stats_h) { hmask |= 1; ns.last_hero_stats_h = hs_h; }
    if (hm_h != ns.last_hero_mp_h)    { hmask |= 2; ns.last_hero_mp_h = hm_h; }
    if (hc_h != ns.last_hero_cd_h)    { hmask |= 4; ns.last_hero_cd_h = hc_h; }
    if (hb_h != ns.last_hero_buff_h)  { hmask |= 8; ns.last_hero_buff_h = hb_h; }
    if (h.has_pet) hmask |= 16;
    if (!h.pyl.empty()) hmask |= 32;
    if (!h.alive && h.rev_t > 0.0f) hmask |= 64;
    b.u8(hmask);
    if (hmask & 1) {
        b.i32(h.hp); b.i32(h.max_hp); b.i32(h.atk); b.i32(h.def); b.i32(h_disp_atk); b.i32(h_disp_def);
        b.i32(h.lv); b.i32(h.xp); b.i32(h.gold); b.i32(h.kills); b.i32(h.pot);
        b.u8((uint8_t)std::clamp(h.ult, 0, 100)); b.u8((uint8_t)std::clamp(h.combo, 0, 255)); b.u16(qcs(h.combo_t));
    }
    if (hmask & 2) { b.f32(h.mp); b.f32(h.max_mp); b.u16((uint16_t)std::clamp((int)(h.sta * 10.0f), 0, 65535)); }
    if (hmask & 4) {
        b.u16(qcs(h.flash)); b.u16(qcs(h.cd)); b.u16(qcs(h.invuln)); b.u16(qcs(h.dash_t)); b.u16(qcs(h.skill_cd));
        for (float sc : h.sp_cd) b.u16(qcs(sc));
    }
    if (hmask & 8) write_hero_buffs(b, h);
    if (hmask & 16) { b.u16(qpos(h.pet_x)); b.u16(qpos(h.pet_y)); }
    if (hmask & 32) { b.str8(h.pyl); b.u16(qcs(h.pyl_t)); }
    if (hmask & 64) b.u16(qcs(h.rev_t));

    // 3. Party heroes (compact; name/cls sent only when newly seen; stats/gear only when changed)
    b.u8((uint8_t)std::min<size_t>(w.party.size(), 255));
    for (size_t i = 0; i < w.party.size() && i < 255; i++) {
        const PartyHero& ph = w.party[i];
        bool is_new = ns.last_party_stats_h.find(ph.pid) == ns.last_party_stats_h.end();
        uint64_t ps = 14695981039346656037ull;
        fnv_mix(ps, (uint64_t)ph.hp); fnv_mix(ps, (uint64_t)ph.max_hp); fnv_mix(ps, (uint64_t)ph.atk);
        fnv_mix(ps, (uint64_t)ph.def); fnv_mix(ps, (uint64_t)ph.disp_atk); fnv_mix(ps, (uint64_t)ph.disp_def);
        fnv_mix(ps, (uint64_t)ph.lv); fnv_mix(ps, (uint64_t)ph.pot);
        fnv_mix(ps, (uint64_t)ph.gold); fnv_mix(ps, (uint64_t)qpos(ph.spd)); fnv_mix(ps, (uint64_t)ph.ping_ms);
        uint64_t pg = 14695981039346656037ull;
        for (int sl : {WEAPON, ARMOR, HEAD, OFF}) {
            fnv_str(pg, ph.gear[(size_t)sl].kind);
            fnv_mix(pg, (uint64_t)ph.gear[(size_t)sl].tier);
        }
        uint8_t pm = (uint8_t)(ph.alive ? 1 : 0);
        if (is_new) pm |= 2;
        if (is_new || ns.last_party_stats_h[ph.pid] != ps) { pm |= 4; ns.last_party_stats_h[ph.pid] = ps; }
        if (ph.flash > 0.0f || ph.cd > 0.0f || ph.invuln > 0.0f) pm |= 8;
        if (is_new || ns.last_party_gear_h[ph.pid] != pg) { pm |= 16; ns.last_party_gear_h[ph.pid] = pg; }
        if (!ph.alive && ph.rev_t > 0.0f) pm |= 32;
        if (ph.full_init && ph.full.has_pet) pm |= 64;
        b.u8((uint8_t)ph.pid);
        b.u8(pm);
        b.u16(qpos(ph.x)); b.u16(qpos(ph.y)); b.i8(qdir(ph.fx)); b.i8(qdir(ph.fy));
        if (pm & 2) { b.str8(ph.name); b.str8(ph.cls); }
        if (pm & 4) {
            b.i32(ph.hp); b.i32(ph.max_hp); b.i32(ph.atk); b.i32(ph.def); b.i32(ph.disp_atk); b.i32(ph.disp_def);
            b.i32(ph.lv); b.i32(ph.pot); b.i32(ph.gold); b.u16(qpos(ph.spd));
            b.i16((int16_t)std::clamp(ph.ping_ms, -1, 30000));
        }
        if (pm & 8) { b.u16(qcs(ph.flash)); b.u16(qcs(ph.cd)); b.u16(qcs(ph.invuln)); }
        if (pm & 16) {
            for (int sl : {WEAPON, ARMOR, HEAD, OFF}) {
                b.str8(ph.gear[(size_t)sl].kind);
                b.u8((uint8_t)std::clamp(ph.gear[(size_t)sl].tier, 0, 255));
            }
        }
        if (pm & 32) b.u16(qcs(ph.rev_t));
        if (pm & 64) { b.u16(qpos(ph.full.pet_x)); b.u16(qpos(ph.full.pet_y)); }
    }

    // 4. Pings
    b.u8((uint8_t)std::min<size_t>(w.pings.size(), 255));
    for (size_t i = 0; i < w.pings.size() && i < 255; i++) {
        const Ping& g = w.pings[i];
        b.u16(qpos(g.x)); b.u16(qpos(g.y)); b.u16(qcs(g.t)); b.str8(g.k); b.u8((uint8_t)g.pid); b.u32(g.n); b.str8(g.nm);
    }

    // 5. Runes
    b.u8((uint8_t)std::min<size_t>(w.runes.size(), 255));
    for (size_t i = 0; i < w.runes.size() && i < 255; i++) {
        const Rune& ru = w.runes[i];
        b.u16(qpos(ru.x)); b.u16(qpos(ru.y)); b.u8((uint8_t)ru.st); b.u16(qcs(ru.chg));
    }

    ns.part_bytes[0] += b.buf.size() - part_at; part_at = b.buf.size();
    // 6. Shots, slashes, zones, grounds, minions (quantized compact binary)
    b.u16((uint16_t)std::min<size_t>(w.shots.size(), 512));
    for (size_t i = 0; i < w.shots.size() && i < 512; i++) {
        const Shot& s = w.shots[i];
        b.u16(qpos(s.x)); b.u16(qpos(s.y)); b.i16(qvel(s.vx)); b.i16(qvel(s.vy));
        b.u16(qcs(s.t)); b.u32(s.seq); b.u8((uint8_t)s.look); b.u8((uint8_t)s.el);
        b.u8((uint8_t)(s.from_hero | (s.crit << 1)));
    }
    ns.part_bytes[1] += b.buf.size() - part_at; part_at = b.buf.size();
    b.u8((uint8_t)std::min<size_t>(w.slashes.size(), 255));
    for (size_t i = 0; i < w.slashes.size() && i < 255; i++) {
        const Slash& sl = w.slashes[i];
        b.u16(qpos(sl.x)); b.u16(qpos(sl.y)); b.u16(qpos(sl.rad)); b.u8(qcs8(sl.t));
        b.u16(qpos(sl.ox)); b.u16(qpos(sl.oy)); b.u16(qpos(sl.bx)); b.u16(qpos(sl.by));
        b.u8((uint8_t)std::clamp(sl.n, 0, 255)); b.u32(sl.seq); b.u8((uint8_t)sl.swing); b.u8((uint8_t)sl.fx);
        b.u8((uint8_t)(sl.crit | (sl.mine << 1) | (sl.bolt << 2)));
    }
    b.u8((uint8_t)std::min<size_t>(w.zones.size(), 255));
    for (size_t i = 0; i < w.zones.size() && i < 255; i++) {
        const Zone& z = w.zones[i];
        b.u16(qpos(z.x)); b.u16(qpos(z.y)); b.u16(qpos(z.rad)); b.u16(qcs(z.t)); b.u16(qcs(z.max));
        b.u8((uint8_t)(z.slow | (z.soak << 1)));
    }
    b.u8((uint8_t)std::min<size_t>(w.grounds.size(), 255));
    for (size_t i = 0; i < w.grounds.size() && i < 255; i++) {
        const Ground& g = w.grounds[i];
        b.u8((uint8_t)g.kind); b.u16(qpos(g.x)); b.u16(qpos(g.y)); b.u16(qcs(g.t)); b.u16(qcs(g.life)); b.u16(qpos(g.r));
    }
    b.u8((uint8_t)std::min<size_t>(w.minions.size(), 255));
    for (size_t i = 0; i < w.minions.size() && i < 255; i++) {
        const Minion& m = w.minions[i];
        b.str8(m.mk); b.u16(qpos(m.x)); b.u16(qpos(m.y)); b.u16(qcs(m.t)); b.u16(qcs(m.life)); b.u8(qcs8(m.hit_t));
        b.i32(m.hp); b.i32(m.mhp); b.u16(qpos(m.r)); b.u8((uint8_t)(m.army | (m.merc << 1) | (m.fade << 2)));
    }

    ns.part_bytes[2] += b.buf.size() - part_at; part_at = b.buf.size();
    // 6b. Newly spawned damage/status floats (only seq > last_float_seq, capped at 24/tick)
    std::vector<const Float*> new_fl;
    uint32_t hi_fl = ns.last_float_seq;
    for (const Float& f : w.floats) {
        if (f.seq > ns.last_float_seq && new_fl.size() < 24) {
            new_fl.push_back(&f);
            if (f.seq > hi_fl) hi_fl = f.seq;
        }
    }
    ns.last_float_seq = hi_fl;
    b.u8((uint8_t)new_fl.size());
    for (const Float* f : new_fl) {
        b.u16(qpos(f->x)); b.u16(qpos(f->y)); b.u8((uint8_t)f->kind); b.u32(f->seq); b.str8(f->text);
    }

    ns.part_bytes[3] += b.buf.size() - part_at; part_at = b.buf.size();
    // 7. Map tile deltas (only when doors open, braziers light, shrines used)
    std::vector<std::tuple<uint16_t, uint16_t, uint8_t>> tdiffs;
    if (ns.last_sync_floor == w.floor_num && ns.last_sync_seed == w.map_seed &&
        ns.last_sync_tiles.size() == w.map.t.size()) {
        if (ns.last_sync_map_rev != w.map.rev) {
            for (size_t idx = 0; idx < w.map.t.size(); idx++) {
                if (w.map.t[idx] != ns.last_sync_tiles[idx]) {
                    tdiffs.emplace_back((uint16_t)(idx % (size_t)w.map.w), (uint16_t)(idx / (size_t)w.map.w), (uint8_t)w.map.t[idx]);
                    ns.last_sync_tiles[idx] = w.map.t[idx];
                }
            }
            ns.last_sync_map_rev = w.map.rev;
        }
    } else {
        ns.last_sync_tiles = w.map.t;
        ns.last_sync_map_rev = w.map.rev;
    }
    b.u16((uint16_t)std::min<size_t>(tdiffs.size(), 65535));
    for (size_t i = 0; i < tdiffs.size() && i < 65535; i++) {
        b.u16(std::get<0>(tdiffs[i])); b.u16(std::get<1>(tdiffs[i])); b.u8(std::get<2>(tdiffs[i]));
    }

    ns.part_bytes[4] += b.buf.size() - part_at; part_at = b.buf.size();
    // 8. Items (only transmitted when the item list changed)
    uint64_t isig = hash_items_sig(w.items);
    if (isig != ns.last_sync_items_sig) {
        ns.last_sync_items_sig = isig;
        b.u8(1);
        b.u16((uint16_t)std::min<size_t>(w.items.size(), 65535));
        for (size_t i = 0; i < w.items.size() && i < 65535; i++) {
            const Item& it = w.items[i];
            uint8_t itf = (uint8_t)((it.sec ? 1 : 0) | (it.mim ? 2 : 0) | (it.bought_mask != 0 ? 4 : 0) |
                                    (it.owner_pid > 0 ? 8 : 0) | (it.gift_pid > 0 ? 16 : 0));
            b.u8((uint8_t)it.k); b.u16(qpos(it.x)); b.u16(qpos(it.y)); b.i32(it.v);
            b.u8(itf); b.str8(it.mk);
            if (itf & 4) b.u32(it.bought_mask);
            if (itf & 8) b.u8((uint8_t)std::clamp(it.owner_pid, 0, 255));
            if (itf & 16) b.u8((uint8_t)std::clamp(it.gift_pid, 0, 255));
            if (it.k == 'G' || it.k == 'M') write_gear_brief(b, it.gear);
        }
    } else {
        b.u8(0);
    }

    ns.part_bytes[5] += b.buf.size() - part_at; part_at = b.buf.size();
    // 9. True per-enemy delta sync: 0 bytes for sleeping or unchanged enemies!
    std::vector<int> cur_eids;
    cur_eids.reserve(w.enemies.size());
    for (const Enemy& e : w.enemies) cur_eids.push_back(e.id);
    std::sort(cur_eids.begin(), cur_eids.end());

    std::vector<int> prev_eids;
    std::vector<int> removed;
    if (ns.last_sync_floor == w.floor_num && ns.last_sync_seed == w.map_seed) {
        prev_eids = ns.last_sync_eids;
        size_t a = 0, c = 0;
        while (a < prev_eids.size() && c < cur_eids.size()) {
            if (prev_eids[a] < cur_eids[c]) { removed.push_back(prev_eids[a]); a++; }
            else if (prev_eids[a] > cur_eids[c]) { c++; }
            else { a++; c++; }
        }
        while (a < prev_eids.size()) removed.push_back(prev_eids[a++]);
    }
    for (int rid : removed) ns.last_enemies.erase(rid);
    ns.last_sync_eids = std::move(cur_eids);
    ns.last_sync_floor = w.floor_num;
    ns.last_sync_seed = w.map_seed;
    ns.last_sync_tick = w.tick_n;

    b.u16((uint16_t)std::min<size_t>(removed.size(), 65535));
    for (size_t i = 0; i < removed.size() && i < 65535; i++) b.i32(removed[i]);

    constexpr float INTEREST_R2 = 26.0f * 26.0f;
    auto near_any_hero = [&](float x, float y) -> bool {
        float dx = x - w.hero.x, dy = y - w.hero.y;
        if (dx * dx + dy * dy <= INTEREST_R2) return true;
        for (const PartyHero& ph : w.party) {
            dx = x - ph.x; dy = y - ph.y;
            if (dx * dx + dy * dy <= INTEREST_R2) return true;
        }
        return false;
    };

    struct DirtyE { const Enemy* e; uint8_t mask; EnemyNetSnap snap; };
    std::vector<DirtyE> dirty;
    dirty.reserve(64);
    for (const Enemy& e : w.enemies) {
        bool is_new = !std::binary_search(prev_eids.begin(), prev_eids.end(), e.id);
        if (!is_new && !e.boss && e.nem <= 0 && !e.wanted && !near_any_hero(e.x, e.y)) continue;
        EnemyNetSnap cur = make_enemy_snap(e);
        auto it = ns.last_enemies.find(e.id);
        uint8_t em = 0;
        if (is_new || it == ns.last_enemies.end()) {
            em = 1 | 2 | 4 | (cur.shd > 0 ? 8 : 0) | 16 | (enemy_tmask(e) ? 32 : 0);
        } else {
            const EnemyNetSnap& old = it->second;
            if (cur.x != old.x || cur.y != old.y || cur.fx != old.fx || cur.fy != old.fy) em |= 2;
            if (cur.hp != old.hp) em |= 4;
            if (cur.shd != old.shd) em |= 8;
            if (cur.flags != old.flags) em |= 16;
            if (cur.thash != old.thash) em |= 32;
        }
        if (em != 0) {
            ns.last_enemies[e.id] = cur;
            dirty.push_back({&e, em, cur});
        }
    }
    b.u16((uint16_t)std::min<size_t>(dirty.size(), 65535));
    for (size_t i = 0; i < dirty.size() && i < 65535; i++) {
        const Enemy& e = *dirty[i].e;
        uint8_t em = dirty[i].mask;
        const EnemyNetSnap& sn = dirty[i].snap;
        b.i32(e.id);
        b.u8(em);
        if (em & 1) {
            b.u8((uint8_t)e.k); b.u8((uint8_t)e.ai);
            b.i32(e.max_hp); b.i16((int16_t)e.boss_kind); b.i16((int16_t)e.rk); b.i16((int16_t)e.nem);
            b.str8(e.name); b.str8(e.affix); b.str8(e.affix2);
        }
        if (em & 2) { b.u16(sn.x); b.u16(sn.y); b.i8(sn.fx); b.i8(sn.fy); }
        if (em & 4) b.i32(sn.hp);
        if (em & 8) b.i32(sn.shd);
        if (em & 16) b.u16(sn.flags);
        if (em & 32) {
            uint16_t tm = enemy_tmask(e);
            b.u16(tm);
            if (tm & 1) b.u16(qcs(e.flash));
            if (tm & 2) b.u16(qcs(e.stun_t));
            if (tm & 4) b.u16(qcs(e.burn_t));
            if (tm & 8) b.u16(qcs(e.psn_t));
            if (tm & 16) b.u16(qcs(e.slow_t));
            if (tm & 32) b.u16(qcs(e.tele_t));
            if (tm & 64) { b.u16(qcs(e.chg_t)); b.i8(qdir(e.chg_dx)); b.i8(qdir(e.chg_dy)); }
            if (tm & 128) b.u16(qcs(e.fuse));
            if (tm & 256) { b.u16(qcs(e.cr_t)); b.u8((uint8_t)std::clamp(e.cr_pid, 1, 255)); }
        }
    }
    ns.part_bytes[6] += b.buf.size() - part_at;
    return b.buf;
}

bool apply_sync_delta(World& w, const char* data, size_t len) {
    BinRd r{data, len, 0, true};
    w.tick_n = r.i32();
    w.time_s = r.f32();
    uint8_t wmask = r.u8();
    if (!r.ok) return false;
    if (wmask & 1) { w.floor_kills = r.i32(); w.need_kills = r.i32(); }
    if (wmask & 2) { w.void_t = r.f32(); w.fx_seq = r.u32(); w.won = r.u8() != 0; }
    if (wmask & 4) w.log_line = r.str();
    if (wmask & 8) {
        uint8_t rpf = r.u8();
        w.reaper.active = (rpf & 1) != 0; w.reaper.on = (rpf & 2) != 0;
        w.reaper.left = uqcs(r.u16()); w.reaper.x = uqpos(r.u16()); w.reaper.y = uqpos(r.u16());
    } else { w.reaper.active = false; w.reaper.on = false; }
    if (wmask & 16) { w.trial.present = true; w.trial.chg = uqcs(r.u16()); w.trial.wave = (int)r.u8(); w.trial.left = r.i32(); }
    else { w.trial.present = false; }
    if (wmask & 32) { w.bounty.have = r.i32(); uint8_t bnf = r.u8(); w.bounty.done = (bnf & 1) != 0; w.bounty.fail = (bnf & 2) != 0; }
    if (wmask & 64) {
        w.event.t = uqcs(r.u16()); w.event.wave = (int)r.u8(); w.event.left = r.i32(); w.event.done = r.u8() != 0;
        w.event.offer_mask = r.u32();
    }
    if (wmask & 128) {
        uint8_t cn = r.u8();
        if (!r.ok) return false;
        w.curses.resize(cn);
        for (uint8_t i = 0; i < cn; i++) w.curses[i] = r.str8();
        w.hell_wish = (int)r.i16();
        w.void_wish = (int)r.i16();
        w.pact = r.str8();
        w.last_sanctuary = r.i32();
        uint8_t vflags = r.u8();
        if (!r.ok) return false;
        if (vflags & 1) {
            w.curse_vote.active = true;
            w.curse_vote.key = r.str8();
            w.curse_vote.by_pid = (int)r.u8();
            w.curse_vote.by_name = r.str8();
            w.curse_vote.end_t = r.f32();
            uint8_t yn = r.u8();
            if (!r.ok) return false;
            w.curse_vote.yes_pids.resize(yn);
            for (uint8_t i = 0; i < yn; i++) w.curse_vote.yes_pids[i] = (int)r.u8();
            uint8_t nn = r.u8();
            if (!r.ok) return false;
            w.curse_vote.no_pids.resize(nn);
            for (uint8_t i = 0; i < nn; i++) w.curse_vote.no_pids[i] = (int)r.u8();
            w.curse_vote.yes = (int)w.curse_vote.yes_pids.size();
            w.curse_vote.no = (int)w.curse_vote.no_pids.size();
            w.curse_vote.left = std::max(0.0f, w.curse_vote.end_t - w.time_s);
        } else {
            w.curse_vote = CurseVote{};
        }
        if (vflags & 2) {
            w.vote_out.key = r.str8();
            w.vote_out.ok = r.u8() != 0;
            w.vote_out.yes = (int)r.u8();
            w.vote_out.no = (int)r.u8();
            w.vote_out.t = r.f32();
        } else {
            w.vote_out = VoteOut{};
        }
    }

    Hero& h = w.hero;
    h.x = uqpos(r.u16()); h.y = uqpos(r.u16()); h.fx = uqdir(r.i8()); h.fy = uqdir(r.i8());
    uint8_t hf = r.u8();
    h.alive = (hf & 1) != 0; h.has_pet = (hf & 2) != 0; h.winded = (hf & 4) != 0;
    uint8_t hmask = r.u8();
    if (!r.ok) return false;
    if (hmask & 1) {
        h.hp = r.i32(); h.max_hp = r.i32(); h.atk = r.i32(); h.def = r.i32();
        h.disp_atk = r.i32(); h.disp_def = r.i32();
        h.lv = r.i32(); h.xp = r.i32(); h.gold = r.i32(); h.kills = r.i32(); h.pot = r.i32();
        h.ult = (int)r.u8(); h.combo = (int)r.u8(); h.combo_t = uqcs(r.u16());
    }
    if (hmask & 2) { h.mp = r.f32(); h.max_mp = r.f32(); h.sta = (float)r.u16() * 0.1f; }
    if (hmask & 4) {
        h.flash = uqcs(r.u16()); h.cd = uqcs(r.u16()); h.invuln = uqcs(r.u16());
        h.dash_t = uqcs(r.u16()); h.skill_cd = uqcs(r.u16());
        for (float& sc : h.sp_cd) sc = uqcs(r.u16());
    }
    if (hmask & 8) read_hero_buffs(r, h);
    if (hmask & 16) { h.pet_x = uqpos(r.u16()); h.pet_y = uqpos(r.u16()); }
    if (hmask & 32) { h.pyl = r.str8(); h.pyl_t = uqcs(r.u16()); } else { h.pyl.clear(); h.pyl_t = 0.0f; }
    h.rev_t = (hmask & 64) ? uqcs(r.u16()) : 0.0f;

    // Party heroes (preserve existing full Hero state & metadata per pid!)
    uint8_t pn = r.u8();
    if (!r.ok) return false;
    std::unordered_map<int, PartyHero> prev_party;
    for (PartyHero& old : w.party) prev_party[old.pid] = std::move(old);
    w.party.clear();
    w.party.resize(pn);
    for (uint8_t i = 0; i < pn; i++) {
        int pid = (int)r.u8();
        uint8_t pm = r.u8();
        PartyHero& ph = w.party[i];
        auto it = prev_party.find(pid);
        if (it != prev_party.end()) ph = std::move(it->second);
        ph.pid = pid;
        ph.alive = (pm & 1) != 0;
        ph.x = uqpos(r.u16()); ph.y = uqpos(r.u16()); ph.fx = uqdir(r.i8()); ph.fy = uqdir(r.i8());
        if (pm & 2) { ph.name = r.str8(); ph.cls = r.str8(); }
        if (pm & 4) {
            ph.hp = r.i32(); ph.max_hp = r.i32(); ph.atk = r.i32(); ph.def = r.i32();
            ph.disp_atk = r.i32(); ph.disp_def = r.i32();
            ph.lv = r.i32(); ph.pot = r.i32(); ph.gold = r.i32(); ph.spd = uqpos(r.u16());
            ph.ping_ms = (int)r.i16();
        }
        if (pm & 8) { ph.flash = uqcs(r.u16()); ph.cd = uqcs(r.u16()); ph.invuln = uqcs(r.u16()); }
        else { ph.flash = 0.0f; ph.cd = 0.0f; ph.invuln = 0.0f; }
        if (pm & 16) {
            for (int sl : {WEAPON, ARMOR, HEAD, OFF}) {
                ph.gear[(size_t)sl].slot = sl;
                ph.gear[(size_t)sl].kind = r.str8();
                ph.gear[(size_t)sl].tier = (int)r.u8();
            }
        }
        ph.rev_t = (pm & 32) ? uqcs(r.u16()) : 0.0f;
        if (pm & 64) {
            ph.full.has_pet = true;
            ph.full.pet_x = uqpos(r.u16());
            ph.full.pet_y = uqpos(r.u16());
        } else {
            ph.full.has_pet = false;
        }
        if (ph.gear[WEAPON].kind.empty() && !ph.cls.empty()) {
            ph.gear[WEAPON].slot = WEAPON;
            ph.gear[WEAPON].kind = std::string(items::class_weapons(ph.cls)[0]);
        }
        if (ph.full_init) {
            ph.full.name = ph.name; ph.full.cls = ph.cls;
            ph.full.x = ph.x; ph.full.y = ph.y; ph.full.fx = ph.fx; ph.full.fy = ph.fy;
            ph.full.hp = ph.hp; ph.full.max_hp = ph.max_hp; ph.full.atk = ph.atk; ph.full.def = ph.def;
            ph.full.lv = ph.lv; ph.full.pot = ph.pot; ph.full.gold = ph.gold; ph.full.spd = ph.spd;
            ph.full.flash = ph.flash; ph.full.cd = ph.cd; ph.full.invuln = ph.invuln; ph.full.alive = ph.alive;
            ph.full.rev_t = ph.rev_t;
        }
    }

    uint8_t gn = r.u8();
    if (!r.ok) return false;
    w.pings.resize(gn);
    for (uint8_t i = 0; i < gn; i++) {
        Ping& g = w.pings[i];
        g.x = uqpos(r.u16()); g.y = uqpos(r.u16()); g.t = uqcs(r.u16());
        g.k = r.str8(); g.pid = (int)r.u8(); g.n = r.u32(); g.nm = r.str8();
    }

    uint8_t rn = r.u8();
    if (!r.ok) return false;
    w.runes.resize(rn);
    for (uint8_t i = 0; i < rn; i++) {
        Rune& ru = w.runes[i];
        ru.x = uqpos(r.u16()); ru.y = uqpos(r.u16()); ru.st = (int)r.u8(); ru.chg = uqcs(r.u16());
    }

    uint16_t sn = r.u16();
    if (!r.ok) return false;
    w.shots.resize(sn);
    for (uint16_t i = 0; i < sn; i++) {
        Shot& s = w.shots[i];
        s.x = uqpos(r.u16()); s.y = uqpos(r.u16()); s.vx = uqvel(r.i16()); s.vy = uqvel(r.i16());
        s.t = uqcs(r.u16()); s.seq = r.u32(); s.look = (char)r.u8(); s.el = (int)r.u8();
        uint8_t sf = r.u8(); s.from_hero = (sf & 1) != 0; s.crit = (sf & 2) != 0;
    }

    uint8_t sln = r.u8();
    if (!r.ok) return false;
    w.slashes.resize(sln);
    for (uint8_t i = 0; i < sln; i++) {
        Slash& sl = w.slashes[i];
        sl.x = uqpos(r.u16()); sl.y = uqpos(r.u16()); sl.rad = uqpos(r.u16()); sl.t = uqcs8(r.u8());
        sl.ox = uqpos(r.u16()); sl.oy = uqpos(r.u16()); sl.bx = uqpos(r.u16()); sl.by = uqpos(r.u16());
        sl.n = (int)r.u8(); sl.seq = r.u32(); sl.swing = (char)r.u8(); sl.fx = (char)r.u8();
        uint8_t slf = r.u8(); sl.crit = (slf & 1) != 0; sl.mine = (slf & 2) != 0; sl.bolt = (slf & 4) != 0;
    }

    uint8_t zn = r.u8();
    if (!r.ok) return false;
    w.zones.resize(zn);
    for (uint8_t i = 0; i < zn; i++) {
        Zone& z = w.zones[i];
        z.x = uqpos(r.u16()); z.y = uqpos(r.u16()); z.rad = uqpos(r.u16()); z.t = uqcs(r.u16()); z.max = uqcs(r.u16());
        uint8_t zf = r.u8(); z.slow = (zf & 1) != 0; z.soak = (zf & 2) != 0;
    }

    uint8_t grn = r.u8();
    if (!r.ok) return false;
    w.grounds.resize(grn);
    for (uint8_t i = 0; i < grn; i++) {
        Ground& g = w.grounds[i];
        g.kind = (GroundKind)r.u8(); g.x = uqpos(r.u16()); g.y = uqpos(r.u16());
        g.t = uqcs(r.u16()); g.life = uqcs(r.u16()); g.r = uqpos(r.u16());
    }

    uint8_t mn = r.u8();
    if (!r.ok) return false;
    w.minions.resize(mn);
    for (uint8_t i = 0; i < mn; i++) {
        Minion& m = w.minions[i];
        m.mk = r.str8(); m.x = uqpos(r.u16()); m.y = uqpos(r.u16());
        m.t = uqcs(r.u16()); m.life = uqcs(r.u16()); m.hit_t = uqcs8(r.u8());
        m.hp = r.i32(); m.mhp = r.i32(); m.r = uqpos(r.u16());
        uint8_t mf = r.u8(); m.army = (mf & 1) != 0; m.merc = (mf & 2) != 0; m.fade = (mf & 4) != 0;
    }

    // New floating damage numbers
    for (Float& f : w.floats) { f.t -= TICK_DT; f.y -= 0.6f * TICK_DT; }
    std::erase_if(w.floats, [](const Float& f) { return f.t <= 0.0f; });
    uint8_t fln = r.u8();
    if (!r.ok) return false;
    for (uint8_t i = 0; i < fln; i++) {
        Float f;
        f.x = uqpos(r.u16()); f.y = uqpos(r.u16()); f.kind = (int)r.u8(); f.seq = r.u32(); f.text = r.str8();
        f.t = 0.85f;
        w.floats.push_back(std::move(f));
    }

    uint16_t tdn = r.u16();
    if (!r.ok) return false;
    for (uint16_t i = 0; i < tdn; i++) {
        uint16_t tx = r.u16(), ty = r.u16();
        char ch = (char)r.u8();
        if (w.map.inside((int)tx, (int)ty)) w.map.set((int)tx, (int)ty, ch);
    }

    uint8_t has_items = r.u8();
    if (!r.ok) return false;
    if (has_items) {
        uint16_t in = r.u16();
        if (!r.ok) return false;
        w.items.resize(in);
        for (uint16_t i = 0; i < in; i++) {
            Item& it = w.items[i];
            it = Item{};
            it.k = (char)r.u8(); it.x = uqpos(r.u16()); it.y = uqpos(r.u16()); it.v = r.i32();
            uint8_t itf = r.u8(); it.sec = (itf & 1) != 0; it.mim = (itf & 2) != 0;
            it.mk = r.str8();
            if (itf & 4) it.bought_mask = r.u32();
            if (itf & 8) it.owner_pid = (int)r.u8();
            if (itf & 16) it.gift_pid = (int)r.u8();
            if (it.k == 'G' || it.k == 'M') read_gear_brief(r, it.gear);
        }
    }

    // Removed enemies
    uint16_t rmn = r.u16();
    if (!r.ok) return false;
    if (rmn > 0) {
        std::vector<int> dead(rmn);
        for (uint16_t i = 0; i < rmn; i++) dead[i] = r.i32();
        if (!r.ok) return false;
        std::sort(dead.begin(), dead.end());
        std::erase_if(w.enemies, [&](const Enemy& e) {
            return std::binary_search(dead.begin(), dead.end(), e.id);
        });
    }

    // Changed enemies delta
    uint16_t en = r.u16();
    if (!r.ok) return false;
    if (en > 0) {
        std::unordered_map<int, size_t> by_id;
        by_id.reserve(w.enemies.size() * 2 + 16);
        for (size_t i = 0; i < w.enemies.size(); i++) by_id[w.enemies[i].id] = i;
        for (uint16_t i = 0; i < en; i++) {
            int id = r.i32();
            uint8_t em = r.u8();
            auto it = by_id.find(id);
            Enemy* ep = nullptr;
            if (it != by_id.end()) {
                ep = &w.enemies[it->second];
            } else {
                w.enemies.emplace_back();
                by_id[id] = w.enemies.size() - 1;
                ep = &w.enemies.back();
            }
            Enemy& e = *ep;
            e.id = id;
            if (em & 1) {
                e.k = (char)r.u8(); e.ai = (Ai)r.u8();
                e.max_hp = r.i32(); e.boss_kind = (int)r.i16(); e.rk = (int)r.i16(); e.nem = (int)r.i16();
                e.name = r.str8(); e.affix = r.str8(); e.affix2 = r.str8();
            }
            if (em & 2) { e.x = uqpos(r.u16()); e.y = uqpos(r.u16()); e.face_x = uqdir(r.i8()); e.face_y = uqdir(r.i8()); }
            if (em & 4) e.hp = r.i32();
            if (em & 8) e.shd = r.i32();
            if (em & 16) {
                uint16_t fl = r.u16();
                e.chase = (fl & 1) != 0; e.asleep = (fl & 2) != 0; e.boss = (fl & 4) != 0; e.elite = (fl & 8) != 0;
                e.enr = (fl & 16) != 0; e.mim = (fl & 32) != 0; e.wanted = (fl & 64) != 0; e.minion = (fl & 128) != 0;
                e.stk = (fl & 256) != 0;
                e.dwk = (fl & 512) ? 'h' : ((fl & 1024) ? 'v' : 0);
                e.dw = e.dwk != 0;
            }
            if (em & 32) {
                uint16_t tm = r.u16();
                e.flash  = (tm & 1) ? uqcs(r.u16()) : 0.0f;
                e.stun_t = (tm & 2) ? uqcs(r.u16()) : 0.0f;
                e.burn_t = (tm & 4) ? uqcs(r.u16()) : 0.0f;
                e.psn_t  = (tm & 8) ? uqcs(r.u16()) : 0.0f;
                e.slow_t = (tm & 16) ? uqcs(r.u16()) : 0.0f;
                e.tele_t = (tm & 32) ? uqcs(r.u16()) : 0.0f;
                if (tm & 64) { e.chg_t = uqcs(r.u16()); e.chg_dx = uqdir(r.i8()); e.chg_dy = uqdir(r.i8()); }
                else { e.chg_t = 0.0f; }
                e.fuse   = (tm & 128) ? uqcs(r.u16()) : 0.0f;
                if (tm & 256) { e.cr_t = uqcs(r.u16()); e.cr_pid = (int)r.u8(); } else { e.cr_t = 0.0f; }
            }
            if (!r.ok) return false;
        }
    }
    w.refresh_visibility();
    return r.ok;
}

// Per-guest private HUD, ability, attribute, buff & bag sync (sent ONLY when that guest's private state changes)
std::string build_my_sync(NetPeer& p, const PartyHero& ph) {
    if (!ph.full_init) return {};
    const Hero& h = ph.full;
    uint64_t hh = 14695981039346656037ull;
    fnv_mix(hh, (uint64_t)(int)(h.mp * 10.0f)); fnv_mix(hh, (uint64_t)(int)(h.max_mp * 10.0f));
    fnv_mix(hh, (uint64_t)(int)(h.sta * 10.0f)); fnv_mix(hh, (uint64_t)h.winded);
    fnv_mix(hh, qcs(h.dash_t)); fnv_mix(hh, qcs(h.dash_cd)); fnv_mix(hh, qcs(h.skill_cd));
    for (float sc : h.sp_cd) fnv_mix(hh, qcs(sc));
    fnv_mix(hh, (uint64_t)h.ult); fnv_mix(hh, (uint64_t)h.combo); fnv_mix(hh, (uint64_t)h.venom);
    fnv_mix(hh, (uint64_t)h.xp); fnv_mix(hh, (uint64_t)h.kills); fnv_mix(hh, (uint64_t)h.tp);
    fnv_mix(hh, (uint64_t)h.bag); fnv_mix(hh, (uint64_t)h.asc);
    fnv_mix(hh, (uint64_t)h.u_atk); fnv_mix(hh, (uint64_t)h.u_hp); fnv_mix(hh, (uint64_t)h.u_def);
    fnv_mix(hh, (uint64_t)h.u_spd); fnv_mix(hh, (uint64_t)h.vis);
    fnv_mix(hh, (uint64_t)h.m_atk); fnv_mix(hh, (uint64_t)h.m_def); fnv_mix(hh, (uint64_t)h.arm_hp);
    fnv_mix(hh, (uint64_t)h.relics); fnv_mix(hh, (uint64_t)h.boss_kills); fnv_mix(hh, (uint64_t)h.best_fl);
    fnv_mix(hh, (uint64_t)(int)std::lround(h.crit * 1000.0f));
    fnv_mix(hh, (uint64_t)(int)std::lround(h.ls * 1000.0f));
    fnv_mix(hh, (uint64_t)h.ms.size());
    for (int m : h.ms) fnv_mix(hh, (uint64_t)m);
    fnv_mix(hh, (uint64_t)h.has_pet); fnv_mix(hh, qcs(h.chan_t));
    fnv_mix(hh, (uint64_t)(h.auto_equip | (h.sell_full << 1) | (h.swap_worst << 2)));
    for (int v : h.ab) fnv_mix(hh, (uint64_t)v);
    for (const auto& row : h.aug) for (int v : row) fnv_mix(hh, (uint64_t)v);
    for (int v : h.at) fnv_mix(hh, (uint64_t)v);
    for (const std::string& s : h.sl) fnv_str(hh, s);
    for (const std::string& s : h.book) fnv_str(hh, s);
    for (const auto& kv : h.mcd) { fnv_str(hh, kv.first); fnv_mix(hh, qcs(kv.second)); }
    fnv_mix(hh, hash_hero_buffs(h));
    fnv_str(hh, h.pyl); fnv_mix(hh, qcs(h.pyl_t));

    uint64_t bh = 14695981039346656037ull;
    for (const Gear& g : h.gear) hash_gear_into(bh, g);
    fnv_mix(bh, (uint64_t)h.inv.size());
    for (const Gear& g : h.inv) hash_gear_into(bh, g);
    for (const auto& kv : h.gems) { fnv_str(bh, kv.first); fnv_mix(bh, (uint64_t)kv.second); }
    for (const std::string& s : h.aspb) fnv_str(bh, s);
    for (const std::string& s : h.setb) fnv_str(bh, s);
    for (int v : h.ve) fnv_mix(bh, (uint64_t)v);

    uint8_t mask = 0;
    if (p.my_hud_hash != hh) { mask |= 1; p.my_hud_hash = hh; }
    if (p.my_bag_hash != bh) { mask |= 2; p.my_bag_hash = bh; }
    if (mask == 0) return {};

    BinWr b;
    b.buf.reserve(mask & 2 ? 1024 : 160);
    b.buf.append("MY", 2);
    b.u8(mask);
    if (mask & 1) {
        b.f32(h.mp); b.f32(h.max_mp); b.u16((uint16_t)std::clamp((int)(h.sta * 10.0f), 0, 65535));
        b.u8((uint8_t)(h.winded | (h.auto_equip << 1) | (h.sell_full << 2) | (h.swap_worst << 3)));
        b.u16(qcs(h.dash_t)); b.u16(qcs(h.dash_cd)); b.u16(qcs(h.skill_cd));
        for (float sc : h.sp_cd) b.u16(qcs(sc));
        b.u8((uint8_t)std::clamp(h.ult, 0, 100)); b.u8((uint8_t)std::clamp(h.combo, 0, 255));
        b.u16(qcs(h.combo_t)); b.u8((uint8_t)std::clamp(h.venom, 0, 255));
        b.i32(h.xp); b.i32(h.kills); b.i16((int16_t)h.tp); b.u8((uint8_t)std::clamp(h.bag, 10, 255));
        b.u8((uint8_t)std::clamp(h.asc, 0, 255));
        b.u16((uint16_t)std::clamp(h.u_atk, 0, 65535)); b.u16((uint16_t)std::clamp(h.u_hp, 0, 65535));
        b.u16((uint16_t)std::clamp(h.u_def, 0, 65535)); b.u16((uint16_t)std::clamp(h.u_spd, 0, 65535));
        b.u8((uint8_t)std::clamp(h.vis, 1, 255));
        b.u16((uint16_t)std::clamp(h.m_atk, 1, 65535)); b.u16((uint16_t)std::clamp(h.m_def, 1, 65535));
        b.i32(h.arm_hp); b.u16((uint16_t)std::clamp(h.relics, 0, 65535));
        b.u16((uint16_t)std::clamp(h.boss_kills, 0, 65535)); b.i32(h.best_fl);
        b.f32(h.crit); b.f32(h.ls);
        b.u8((uint8_t)std::min<size_t>(h.ms.size(), 64));
        for (size_t i = 0; i < h.ms.size() && i < 64; i++) b.u16((uint16_t)std::clamp(h.ms[i], 0, 65535));
        b.u8((uint8_t)h.has_pet);
        b.u16(qcs(h.chan_t)); b.u16(qcs(h.chan_max));
        for (int v : h.ab) b.u8((uint8_t)std::clamp(v, 0, 255));
        for (const auto& row : h.aug) for (int v : row) b.u8((uint8_t)std::clamp(v, 0, 255));
        for (int v : h.at) b.u8((uint8_t)std::clamp(v, 0, 255));
        for (const std::string& s : h.sl) b.str8(s);
        b.u8((uint8_t)std::min<size_t>(h.book.size(), 255));
        for (size_t i = 0; i < h.book.size() && i < 255; i++) b.str8(h.book[i]);
        uint8_t mcdn = 0;
        for (const auto& kv : h.mcd) if (kv.second > 0.0f && mcdn < 255) mcdn++;
        b.u8(mcdn);
        uint8_t wrote = 0;
        for (const auto& kv : h.mcd) if (kv.second > 0.0f && wrote < mcdn) { b.str8(kv.first); b.u16(qcs(kv.second)); wrote++; }
        write_hero_buffs(b, h);
        b.str8(h.pyl); b.u16(qcs(h.pyl_t));
    }
    if (mask & 2) {
        for (const Gear& g : h.gear) write_gear_full(b, g);
        b.u8((uint8_t)std::min<size_t>(h.inv.size(), 255));
        for (size_t i = 0; i < h.inv.size() && i < 255; i++) write_gear_full(b, h.inv[i]);
        b.u8((uint8_t)std::min<size_t>(h.gems.size(), 255));
        size_t gc = 0;
        for (const auto& kv : h.gems) { if (gc++ >= 255) break; b.str8(kv.first); b.i16((int16_t)std::clamp(kv.second, 0, 32767)); }
        b.u8((uint8_t)std::min<size_t>(h.aspb.size(), 255));
        for (size_t i = 0; i < h.aspb.size() && i < 255; i++) b.str8(h.aspb[i]);
        b.u8((uint8_t)std::min<size_t>(h.setb.size(), 255));
        for (size_t i = 0; i < h.setb.size() && i < 255; i++) b.str8(h.setb[i]);
        for (int v : h.ve) b.i16((int16_t)std::clamp(v, 0, 32767));
    }
    return b.buf;
}

bool apply_my_sync(World& w, int local_pid, const char* data, size_t len) {
    BinRd r{data, len, 0, true};
    uint8_t mask = r.u8();
    if (!r.ok) return false;
    PartyHero* me = nullptr;
    for (PartyHero& ph : w.party) if (ph.pid == local_pid) { me = &ph; break; }
    if (!me) return false;
    w.party_ensure_full(*me);
    Hero& h = me->full;
    if (mask & 1) {
        h.mp = r.f32(); h.max_mp = r.f32(); h.sta = (float)r.u16() * 0.1f;
        uint8_t fl = r.u8();
        h.winded = (fl & 1) != 0; h.auto_equip = (fl & 2) != 0; h.sell_full = (fl & 4) != 0; h.swap_worst = (fl & 8) != 0;
        h.dash_t = uqcs(r.u16()); h.dash_cd = uqcs(r.u16()); h.skill_cd = uqcs(r.u16());
        for (float& sc : h.sp_cd) sc = uqcs(r.u16());
        h.ult = (int)r.u8(); h.combo = (int)r.u8(); h.combo_t = uqcs(r.u16()); h.venom = (int)r.u8();
        h.xp = r.i32(); h.kills = r.i32(); h.tp = (int)r.i16(); h.bag = (int)r.u8(); h.asc = (int)r.u8();
        h.u_atk = (int)r.u16(); h.u_hp = (int)r.u16(); h.u_def = (int)r.u16(); h.u_spd = (int)r.u16();
        h.vis = (int)r.u8();
        h.m_atk = (int)r.u16(); h.m_def = (int)r.u16();
        h.arm_hp = r.i32(); h.relics = (int)r.u16();
        h.boss_kills = (int)r.u16(); h.best_fl = r.i32();
        h.crit = r.f32(); h.ls = r.f32();
        uint8_t msn = r.u8();
        if (!r.ok) return false;
        h.ms.resize(msn);
        for (uint8_t i = 0; i < msn; i++) h.ms[i] = (int)r.u16();
        h.has_pet = r.u8() != 0;
        h.chan_t = uqcs(r.u16()); h.chan_max = uqcs(r.u16());
        for (int& v : h.ab) v = (int)r.u8();
        for (auto& row : h.aug) for (int& v : row) v = (int)r.u8();
        for (int& v : h.at) v = (int)r.u8();
        for (std::string& s : h.sl) s = r.str8();
        uint8_t bn = r.u8();
        if (!r.ok) return false;
        h.book.resize(bn);
        for (uint8_t i = 0; i < bn; i++) h.book[i] = r.str8();
        uint8_t mn = r.u8();
        if (!r.ok) return false;
        h.mcd.clear();
        for (uint8_t i = 0; i < mn; i++) { std::string k = r.str8(); h.mcd[k] = uqcs(r.u16()); }
        read_hero_buffs(r, h);
        h.pyl = r.str8(); h.pyl_t = uqcs(r.u16());
    }
    if (mask & 2) {
        for (Gear& g : h.gear) read_gear_full(r, g);
        me->gear = h.gear;
        uint8_t invn = r.u8();
        if (!r.ok) return false;
        h.inv.resize(invn);
        for (uint8_t i = 0; i < invn; i++) read_gear_full(r, h.inv[i]);
        uint8_t gn = r.u8();
        if (!r.ok) return false;
        h.gems.clear();
        for (uint8_t i = 0; i < gn; i++) { std::string k = r.str8(); h.gems[k] = (int)r.i16(); }
        uint8_t an = r.u8();
        if (!r.ok) return false;
        h.aspb.resize(an);
        for (uint8_t i = 0; i < an; i++) h.aspb[i] = r.str8();
        uint8_t sn = r.u8();
        if (!r.ok) return false;
        h.setb.resize(sn);
        for (uint8_t i = 0; i < sn; i++) h.setb[i] = r.str8();
        for (int& v : h.ve) v = (int)r.i16();
    }
    return r.ok;
}

std::string build_bin_input(const Input& in) {
    BinWr b;
    b.buf.reserve(20);
    b.buf.append("BI", 2);
    float alen = std::hypot(in.aim_x, in.aim_y);
    float ax = alen > 0.01f ? in.aim_x / alen : 0.0f;
    float ay = alen > 0.01f ? in.aim_y / alen : 0.0f;
    b.i8(qdir(in.dx)); b.i8(qdir(in.dy));
    b.i8(qdir(ax)); b.i8(qdir(ay));
    b.u16(qpos(alen));
    uint16_t fl = (uint16_t)((in.attack ? 1 : 0) | (in.run ? 2 : 0) | (in.dash ? 4 : 0) | (in.skill ? 8 : 0) |
                             (in.ult ? 16 : 0) | (in.potion ? 32 : 0) | (in.door ? 64 : 0) | (in.sell_junk ? 128 : 0));
    b.u16(fl);
    b.u8((uint8_t)std::clamp(in.spell, 0, 255));
    b.u8((uint8_t)std::clamp(in.staff_spell, 0, 255));
    b.u8((uint8_t)std::clamp(in.buy, 0, 255));
    b.u8((uint8_t)std::clamp(in.rank_up, 0, 255));
    b.u8((uint8_t)std::clamp(in.aug_pick, 0, 255));
    b.u8((uint8_t)std::clamp(in.attr_up, 0, 255));
    b.i16((int16_t)in.slot_code);
    return b.buf;
}

void merge_bin_input(Input& dst, const char* data, size_t len) {
    BinRd r{data, len, 0, true};
    float dx = uqdir(r.i8()), dy = uqdir(r.i8());
    float ax = uqdir(r.i8()), ay = uqdir(r.i8());
    float alen = uqpos(r.u16());
    uint16_t fl = r.u16();
    uint8_t sp = r.u8(), ssp = r.u8(), buy = r.u8(), rnk = r.u8(), aug = r.u8(), atr = r.u8();
    int16_t sc = r.i16();
    if (!r.ok) return;
    dst.dx = dx; dst.dy = dy;
    dst.aim_x = ax * (alen > 0.01f ? alen : 1.0f);
    dst.aim_y = ay * (alen > 0.01f ? alen : 1.0f);
    if (alen <= 0.01f && ax == 0.0f && ay == 0.0f) { dst.aim_x = 0.0f; dst.aim_y = 0.0f; }
    dst.attack = (fl & 1) != 0;
    dst.run = (fl & 2) != 0;
    dst.dash = dst.dash || ((fl & 4) != 0);
    dst.skill = dst.skill || ((fl & 8) != 0);
    dst.ult = dst.ult || ((fl & 16) != 0);
    dst.potion = dst.potion || ((fl & 32) != 0);
    dst.door = dst.door || ((fl & 64) != 0);
    dst.sell_junk = dst.sell_junk || ((fl & 128) != 0);
    if (sp) dst.spell = (int)sp;
    if (ssp) dst.staff_spell = (int)ssp;
    if (buy) dst.buy = (int)buy;
    if (rnk) dst.rank_up = (int)rnk;
    if (aug) dst.aug_pick = (int)aug;
    if (atr) dst.attr_up = (int)atr;
    if (sc >= 0) dst.slot_code = (int)sc;
}

void clear_one_shot(Input& in) {
    in.dash = false; in.skill = false; in.ult = false; in.potion = false; in.door = false; in.sell_junk = false;
    in.spell = 0; in.staff_spell = 0; in.buy = 0; in.rank_up = 0; in.aug_pick = 0; in.attr_up = 0; in.slot_code = -1;
}
} // namespace

void NetSession::close() {
    if (listen_fd >= 0) { close_sock(listen_fd); listen_fd = -1; }
    for (NetPeer& p : peers) if (p.fd >= 0) close_sock(p.fd);
    peers.clear();
    if (server.fd >= 0) { close_sock(server.fd); server.fd = -1; }
    server = NetPeer{};
    running = false;
    connected = false;
    is_host = false;
    local_pid = 1;
    offers_in = false;
    picked = false;
    offers.clear();
    pick_error.clear();
    port = 0;
    sync_acc = 0.0f;
    rtt_acc = 0.0f;
    party_acc = 0.0f;
    pending_guest_in = Input{};
    sent_dx = 0.0f;
    sent_dy = 0.0f;
    sent_ax = 0.0f;
    sent_ay = 0.0f;
    sent_atk = false;
    sent_run = false;
    last_sync_bytes = 0;
    last_sync_floor = -1;
    last_sync_seed = 0;
    last_sync_tick = -1;
    last_sync_map_rev = -1;
    last_floor_kills = -1;
    last_need_kills = -1;
    last_fx_seq = 0;
    last_float_seq = 0;
    last_void_t = -1.0f;
    last_won = false;
    last_log_line.clear();
    last_hero_stats_h = 0;
    last_hero_mp_h = 0;
    last_hero_cd_h = 0;
    last_hero_buff_h = 0;
    last_rules_h = 0;
    last_party_stats_h.clear();
    last_party_gear_h.clear();
    last_enemies.clear();
    last_sync_tiles.clear();
    last_sync_eids.clear();
    last_sync_items_sig = 0;
}

bool NetSession::host(uint16_t listen_port) {
    close();
    wsa_init();
    int fd = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { error = "Could not create socket"; return false; }
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&one), sizeof(one));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(listen_port);
    if (bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        close_sock(fd);
        error = "Port already in use";
        return false;
    }
    if (listen(fd, 8) < 0) {
        close_sock(fd);
        error = "Listen failed";
        return false;
    }
    socklen_t alen = sizeof(addr);
    if (getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &alen) == 0)
        port = ntohs(addr.sin_port);
    set_nonblock(fd);
    listen_fd = fd;
    is_host = true;
    running = true;
    connected = true;
    error.clear();
    status = "Hosting on port " + std::to_string(port);
    return true;
}

bool NetSession::join(const std::string& ip, uint16_t target_port) {
    close();
    wsa_init();
    int fd = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { error = "Could not create socket"; return false; }
    set_nonblock(fd);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(target_port);
    if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1) { // a name ("mypc.local"): ask the resolver
        addrinfo hints{}, *res = nullptr;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(ip.c_str(), nullptr, &hints, &res) != 0 || !res) {
            close_sock(fd);
            error = "Could not find " + ip;
            return false;
        }
        addr.sin_addr = reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr;
        freeaddrinfo(res);
    }
    int r = connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if (r < 0 && !sock_would_block()) {
        close_sock(fd);
        error = "Could not connect to host";
        return false;
    }
    server = NetPeer{};
    server.fd = fd;
    queue_msg(server, "MICRORPG " + version);
    is_host = false;
    running = true;
    connected = false;
    port = target_port;
    snapshots_rx = 0;
    error.clear();
    status = "Connecting to " + ip + ":" + std::to_string(target_port);
    return true;
}

bool net_shout_ok(const std::string& msg) {
    return msg == "Follow me" || msg == "Need healing" || msg == "Boss here";
}

void NetSession::send_ping(World& w, float x, float y, const std::string& k) {
    if (!running || is_host) { w.add_ping(1, x, y, k); return; } // solo marks work too, like Godot's offline peer
    if (!connected) return;
    Json j = Json::object();
    j.o["x"] = Json::num(x);
    j.o["y"] = Json::num(y);
    j.o["k"] = Json::str(k);
    queue_msg(server, "PING " + j.dump());
}

void NetSession::send_shout(World& w, const std::string& msg) {
    if (!net_shout_ok(msg)) return;
    if (!running || is_host) { w.shout(1, msg); return; }
    if (!connected) return;
    queue_msg(server, "SHOUT " + msg);
}

void NetSession::send_bag_act(World& w, const std::string& cmd, int a1, int a2, const std::string& s) {
    if (!running || is_host) {
        w.party_bag_act(1, cmd, a1, a2, s);
        return;
    }
    if (!connected || !picked) return;
    BinWr b;
    b.buf.append("ACT ", 4);
    b.str8(cmd); b.i32(a1); b.i32(a2); b.str8(s);
    queue_msg(server, b.buf);
    flush_tx(server);
}

void NetSession::pick_saved(const std::string& hid) {
    if (!running || is_host || !connected || hid.empty()) return;
    pick_error.clear();
    Json j = Json::object();
    j.o["hid"] = Json::str(hid);
    queue_msg(server, "PICK " + j.dump());
    flush_tx(server);
}

void NetSession::pick_new(const std::string& name, const std::string& cls) {
    if (!running || is_host || !connected) return;
    pick_error.clear();
    Json j = Json::object();
    j.o["name"] = Json::str(name);
    j.o["cls"] = Json::str(cls);
    queue_msg(server, "PICK " + j.dump());
    flush_tx(server);
}

void NetSession::delete_saved(const std::string& hid) {
    if (!running || is_host || !connected || hid.empty()) return;
    pick_error.clear();
    queue_msg(server, "DELHERO " + hid);
    flush_tx(server);
}

int NetSession::guest_count() const {
    int n = 0;
    for (const NetPeer& p : peers) if (p.greeted) n++;
    return n;
}

int NetSession::ping_ms() const {
    if (!running) return -1;
    if (is_host) return 0;
    return connected ? server.rtt_ms : -1;
}

void NetSession::poll(float dt, World& w, const Input& local_in) {
    if (!running) return;
    if (!w.is_multiplayer) { w.is_multiplayer = true; w.dismiss_mercs_for_party(); }
    int64_t now_ms = steady_now_ms();
    if (is_host) {
        for (;;) {
            int cfd = (int)accept(listen_fd, nullptr, nullptr);
            if (cfd < 0) break;
            set_nonblock(cfd);
            NetPeer np{};
            np.fd = cfd;
            np.pid = next_pid++;
            peers.push_back(std::move(np));
        }
        sync_acc += dt;
        bool send_snap = (w.tick_n != last_sync_tick) || (sync_acc >= NET_SYNC_INTERVAL);
        if (send_snap) {
            sync_acc = 0.0f;
        }
        rtt_acc += dt;
        bool send_rtt = (rtt_acc >= NET_RTT_INTERVAL);
        if (send_rtt) rtt_acc = 0.0f;

        auto send_offers_to = [&](NetPeer& p) {
            auto list = w.party_offers_for(p.owner, p.name);
            Json arr = Json::array();
            for (const HeroOffer& o : list) {
                Json jo = Json::object();
                jo.o["hid"] = Json::str(o.hid);
                jo.o["name"] = Json::str(o.name);
                jo.o["cls"] = Json::str(o.cls);
                jo.o["lv"] = Json::num(o.lv);
                jo.o["hp"] = Json::num(o.hp);
                jo.o["mhp"] = Json::num(o.max_hp);
                jo.o["fl"] = Json::num(o.fl);
                jo.o["gold"] = Json::num(o.gold);
                arr.a.push_back(std::move(jo));
            }
            queue_msg(p, "OFFERS " + arr.dump());
        };
        auto send_initial_snap = [&](NetPeer& p) {
            std::string full = "SNAP " + save_text(w);
            last_sync_bytes = full.size();
            queue_msg(p, full);
            p.has_snap = true;
            p.synced_floor = w.floor_num;
            p.synced_seed = w.map_seed;
            p.my_hud_hash = 0;
            p.my_bag_hash = 0;
            for (PartyHero& ph : w.party) {
                if (ph.pid == p.pid) {
                    w.party_ensure_full(ph);
                    std::string my = build_my_sync(p, ph);
                    if (!my.empty()) queue_msg(p, my);
                    break;
                }
            }
            if (last_sync_floor != w.floor_num || last_sync_seed != w.map_seed) {
                reset_sync_baseline(*this, w);
            }
        };

        for (size_t i = peers.size(); i-- > 0;) {
            NetPeer& p = peers[i];
            if (!pump_rx(p)) {
                if (p.joined) w.party_leave(p.pid, true);
                close_sock(p.fd); peers.erase(peers.begin() + (ptrdiff_t)i); continue;
            }
            std::string msg;
            bool drop = false;
            while (pop_msg(p, msg)) {
                if (!p.greeted) {
                    if (msg == "MICRORPG " + version) {
                        p.greeted = true;
                        queue_msg(p, "OK " + std::to_string(p.pid));
                        send_rtt_probe(p, now_ms);
                    } else {
                        queue_msg(p, "VERSION " + version);
                        flush_tx(p);
                        drop = true;
                        break;
                    }
                } else if (msg.rfind("RTT ", 0) == 0) {
                    queue_msg(p, "RTTACK " + msg.substr(4));
                } else if (msg.rfind("RTTACK ", 0) == 0) {
                    handle_rtt_ack(p, msg.substr(7), now_ms);
                } else if (msg.rfind("HELLO ", 0) == 0) {
                    Json j;
                    if (Json::parse(msg.substr(6), j) && j.type == Json::OBJ) {
                        if (auto* v = j.get("owner")) p.owner = v->s.substr(0, 32);
                        if (auto* v = j.get("name")) p.name = v->s.substr(0, 24);
                    }
                    send_offers_to(p);
                } else if (msg.rfind("DELHERO ", 0) == 0) {
                    std::string hid = msg.substr(8);
                    if (!p.joined && !hid.empty()) w.party_delete_saved(hid, p.owner, p.name);
                    send_offers_to(p);
                } else if (msg.rfind("PICK ", 0) == 0) {
                    Json j;
                    if (!p.joined && Json::parse(msg.substr(5), j) && j.type == Json::OBJ) {
                        std::string hid = j.get("hid") ? j.get("hid")->s : "";
                        int rc = -1;
                        if (!hid.empty()) {
                            rc = w.party_join_saved(p.pid, hid, p.owner, p.name);
                        } else {
                            std::string nm = (j.get("name") && !j.get("name")->s.empty()) ? j.get("name")->s.substr(0, 24) : p.name;
                            std::string cl = j.get("cls") ? j.get("cls")->s : "Warrior";
                            rc = w.party_join_new(p.pid, p.owner, nm, cl);
                        }
                        if (rc >= 0) {
                            p.joined = true;
                            queue_msg(p, "PICKED");
                            send_initial_snap(p);
                        } else if (rc == -2) {
                            queue_msg(p, "PICKERR All 6 hero slots are full. Delete one first.");
                            send_offers_to(p);
                        } else if (!hid.empty()) {
                            queue_msg(p, "PICKERR Saved hero is no longer available.");
                            send_offers_to(p);
                        } else {
                            queue_msg(p, "PICKERR Party is full (6/6).");
                        }
                    }
                } else if (msg.rfind("JOIN ", 0) == 0) {
                    Json j;
                    if (Json::parse(msg.substr(5), j) && j.type == Json::OBJ) {
                        std::string nm = j.get("name") ? j.get("name")->s : "Ally";
                        std::string cl = j.get("cls") ? j.get("cls")->s : "Warrior";
                        if (auto* v = j.get("owner")) p.owner = v->s.substr(0, 32);
                        p.name = nm;
                        w.party_leave(p.pid, false);
                        w.party_join(p.pid, nm, cl);
                        if (!p.owner.empty())
                            for (PartyHero& ph : w.party) if (ph.pid == p.pid) { ph.owner = p.owner; break; }
                        p.joined = true;
                        send_initial_snap(p);
                    }
                } else if (msg.rfind("PING ", 0) == 0) { // port: net.gd req_ping
                    Json j;
                    if (p.joined && Json::parse(msg.substr(5), j) && j.type == Json::OBJ && j.get("x") && j.get("y") && j.get("k"))
                        w.add_ping(p.pid, (float)j.get("x")->n, (float)j.get("y")->n, j.get("k")->s.substr(0, 6));
                } else if (msg.rfind("SHOUT ", 0) == 0) { // port: net.gd req_callout
                    std::string text = msg.substr(6);
                    if (p.joined && net_shout_ok(text)) w.shout(p.pid, text);
                } else if (msg.rfind("BI", 0) == 0 && msg.size() >= 18) {
                    if (p.joined) merge_bin_input(p.last_in, msg.data() + 2, msg.size() - 2);
                } else if (msg.rfind("ACT ", 0) == 0) {
                    if (p.joined) {
                        BinRd ar{msg.data() + 4, msg.size() - 4, 0, true};
                        std::string cmd = ar.str8();
                        int a1 = ar.i32(), a2 = ar.i32();
                        std::string s = ar.str8();
                        if (ar.ok && w.party_bag_act(p.pid, cmd, a1, a2, s)) send_snap = true;
                    }
                } else if (msg.rfind("IN ", 0) == 0) {
                    Json j;
                    if (p.joined && Json::parse(msg.substr(3), j) && j.type == Json::OBJ) {
                        if (auto* v = j.get("dx")) p.last_in.dx = (float)v->n;
                        if (auto* v = j.get("dy")) p.last_in.dy = (float)v->n;
                        if (auto* v = j.get("ax")) p.last_in.aim_x = (float)v->n;
                        if (auto* v = j.get("ay")) p.last_in.aim_y = (float)v->n;
                        if (auto* v = j.get("atk")) p.last_in.attack = v->b;
                        if (auto* v = j.get("pot")) p.last_in.potion = p.last_in.potion || v->b;
                        if (auto* v = j.get("door")) p.last_in.door = p.last_in.door || v->b;
                    }
                }
            }
            if (drop) { close_sock(p.fd); peers.erase(peers.begin() + (ptrdiff_t)i); continue; }
            if (p.greeted && p.joined) {
                for (PartyHero& ph : w.party) if (ph.pid == p.pid) { ph.ping_ms = p.rtt_ms; break; }
            }
        }
        // Step guest heroes at fixed 60 Hz (TICK_DT) regardless of host render FPS (e.g. 2000 FPS vs 30 FPS)
        party_acc += std::min(dt, 0.25f);
        bool stepped_party = false;
        while (party_acc >= TICK_DT) {
            int fl_before = w.floor_num;
            for (NetPeer& p : peers) {
                if (p.greeted && p.joined) {
                    w.party_input(p.pid, p.last_in);
                    clear_one_shot(p.last_in);
                    stepped_party = true;
                    if (w.floor_num != fl_before) break;
                }
            }
            party_acc -= TICK_DT;
            if (w.floor_num != fl_before) { party_acc = 0.0f; break; }
        }
        if (stepped_party) w.refresh_visibility();
        // If a guest triggered stairs/floor transition, sanctuary restart, or just joined, send SNAP immediately on this frame!
        for (const NetPeer& p : peers) {
            if (p.greeted && p.joined && (!p.has_snap || p.synced_floor != w.floor_num || p.synced_seed != w.map_seed || p.synced_gen != w.floor_gen_seq)) {
                send_snap = true;
                sync_acc = 0.0f;
                break;
            }
        }
        std::string full_payload;
        std::string delta_payload;
        if (send_snap && guest_count() > 0) {
            bool any_full = false, any_delta = false;
            for (const NetPeer& p : peers) {
                if (!p.greeted || !p.joined) continue;
                if (!p.has_snap || p.synced_floor != w.floor_num || p.synced_seed != w.map_seed || p.synced_gen != w.floor_gen_seq) any_full = true;
                else any_delta = true;
            }
            if (any_full) {
                full_payload = "SNAP " + save_text(w);
                last_sync_bytes = full_payload.size();
                reset_sync_baseline(*this, w);
            }
            if (any_delta) {
                delta_payload = build_sync_delta(*this, w);
                last_sync_bytes = delta_payload.size();
            }
        }
        for (size_t i = peers.size(); i-- > 0;) {
            NetPeer& p = peers[i];
            if (send_snap && p.greeted && p.joined) {
                if (!p.has_snap || p.synced_floor != w.floor_num || p.synced_seed != w.map_seed || p.synced_gen != w.floor_gen_seq) {
                    if (!full_payload.empty()) {
                        queue_msg(p, full_payload);
                        p.has_snap = true;
                        p.synced_floor = w.floor_num;
                        p.synced_seed = w.map_seed;
                        p.synced_gen = w.floor_gen_seq;
                        p.my_hud_hash = 0;
                        p.my_bag_hash = 0;
                    }
                } else if (!delta_payload.empty()) {
                    queue_msg(p, delta_payload);
                }
                for (PartyHero& ph : w.party) {
                    if (ph.pid == p.pid) {
                        w.party_ensure_full(ph);
                        std::string my = build_my_sync(p, ph);
                        if (!my.empty()) queue_msg(p, my);
                        break;
                    }
                }
            }
            if (send_rtt && p.greeted) send_rtt_probe(p, now_ms);
            if (!flush_tx(p)) {
                if (p.joined) w.party_leave(p.pid, true);
                close_sock(p.fd); peers.erase(peers.begin() + (ptrdiff_t)i);
            }
        }
        status = "Hosting :" + std::to_string(port) + " (" + std::to_string(guest_count()) + " guests)";
    } else {
        bool tx_ok = flush_tx(server);
        bool rx_ok = pump_rx(server);
        std::string msg;
        while (pop_msg(server, msg)) {
            if (msg == "OK" || msg.rfind("OK ", 0) == 0) {
                connected = true;
                server.greeted = true;
                local_pid = (msg.size() > 3) ? std::max(2, std::atoi(msg.c_str() + 3)) : 2;
                status = "Connected to host";
                if (auto_join) {
                    Json jj = Json::object();
                    jj.o["name"] = Json::str(local_name);
                    jj.o["cls"] = Json::str(local_cls);
                    if (!local_owner.empty()) jj.o["owner"] = Json::str(local_owner);
                    queue_msg(server, "JOIN " + jj.dump());
                    picked = true;
                } else {
                    Json hj = Json::object();
                    hj.o["owner"] = Json::str(local_owner);
                    hj.o["name"] = Json::str(local_name);
                    queue_msg(server, "HELLO " + hj.dump());
                }
                send_rtt_probe(server, now_ms);
                flush_tx(server);
            } else if (msg.rfind("OFFERS ", 0) == 0) {
                Json arr;
                offers.clear();
                if (Json::parse(msg.substr(7), arr) && arr.type == Json::ARR) {
                    for (const Json& jo : arr.a) {
                        if (jo.type != Json::OBJ) continue;
                        HeroOffer o;
                        if (auto* v = jo.get("hid")) o.hid = v->s;
                        if (auto* v = jo.get("name")) o.name = v->s;
                        if (auto* v = jo.get("cls")) o.cls = v->s;
                        if (auto* v = jo.get("lv")) o.lv = (int)v->n;
                        if (auto* v = jo.get("hp")) o.hp = (int)v->n;
                        if (auto* v = jo.get("mhp")) o.max_hp = std::max(1, (int)v->n);
                        if (auto* v = jo.get("fl")) o.fl = (int)v->n;
                        if (auto* v = jo.get("gold")) o.gold = (int)v->n;
                        offers.push_back(std::move(o));
                    }
                }
                offers_in = true;
            } else if (msg == "PICKED") {
                picked = true;
                pick_error.clear();
            } else if (msg.rfind("PICKERR ", 0) == 0) {
                pick_error = msg.substr(8);
                picked = false;
            } else if (msg.rfind("RTT ", 0) == 0) {
                queue_msg(server, "RTTACK " + msg.substr(4));
                flush_tx(server);
            } else if (msg.rfind("RTTACK ", 0) == 0) {
                handle_rtt_ack(server, msg.substr(7), now_ms);
            } else if (msg.rfind("VERSION ", 0) == 0) {
                error = "Version mismatch: host runs " + msg.substr(8) + ", you run " + version;
                close();
                return;
            } else if (msg.rfind("SNAP ", 0) == 0) {
                World fresh;
                if (load_text(msg.substr(5), fresh)) {
                    w = std::move(fresh);
                    last_sync_bytes = msg.size();
                    snapshots_rx++;
                    w.refresh_visibility();
                }
            } else if (msg.rfind("SYNC ", 0) == 0) {
                if (apply_sync_delta(w, msg.data() + 5, msg.size() - 5)) {
                    last_sync_bytes = msg.size();
                    snapshots_rx++;
                }
            } else if (msg.rfind("MY", 0) == 0 && msg.size() >= 3) {
                apply_my_sync(w, local_pid, msg.data() + 2, msg.size() - 2);
            }
        }
        if (!tx_ok || !rx_ok) {
            if (error.empty()) error = "Disconnected from host";
            close();
            return;
        }
        if (connected) {
            rtt_acc += dt;
            if (rtt_acc >= NET_RTT_INTERVAL) {
                rtt_acc = 0.0f;
                send_rtt_probe(server, now_ms);
                flush_tx(server);
            }
            if (picked) {
                // Latch all 1-frame actions so 4000 FPS render frames never drop a key press
                pending_guest_in.dx = local_in.dx;
                pending_guest_in.dy = local_in.dy;
                pending_guest_in.attack = local_in.attack;
                pending_guest_in.run = local_in.run;
                if (local_in.aim_x != 0.0f || local_in.aim_y != 0.0f) {
                    pending_guest_in.aim_x = local_in.aim_x;
                    pending_guest_in.aim_y = local_in.aim_y;
                } else if (!local_in.attack && local_in.spell == 0 && local_in.staff_spell == 0) {
                    pending_guest_in.aim_x = 0.0f;
                    pending_guest_in.aim_y = 0.0f;
                }
                pending_guest_in.dash = pending_guest_in.dash || local_in.dash;
                pending_guest_in.skill = pending_guest_in.skill || local_in.skill;
                pending_guest_in.ult = pending_guest_in.ult || local_in.ult;
                pending_guest_in.potion = pending_guest_in.potion || local_in.potion;
                pending_guest_in.door = pending_guest_in.door || local_in.door;
                pending_guest_in.sell_junk = pending_guest_in.sell_junk || local_in.sell_junk;
                if (local_in.spell) pending_guest_in.spell = local_in.spell;
                if (local_in.staff_spell) pending_guest_in.staff_spell = local_in.staff_spell;
                if (local_in.buy) pending_guest_in.buy = local_in.buy;
                if (local_in.rank_up) pending_guest_in.rank_up = local_in.rank_up;
                if (local_in.aug_pick) pending_guest_in.aug_pick = local_in.aug_pick;
                if (local_in.attr_up) pending_guest_in.attr_up = local_in.attr_up;
                if (local_in.slot_code >= 0) pending_guest_in.slot_code = local_in.slot_code;

                float alen = std::hypot(pending_guest_in.aim_x, pending_guest_in.aim_y);
                float ax = alen > 0.01f ? pending_guest_in.aim_x / alen : 0.0f;
                float ay = alen > 0.01f ? pending_guest_in.aim_y / alen : 0.0f;
                bool has_act = pending_guest_in.dash || pending_guest_in.skill || pending_guest_in.ult ||
                               pending_guest_in.potion || pending_guest_in.door || pending_guest_in.sell_junk ||
                               pending_guest_in.spell != 0 || pending_guest_in.staff_spell != 0 ||
                               pending_guest_in.buy != 0 || pending_guest_in.rank_up != 0 ||
                               pending_guest_in.aug_pick != 0 || pending_guest_in.attr_up != 0 ||
                               pending_guest_in.slot_code >= 0;
                bool aim_changed = pending_guest_in.attack && (std::fabs(ax - sent_ax) > 0.06f || std::fabs(ay - sent_ay) > 0.06f);
                bool changed = (std::fabs(pending_guest_in.dx - sent_dx) > 0.01f) ||
                               (std::fabs(pending_guest_in.dy - sent_dy) > 0.01f) ||
                               (pending_guest_in.attack != sent_atk) ||
                               (pending_guest_in.run != sent_run) ||
                               aim_changed || has_act;
                sync_acc += dt;
                if (changed || sync_acc >= NET_SYNC_INTERVAL) {
                    sync_acc = 0.0f;
                    sent_dx = pending_guest_in.dx;
                    sent_dy = pending_guest_in.dy;
                    sent_ax = ax;
                    sent_ay = ay;
                    sent_atk = pending_guest_in.attack;
                    sent_run = pending_guest_in.run;
                    queue_msg(server, build_bin_input(pending_guest_in));
                    flush_tx(server);
                    clear_one_shot(pending_guest_in);
                }
            }
        }
    }
}

// ---------- addresses (port: main.gd _my_addresses, clean_addr, _join_go) ----------
namespace {
std::string lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}
bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
bool has(const std::string& s, const char* p) { return s.find(p) != std::string::npos; }
} // namespace

std::string net_addr_label(const std::string& iface_name, const std::string& ip) {
    std::string nm = lower(iface_name);
    if (starts(nm, "lo") || has(nm, "loopback") || has(nm, "docker") || has(nm, "veth") || has(nm, "virbr") ||
        has(nm, "podman") || starts(nm, "br-"))
        return "";
    if (ip.empty() || has(ip, ":") || starts(ip, "127.") || starts(ip, "169.254.")) return "";
    if (starts(nm, "zt") || has(nm, "zerotier")) return "ZeroTier";
    if (has(nm, "radmin") || starts(ip, "26.")) return "Radmin VPN";
    if (has(nm, "hamachi") || starts(nm, "ham")) return "Hamachi";
    if (has(nm, "tailscale")) return "Tailscale";
    return "LAN";
}

std::vector<NetAddr> net_local_addresses() {
    std::vector<NetAddr> out;
    auto add = [&](const std::string& name, const std::string& ip) {
        std::string lbl = net_addr_label(name, ip);
        if (lbl.empty()) return;
        for (const NetAddr& a : out) if (a.ip == ip) return;
        out.push_back({ip, lbl});
    };
#ifdef _WIN32
    wsa_init(); // no interface names here: the address alone tells a Radmin VPN one (26.x)
    char host[256] = {};
    if (gethostname(host, sizeof host) == 0) {
        addrinfo hints{}, *res = nullptr;
        hints.ai_family = AF_INET;
        if (getaddrinfo(host, nullptr, &hints, &res) == 0) {
            for (addrinfo* p = res; p; p = p->ai_next) {
                char buf[INET_ADDRSTRLEN] = {};
                inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(p->ai_addr)->sin_addr, buf, sizeof buf);
                add("", buf);
            }
            freeaddrinfo(res);
        }
    }
#else
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) == 0) {
        for (ifaddrs* p = list; p; p = p->ifa_next) {
            if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET || !p->ifa_name) continue;
            char buf[INET_ADDRSTRLEN] = {};
            inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(p->ifa_addr)->sin_addr, buf, sizeof buf);
            add(p->ifa_name, buf);
        }
        freeifaddrs(list);
    }
#endif
    std::stable_sort(out.begin(), out.end(), [](const NetAddr& a, const NetAddr& b) { return a.label != "LAN" && b.label == "LAN"; });
    if (out.size() > 3) out.resize(3);
    return out;
}

std::string net_clean_addr(const std::string& text) {
    size_t a = text.find_first_not_of(" \t\r\n");
    std::string s = a == std::string::npos ? "" : text.substr(a);
    for (const char* pre : {"https://", "http://", "udp://", "enet://", "tcp://"})
        if (starts(s, pre)) s = s.substr(std::strlen(pre));
    s = s.substr(0, s.find_first_of("\n"));
    a = s.find_first_not_of(" \t\r");
    s = a == std::string::npos ? "" : s.substr(a);
    s = s.substr(0, s.find_first_of(" \t\r/"));
    std::string out;
    for (char c : s)
        if (std::isalnum((unsigned char)c) || c == '.' || c == '-' || c == ':' || c == '_') out += c;
    return out.substr(0, 40);
}

void net_split_addr(const std::string& addr, std::string& ip, uint16_t& port) {
    ip = addr;
    port = NET_DEFAULT_PORT;
    size_t c = addr.find(':');
    if (c == std::string::npos || addr.find(':', c + 1) != std::string::npos) return;
    std::string tail = addr.substr(c + 1);
    if (tail.empty() || tail.find_first_not_of("0123456789") != std::string::npos || tail.size() > 5) return;
    port = (uint16_t)std::clamp(std::atoi(tail.c_str()), 1, 65535);
    ip = addr.substr(0, c);
}
