/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Authoritative LAN Multiplayer (port of net.gd) over non-blocking POSIX TCP sockets.
// Zero external dependencies, no Raylib here.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include "entities.h"

struct World;

#if defined(MRPG_TEST_VERSION) // tests/update_e2e.sh builds a fake newer game
constexpr const char* MRPG_VERSION = MRPG_TEST_VERSION;
#else
constexpr const char* MRPG_VERSION = "7.4.7";
#endif
constexpr uint16_t NET_DEFAULT_PORT = 7777;
constexpr float NET_SYNC_INTERVAL = TICK_DT; // 60 Hz (1:1 with the 60 Hz simulation)
constexpr float NET_RTT_INTERVAL = 1.0f;     // 1 Hz latency probe

struct EnemyNetSnap {
    uint16_t x = 0, y = 0;
    int8_t fx = 0, fy = 0;
    int hp = 0, shd = 0;
    uint16_t flags = 0;
    uint32_t thash = 0;
};

struct NetPeer {
    int fd = -1;
    int pid = 0;
    bool greeted = false;
    bool joined = false; // sent its hero (JOIN): only then is the hero kept in the save when the link drops
    std::string owner;
    std::string name;
    std::string cls = "Warrior";
    std::vector<uint8_t> rx;
    std::vector<uint8_t> tx;
    Input last_in{};
    int rtt_ms = -1;         // last measured round-trip time in ms (-1 = unknown yet)
    uint32_t rtt_seq = 0;    // sequence of in-flight RTT probe
    int64_t rtt_sent_ms = 0; // steady_clock ms when probe was sent (0 = none in flight)
    bool has_snap = false;   // received full SNAP for synced_floor / synced_seed / synced_gen
    int synced_floor = -1;
    uint64_t synced_seed = 0;
    int synced_gen = -1;
    uint64_t my_hud_hash = 0;
    uint64_t my_bag_hash = 0;
    uint64_t tx_total = 0, rx_total = 0; // bytes queued to / read from this link (stats, net_stress)
};

struct NetSession {
    bool is_host = false;
    bool running = false;
    bool connected = false;
    std::string version = MRPG_VERSION;
    std::string local_owner;
    std::string local_name = "Hero";
    std::string local_cls = "Warrior";
    bool auto_join = true;      // true: send JOIN immediately on OK (CLI/tests); false: send HELLO and wait for OFFERS
    bool offers_in = false;     // guest: host replied with OFFERS
    bool picked = false;        // guest: hero picked and entered play
    std::vector<HeroOffer> offers;
    std::string pick_error;
    std::string status;
    std::string error;

    int listen_fd = -1;
    int next_pid = 2;
    int local_pid = 1;          // 1 = host/solo, >= 2 = guest's assigned party pid
    uint16_t port = 0;
    std::vector<NetPeer> peers; // host: connected guests
    NetPeer server{};           // guest: link to host
    float sync_acc = 0.0f;
    float rtt_acc = 0.0f;
    float party_acc = 0.0f;     // host: fixed 60 Hz accumulator for party_input (FPS-independent)
    Input pending_guest_in{};   // guest: latches all 1-frame actions across high-FPS render frames until sent
    float sent_dx = 0.0f, sent_dy = 0.0f;
    float sent_ax = 0.0f, sent_ay = 0.0f;
    bool sent_atk = false, sent_run = false;
    int snapshots_rx = 0;
    size_t last_sync_bytes = 0; // size of the most recent SYNC/SNAP packet sent or received

    // Host delta-tracking state so 60 Hz updates send ultra-compact binary deltas (0 bytes for unchanged/sleeping entities)
    int last_sync_floor = -1;
    uint64_t last_sync_seed = 0;
    int64_t last_sync_tick = -1;
    int last_sync_map_rev = -1;
    int last_floor_kills = -1, last_need_kills = -1;
    uint32_t last_fx_seq = 0, last_float_seq = 0;
    float last_void_t = -1.0f;
    bool last_won = false;
    std::string last_log_line;
    uint64_t last_hero_stats_h = 0, last_hero_mp_h = 0, last_hero_cd_h = 0, last_hero_buff_h = 0;
    uint64_t last_rules_h = 0;
    std::unordered_map<int, uint64_t> last_party_stats_h;
    std::unordered_map<int, uint64_t> last_party_gear_h;
    std::unordered_map<int, EnemyNetSnap> last_enemies;
    std::vector<char> last_sync_tiles;
    std::vector<int> last_sync_eids;
    uint64_t last_sync_items_sig = 0;
    // bytes of each part of the SYNC packets built so far (stats for net_stress): 0 world+heroes, 1 shots,
    // 2 slashes/zones/grounds/minions, 3 floats, 4 tiles, 5 items, 6 enemies
    uint64_t part_bytes[7] = {0, 0, 0, 0, 0, 0, 0};

    ~NetSession() { close(); }

    bool host(uint16_t listen_port = NET_DEFAULT_PORT);
    bool join(const std::string& ip, uint16_t target_port = NET_DEFAULT_PORT);
    void close();

    // Non-blocking network pump: accepts/reads/writes packets, syncs World snapshots.
    void poll(float dt, World& w, const Input& local_in);

    int guest_count() const;
    // Current multiplayer ping in ms (-1 if not running or not yet measured).
    // Guest: RTT to host. Host: always 0.
    int ping_ms() const;

    // port: net.gd send_ping / send_callout. The host applies them at once, a guest asks the host.
    void send_ping(World& w, float x, float y, const std::string& k);
    void send_shout(World& w, const std::string& msg);
    // Guest bag & skills UI actions forwarded authoritatively to host
    void send_bag_act(World& w, const std::string& cmd, int a1 = 0, int a2 = 0, const std::string& s = "");
    // port: net.gd pick / pick_new + slot management for up to 6 saved heroes per guest on a host
    void pick_saved(const std::string& hid);
    void pick_new(const std::string& name, const std::string& cls);
    void delete_saved(const std::string& hid);
};

// the three shouts of the game (controls.gd call1, call2, call3); a guest can send only these
bool net_shout_ok(const std::string& msg);

// An IPv4 address of this PC a friend can reach, with what it is ("LAN", "Radmin VPN", "ZeroTier"...)
struct NetAddr { std::string ip, label; };
// port: main.gd _my_addresses, VPNs first, 3 at most, no loopback, docker or link local ones
std::vector<NetAddr> net_local_addresses();
// the label of one interface address, "" when a friend cannot use it (exposed for the tests)
std::string net_addr_label(const std::string& iface_name, const std::string& ip);
// port: main.gd clean_addr, the first address in pasted text, without links, spaces or paths
std::string net_clean_addr(const std::string& text);
// "26.1.2.3:7777" -> ip and port; a plain address keeps the default port
void net_split_addr(const std::string& addr, std::string& ip, uint16_t& port);
