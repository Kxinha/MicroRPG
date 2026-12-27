// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// LAN Multiplayer (net.gd) loopback handshake/snapshot sync & Updater (updater.gd) semver/manifest/SHA-256.
#include <unistd.h>
#include "../src/core/net.h"
#include "../src/core/save.h"
#include "../src/core/updater.h"
#include "../src/core/world.h"
#include "check.h"

TEST(net_loopback_handshake_and_snapshot_sync) {
    World wh, wg;
    wh.init_game(1001, "Paladin", 7);
    wh.hero.gold = 777;

    NetSession host, guest;
    CHECK(host.host(0)); // ephemeral port
    CHECK(host.port > 0);
    CHECK(guest.join("127.0.0.1", host.port));

    Input in{};
    for (int i = 0; i < 40 && guest.snapshots_rx == 0; i++) {
        host.poll(0.05f, wh, in);
        guest.poll(0.05f, wg, in);
        usleep(2000);
    }
    CHECK(guest.connected);
    CHECK(host.guest_count() == 1);
    CHECK(guest.snapshots_rx >= 1);
    CHECK(wg.floor_num == 7);
    CHECK(wg.hero.cls == "Paladin");
    CHECK(wg.hero.gold == 777);
    CHECK(wh.party.size() == 1);
    CHECK(wg.party.size() == 1);

    // Multi-hero: up to 6 heroes total, tank Crush intercept, floor gifts & party curse vote
    for (int p = 3; p <= 6; p++) CHECK(wh.party_join(p, "Ally" + std::to_string(p), p == 3 ? "Warrior" : "Mage") == p);
    CHECK(wh.party.size() == 5);
    CHECK(wh.stat("party6") == 1);
    CHECK(wh.party_join(7, "Extra", "Rogue") == -1); // capped at 6 total
    wh.party[1].x = wh.hero.x + 1.0f; wh.party[1].y = wh.hero.y;
    CHECK(wh.party_tank_intercept());
    CHECK(wh.drop_gift_gold(100) == 100);
    CHECK(wh.hero.gold == 677);
    wh.is_safe = true;
    CHECK(wh.curse_vote_start("famine"));
    wh.curse_vote_cast(true); wh.curse_vote_cast(true); wh.curse_vote_cast(true);
    CHECK(wh.curse_has("famine"));

    // Version mismatch is rejected cleanly
    NetSession bad;
    bad.version = "6.0.0";
    CHECK(bad.join("127.0.0.1", host.port));
    World wb;
    for (int i = 0; i < 40 && bad.running; i++) {
        host.poll(0.05f, wh, in);
        bad.poll(0.05f, wb, in);
        usleep(2000);
    }
    CHECK(!bad.connected);
    CHECK(bad.error.find("Version mismatch") != std::string::npos);
}

// port: net.gd req_ping / req_callout over the link, and a dropped friend kept for the save
TEST(net_guest_pings_shouts_and_is_kept_when_it_drops) {
    World wh, wg;
    wh.init_game(1002, "Warrior", 3);
    NetSession host, guest;
    CHECK(host.host(0));
    guest.local_name = "Lyra"; guest.local_cls = "Mage";
    CHECK(guest.join("127.0.0.1", host.port));
    Input in{};
    auto pump = [&](int n) {
        for (int i = 0; i < n; i++) { host.poll(0.05f, wh, in); guest.poll(0.05f, wg, in); usleep(2000); }
    };
    for (int i = 0; i < 60 && !(wh.party.size() == 1 && wh.party[0].name == "Lyra"); i++) pump(1);
    CHECK(wh.party.size() == 1 && wh.party[0].name == "Lyra" && wh.party[0].cls == "Mage");
    guest.send_ping(wg, wh.hero.x + 2, wh.hero.y, "foe");
    guest.send_shout(wg, "Boss here");
    guest.send_shout(wg, "free gold at my place"); // only the three shouts of the game travel
    CHECK(wg.pings.empty()); // a guest only asks, the host decides
    for (int i = 0; i < 40 && wh.pings.empty(); i++) pump(1);
    CHECK(wh.pings.size() == 1 && wh.pings[0].k == "foe" && wh.pings[0].nm == "Lyra");
    CHECK(wh.log_line == "[Lyra]: Boss here");
    for (int i = 0; i < 40 && wg.pings.empty(); i++) pump(1);
    CHECK(wg.pings.size() == 1); // back to the guest in the next snapshot
    host.send_ping(wh, wh.hero.x, wh.hero.y + 1, "go"); // the host marks at once
    CHECK(wh.pings.size() == 2 && wh.pings[1].pid == 1);
    guest.close();
    for (int i = 0; i < 40 && !wh.party.empty(); i++) pump(1);
    CHECK(wh.party.empty());
    CHECK(wh.party_away.size() == 1 && wh.party_away[0].name == "Lyra");
}

TEST(updater_semver_manifest_and_sha256) {
    CHECK(version_cmp("7.0.0", "7.0.0") == 0);
    CHECK(version_cmp("7.0.1", "7.0.0") > 0);
    CHECK(version_cmp("6.9.9", "7.0.0") < 0);

    UpdateManifest m;
    CHECK(parse_update_manifest(R"({"version":"7.1.0","min_build":2,"pack":"patch.zip","sha256":"abc"})", m));
    CHECK(m.version == "7.1.0");
    CHECK(updater_kind("7.1.0", 2, m) == "none");
    CHECK(updater_kind("7.0.0", 2, m) == "pack");
    CHECK(updater_kind("7.0.0", 1, m) == "build");

    // NIST FIPS 180-4 SHA-256 test vectors
    CHECK(sha256_hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256_hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

// port: main.gd _my_addresses labels, clean_addr and the "ip:port" of _join_go
TEST(net_addresses_for_friends_and_pasted_addresses) {
    CHECK(net_addr_label("lo", "127.0.0.1").empty());
    CHECK(net_addr_label("docker0", "172.17.0.1").empty());
    CHECK(net_addr_label("podman1", "10.88.0.1").empty());
    CHECK(net_addr_label("enp5s0", "169.254.3.3").empty());
    CHECK(net_addr_label("enp5s0", "192.168.0.20") == "LAN");
    CHECK(net_addr_label("ztks5abc", "10.147.17.4") == "ZeroTier");
    CHECK(net_addr_label("Radmin VPN", "26.10.20.30") == "Radmin VPN");
    CHECK(net_addr_label("", "26.10.20.30") == "Radmin VPN");
    CHECK(net_addr_label("tailscale0", "100.64.1.2") == "Tailscale");
    std::vector<NetAddr> mine = net_local_addresses();
    CHECK(mine.size() <= 3);
    for (const NetAddr& a : mine) CHECK(a.ip.rfind("127.", 0) != 0 && !a.label.empty());

    CHECK(net_clean_addr("  26.1.2.3  ") == "26.1.2.3");
    CHECK(net_clean_addr("https://26.1.2.3:7777/play\nsecond line") == "26.1.2.3:7777");
    CHECK(net_clean_addr("26.1.2.3 is my ip") == "26.1.2.3");
    CHECK(net_clean_addr("") == "");
    std::string ip; uint16_t port = 0;
    net_split_addr("26.1.2.3:7780", ip, port);
    CHECK(ip == "26.1.2.3" && port == 7780);
    net_split_addr("192.168.0.9", ip, port);
    CHECK(ip == "192.168.0.9" && port == NET_DEFAULT_PORT);
    net_split_addr("mypc.local:abc", ip, port);
    CHECK(ip == "mypc.local:abc" && port == NET_DEFAULT_PORT);
}

// port: main.gd soft_gpu, Auto graphics start on Low when the processor paints every pixel
TEST(auto_graphics_knows_a_software_gpu) {
    CHECK(soft_gpu("Mesa llvmpipe (LLVM 19.1.7, 256 bits)"));
    CHECK(soft_gpu("Microsoft Basic Render Driver"));
    CHECK(soft_gpu("Google SwiftShader"));
    CHECK(soft_gpu("Mesa softpipe"));
    CHECK(!soft_gpu("NVIDIA Corporation NVIDIA GeForce RTX 4070/PCIe/SSE2"));
    CHECK(!soft_gpu("AMD Radeon RX 6600 (radeonsi, navi23, LLVM 19.1.7, DRM 3.61)"));
    CHECK(!soft_gpu(""));
}

TEST(net_loopback_measures_rtt_ping) {
    World wh, wg;
    wh.init_game(1003, "Rogue", 1);
    NetSession host, guest;
    CHECK(host.ping_ms() == -1);
    CHECK(guest.ping_ms() == -1);
    CHECK(host.host(0));
    CHECK(host.ping_ms() == 0);
    CHECK(guest.join("127.0.0.1", host.port));

    Input in{};
    for (int i = 0; i < 60 && (guest.ping_ms() < 0 || wh.party.empty() || wh.party[0].ping_ms < 0); i++) {
        host.poll(0.05f, wh, in);
        guest.poll(0.05f, wg, in);
        usleep(2000);
    }
    CHECK(guest.connected);
    CHECK(guest.ping_ms() >= 0 && guest.ping_ms() < 1000);
    CHECK(host.ping_ms() == 0); // host's own ping is always 0, even with guests connected
    CHECK(!wh.party.empty() && wh.party[0].ping_ms >= 0 && wh.party[0].ping_ms < 1000); // guest RTT still tracked
}

TEST(net_high_floor_delta_sync_is_compact_and_accurate) {
    World wh, wg;
    wh.init_game(675, "Mage", 999); // Floor 999 Void: 320x220 map, 1,300+ enemies
    CHECK(wh.enemies.size() > 1000);
    size_t full_bytes = save_text(wh).size();
    CHECK(full_bytes > 500000); // full Floor 999 JSON SNAP is >500 KB (often ~1.5 MB!)

    NetSession host, guest;
    CHECK(host.host(0));
    CHECK(guest.join("127.0.0.1", host.port));

    Input in{};
    for (int i = 0; i < 120 && guest.snapshots_rx < 1; i++) {
        host.poll(0.01f, wh, in);
        guest.poll(0.01f, wg, in);
        usleep(2000);
    }
    CHECK(guest.snapshots_rx >= 1);
    CHECK(wg.floor_num == 999);
    CHECK(wg.enemies.size() == wh.enemies.size());

    // Mutate world (hero moves, enemy killed, tile changes) and sync via compact binary DELTA
    wh.hero.gold += 500;
    int removed_id = wh.enemies.back().id;
    size_t prev_enemies = wh.enemies.size();
    wh.enemies.pop_back();
    int bx = std::clamp((int)wh.hero.x, 1, wh.map.w - 2);
    int by = std::clamp((int)wh.hero.y, 1, wh.map.h - 2);
    wh.map.set(bx, by, tile::BRAZIER_LIT);

    int prev_rx = guest.snapshots_rx;
    for (int i = 0; i < 60 && guest.snapshots_rx == prev_rx; i++) {
        host.poll(0.05f, wh, in);
        guest.poll(0.05f, wg, in);
        usleep(2000);
    }
    CHECK(guest.snapshots_rx > prev_rx);
    size_t delta_bytes = guest.last_sync_bytes;
    std::printf("  [F999 net] full SNAP=%zu B vs compact SYNC=%zu B (%.1fx smaller)\n",
                full_bytes, delta_bytes, (double)full_bytes / (double)std::max<size_t>(1, delta_bytes));
    CHECK(delta_bytes < full_bytes / 50); // >50x smaller than full JSON SNAP!
    CHECK(wg.hero.gold == wh.hero.gold);
    CHECK(wg.enemies.size() == prev_enemies - 1);
    bool found_removed = false;
    for (const Enemy& e : wg.enemies) if (e.id == removed_id) found_removed = true;
    CHECK(!found_removed);
    CHECK(wg.map.at(bx, by) == tile::BRAZIER_LIT);
}

TEST(net_six_players_void_floor_999_packet_exchange) {
    World wh;
    wh.init_game(675, "Warrior", 999);
    // Place host in the boss room with infinite HP, like --boss --god
    wh.hero.hp = wh.hero.max_hp = 999999;
    for (const Enemy& e : wh.enemies) {
        if (!e.boss) continue;
        for (float a = 0; a < 6.3f; a += 0.3f) {
            float x = e.x + std::cos(a) * 4.0f, y = e.y + std::sin(a) * 4.0f;
            if (wh.can_stand(x, y) && wh.has_los(x, y, e.x, e.y)) { wh.hero.x = x; wh.hero.y = y; break; }
        }
        break;
    }

    NetSession host;
    CHECK(host.host(0));
    const char* names[5] = {"Lyra", "Kael", "Vex", "Bram", "Sera"};
    const char* classes[5] = {"Mage", "Paladin", "Rogue", "Ranger", "Cleric"};
    NetSession guests[5];
    World wg[5];
    for (int i = 0; i < 5; i++) {
        guests[i].local_name = names[i];
        guests[i].local_cls = classes[i];
        CHECK(guests[i].join("127.0.0.1", host.port));
    }

    Input host_in{};
    auto pump_all = [&](float dt) {
        host.poll(dt, wh, host_in);
        for (int i = 0; i < 5; i++) {
            Input gi{};
            gi.dx = (i % 2 == 0) ? 0.5f : -0.5f;
            gi.attack = (wh.tick_n % 3 == 0);
            guests[i].poll(dt, wg[i], gi);
        }
    };

    // Handshake: wait until all 5 guests joined and got their initial full SNAP
    for (int step = 0; step < 200; step++) {
        pump_all(0.01f);
        bool all_ready = (host.guest_count() == 5 && wh.party.size() == 5);
        for (int i = 0; i < 5; i++) if (guests[i].snapshots_rx < 1 || guests[i].ping_ms() < 0) all_ready = false;
        if (all_ready) break;
        usleep(2000);
    }
    CHECK(host.guest_count() == 5);
    CHECK(wh.party.size() == 5);
    size_t full_snap_b = save_text(wh).size();

    // Send pings & shouts from guests
    guests[0].send_ping(wg[0], wh.hero.x + 1.5f, wh.hero.y, "foe");
    guests[1].send_shout(wg[1], "Boss here");

    // Simulate 60 ticks (1 second = 60 Hz delta syncs across all 6 players in combat!)
    size_t delta_sum = 0, delta_cnt = 0;
    bool seen_shout = false;
    int rx_before[5];
    for (int i = 0; i < 5; i++) rx_before[i] = guests[i].snapshots_rx;

    for (int t = 0; t < 60; t++) {
        wh.hero.alive = true; wh.hero.hp = wh.hero.max_hp;
        for (PartyHero& ph : wh.party) { ph.alive = true; ph.hp = ph.max_hp; }
        wh.tick(host_in);
        pump_all(TICK_DT);
        if (wh.log_line == "[Kael]: Boss here") seen_shout = true;
        delta_sum += host.last_sync_bytes; delta_cnt++;
        usleep(1000);
    }
    // Flush final packets
    for (int i = 0; i < 15; i++) { pump_all(0.01f); usleep(1000); }

    size_t avg_delta = delta_cnt ? delta_sum / delta_cnt : 0;
    int min_rx_gain = 9999;
    int max_ping = 0;
    for (int i = 0; i < 5; i++) {
        min_rx_gain = std::min(min_rx_gain, guests[i].snapshots_rx - rx_before[i]);
        max_ping = std::max(max_ping, guests[i].ping_ms());
        CHECK(wg[i].party.size() == 5);
        CHECK(wg[i].floor_num == 999);
        CHECK(wg[i].pings.size() >= 1);
    }
    std::printf("  [6P F999 Void] SNAP=%zu B | avg SYNC=%zu B (%.1fx smaller) | 5 guests 60Hz=%.1f KB/s total | rx/guest=%d pkts/s | max_ping=%d ms\n",
                full_snap_b, avg_delta, (double)full_snap_b / (double)std::max<size_t>(1, avg_delta),
                (double)avg_delta * 60.0 * 5.0 / 1024.0, min_rx_gain, max_ping);
    CHECK(min_rx_gain >= 50);
    CHECK(avg_delta < full_snap_b / 400); // >400x smaller than old full SNAP!
    CHECK(host.ping_ms() == 0);
    CHECK(seen_shout);
}

TEST(net_guest_hero_offers_six_slots_continue_new_and_delete) {
    World wh;
    wh.init_game(2026, "Warrior", 12);

    NetSession host;
    CHECK(host.host(0));

    Input in{};
    const char* classes[6] = {"Mage", "Paladin", "Rogue", "Ranger", "Cleric", "Warrior"};
    // Guest "player-kx" creates 6 heroes across 6 sessions; each is saved on the host without overwriting earlier ones.
    for (int i = 0; i < 6; i++) {
        World wg;
        NetSession g;
        g.auto_join = false;
        g.local_owner = "player-kx";
        g.local_name = "Kxinha";
        CHECK(g.join("127.0.0.1", host.port));
        for (int k = 0; k < 60 && !g.offers_in; k++) {
            host.poll(0.05f, wh, in);
            g.poll(0.05f, wg, in);
            usleep(1500);
        }
        CHECK(g.offers_in);
        CHECK((int)g.offers.size() == i);
        g.pick_new("Kxinha", classes[i]);
        for (int k = 0; k < 60 && !(g.picked && g.snapshots_rx >= 1); k++) {
            host.poll(0.05f, wh, in);
            g.poll(0.05f, wg, in);
            usleep(1500);
        }
        CHECK(g.picked && g.snapshots_rx >= 1);
        CHECK(wh.party.size() == 1 && wh.party[0].cls == classes[i]);
        // Give each hero distinct progress so we can verify exact restoration later
        wh.party[0].lv = 10 + i * 3;
        wh.party[0].gold = 500 * (i + 1);
        wh.party[0].best_fl = 12 + i * 2;
        g.close();
        for (int k = 0; k < 40 && !wh.party.empty(); k++) {
            host.poll(0.05f, wh, in);
            usleep(1500);
        }
        CHECK(wh.party.empty());
        CHECK((int)wh.party_away.size() == i + 1);
    }

    // Persist and reload host world save: all 6 guest heroes + owner/hid/gold/best_fl survive!
    std::string saved = save_text(wh);
    World wh2;
    CHECK(load_text(saved, wh2));
    CHECK(wh2.party_away.size() == 6);
    wh = std::move(wh2);

    // Another player sees 0 offers (strict per-player isolation)
    {
        World wg_other;
        NetSession g_other;
        g_other.auto_join = false;
        g_other.local_owner = "player-other";
        g_other.local_name = "OtherGuy";
        CHECK(g_other.join("127.0.0.1", host.port));
        for (int k = 0; k < 60 && !g_other.offers_in; k++) {
            host.poll(0.05f, wh, in);
            g_other.poll(0.05f, wg_other, in);
            usleep(1500);
        }
        CHECK(g_other.offers_in && g_other.offers.empty());
        g_other.close();
        for (int k = 0; k < 20; k++) { host.poll(0.05f, wh, in); usleep(1000); }
    }

    // "player-kx" reconnects: sees all 6 heroes sorted by level desc, cannot create a 7th, can delete 1, and continues #1!
    World wg;
    NetSession g;
    g.auto_join = false;
    g.local_owner = "player-kx";
    g.local_name = "Kxinha";
    CHECK(g.join("127.0.0.1", host.port));
    for (int k = 0; k < 60 && !g.offers_in; k++) {
        host.poll(0.05f, wh, in);
        g.poll(0.05f, wg, in);
        usleep(1500);
    }
    CHECK(g.offers_in && g.offers.size() == 6);
    CHECK(g.offers[0].cls == "Warrior" && g.offers[0].lv == 25 && g.offers[0].gold == 3000 && g.offers[0].fl == 22);

    // 7th hero is refused cleanly (capped at 6 slots)
    g.pick_new("Kxinha", "Summoner");
    for (int k = 0; k < 40 && g.pick_error.empty(); k++) {
        host.poll(0.05f, wh, in);
        g.poll(0.05f, wg, in);
        usleep(1500);
    }
    CHECK(!g.picked);
    CHECK(g.pick_error.find("6") != std::string::npos);

    // Delete lowest-level hero slot -> host immediately sends refreshed 5 offers
    std::string del_hid = g.offers.back().hid;
    g.delete_saved(del_hid);
    for (int k = 0; k < 40 && g.offers.size() == 6; k++) {
        host.poll(0.05f, wh, in);
        g.poll(0.05f, wg, in);
        usleep(1500);
    }
    CHECK(g.offers.size() == 5);
    CHECK(wh.party_away.size() == 5);

    // Continue top saved hero -> restored with exact level/gold/floor, other 4 stay safely in party_away
    std::string cont_hid = g.offers[0].hid;
    g.pick_saved(cont_hid);
    for (int k = 0; k < 60 && !(g.picked && g.snapshots_rx >= 1); k++) {
        host.poll(0.05f, wh, in);
        g.poll(0.05f, wg, in);
        usleep(1500);
    }
    CHECK(g.picked && g.snapshots_rx >= 1);
    CHECK(wh.party.size() == 1);
    CHECK(wh.party[0].cls == "Warrior" && wh.party[0].lv == 25 && wh.party[0].gold == 3000 && wh.party[0].best_fl == 22);
    CHECK(wh.party_away.size() == 4);
}

TEST(net_high_fps_guest_input_is_immediate_and_never_dropped) {
    World wh, wg;
    wh.init_game(2027, "Warrior", 1);
    NetSession host, guest;
    CHECK(host.host(0));
    guest.local_name = "Lyra"; guest.local_cls = "Mage";
    CHECK(guest.join("127.0.0.1", host.port));

    Input idle{};
    for (int i = 0; i < 60 && !(wh.party.size() == 1 && guest.snapshots_rx >= 1); i++) {
        host.poll(0.05f, wh, idle);
        guest.poll(0.05f, wg, idle);
        usleep(1500);
    }
    CHECK(wh.party.size() == 1);
    wh.party[0].hp = 1;
    wh.party[0].pot = 2;
    float start_x = wh.party[0].x;

    // Simulate 3000 FPS (dt = 0.000333s): 1-frame potion press on frame 7 must NOT be dropped and must heal once!
    const float dt3000 = 1.0f / 3000.0f;
    for (int f = 0; f < 150; f++) { // 50 ms total (3 ticks at 60 Hz)
        Input gi{};
        gi.dx = 1.0f;
        if (f == 7) gi.potion = true; // 1 single render frame at 3000 FPS!
        guest.poll(dt3000, wg, gi);
        host.poll(dt3000, wh, idle);
        if (f % 10 == 0) usleep(500);
    }
    CHECK(wh.party[0].pot == 1); // potion registered immediately and exactly once (never dropped, never doubled)
    CHECK(wh.party[0].hp > 1);
    // Movement over 50ms at 3.6 tiles/s should be ~0.18 tiles (NOT 50x faster from 3000 FPS!)
    CHECK(std::fabs(wh.party[0].x - start_x) < 1.0f);
}

TEST(net_guest_60hz_full_abilities_and_compact_delta) {
    World wh, wg;
    wh.init_game(2028, "Mage", 1);
    wh.enemies.clear();
    wh.map.reset(30, 11, tile::WALL);
    for (int y = 1; y < 10; y++) for (int x = 1; x < 29; x++) wh.map.set(x, y, tile::FLOOR);
    wh.hero.x = 4.5f; wh.hero.y = 5.5f;
    wh.dark = true;
    wh.is_safe = false;
    wh.explored.clear();
    wh.vis_key.clear();
    wh.refresh_visibility();

    NetSession host, guest;
    CHECK(host.host(0));
    guest.local_name = "Kxinha"; guest.local_cls = "Mage";
    CHECK(guest.join("127.0.0.1", host.port));

    Input idle{};
    for (int i = 0; i < 60 && !(wh.party.size() == 1 && guest.snapshots_rx >= 1 && wg.party.size() == 1 && wg.party[0].full_init); i++) {
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
        usleep(1500);
    }
    CHECK(wh.party.size() == 1 && wg.party.size() == 1 && wg.party[0].full_init);

    // 60 Hz direct sync: moving host updates guest immediately with no interpolation lag
    wh.hero.x += 2.0f;
    wh.tick(idle);
    host.poll(TICK_DT, wh, idle);
    usleep(3000);
    guest.poll(TICK_DT, wg, idle);
    CHECK(std::fabs(wg.hero.x - wh.hero.x) < 0.05f);
    // Compact delta: idle tick with no enemy movement is tiny (< 120 bytes!)
    wh.tick(idle);
    host.poll(TICK_DT, wh, idle);
    CHECK(host.last_sync_bytes < 120);

    // Guest Dash (SHIFT) + Class Skill (E: Arcane Nova) + Door (R) + Attribute spend (T) all work via binary BI/ACT!
    wh.party[0].x = 12.5f; wh.party[0].y = 5.5f;
    wh.party_ensure_full(wh.party[0]);
    wh.party[0].full.tp = 2;
    float sta0 = wh.party[0].full.sta;
    float mp0 = wh.party[0].full.mp;
    Input cast{}; cast.dx = 1.0f; cast.dash = true; cast.skill = true;
    guest.poll(TICK_DT, wg, cast);
    guest.send_bag_act(wg, "attr", 0);
    for (int i = 0; i < 20; i++) {
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
        usleep(1500);
    }
    CHECK(wh.party[0].full.sta < sta0);        // Dash consumed stamina & moved
    CHECK(wh.party[0].full.skill_cd > 0.0f);   // Class skill (E) fired on host
    CHECK(wh.party[0].full.mp < mp0);          // Mage Arcane Nova spent mana
    CHECK(wh.party[0].full.at[0] == 1);        // Attribute spent via ACT
    CHECK(wg.party[0].full.skill_cd > 0.0f);   // Guest HUD synced via MY packet!
    CHECK(wg.party[0].full.at[0] == 1);

    // Guest picks up shared gold coins from the floor without stealing them from Host (and owner/mask sync via SYNC)
    int g0 = wh.party[0].gold;
    int hg0 = wh.hero.gold;
    wh.items.push_back({'$', wh.party[0].x, wh.party[0].y, 42});
    for (int i = 0; i < 10 && wh.party[0].gold == g0; i++) {
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
        usleep(1000);
    }
    CHECK(wh.party[0].gold == g0 + 42);
    CHECK(wg.party[0].gold == g0 + 42);
    // Shared coin stays available for Host (with guest's taken bit synced) until Host picks it up too!
    bool guest_bit_synced = false;
    for (const Item& it : wg.items)
        if (it.k == '$' && it.v == 42 && wg.item_taken(it, wh.party[0].pid)) guest_bit_synced = true;
    CHECK(guest_bit_synced);
    wh.hero.x = wh.party[0].x; wh.hero.y = wh.party[0].y;
    wh.tick(idle);
    CHECK(wh.hero.gold == hg0 + 42);

    // Guest placed in dark area far from host reveals fog of war & opens closed door
    wh.map.set(22, 5, tile::DOOR);
    wh.party[0].x = 21.5f; wh.party[0].y = 5.5f;
    wh.refresh_visibility();
    CHECK(wh.is_visible(21, 5) && wh.is_visible(22, 5) && !wh.is_visible(23, 5));
    Input open_d{}; open_d.door = true;
    guest.poll(TICK_DT, wg, open_d);
    for (int i = 0; i < 40 && !(wh.map.at(22, 5) == tile::DOOR_OPEN && wg.map.at(22, 5) == tile::DOOR_OPEN); i++) {
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
        usleep(1500);
    }
    CHECK(wh.map.at(22, 5) == tile::DOOR_OPEN);
    CHECK(wg.map.at(22, 5) == tile::DOOR_OPEN);
    CHECK(wh.is_visible(23, 5) && wh.is_explored(23, 5));
    CHECK(wg.is_visible(21, 5) && wg.is_visible(23, 5) && wg.is_explored(23, 5));
}

TEST(net_guest_stairs_runes_sanctuary_and_floor_transition) {
    // 1. Floor 25 with an unlit Rune blocking stairs: guest charges rune, slays wardens, and enters stairs -> Floor 26!
    World wh, wg;
    wh.init_game(4242, "Warrior", 25);
    wh.enemies.clear();
    wh.floor_kills = wh.need_kills; // only the rune locks stairs now
    if (wh.runes.empty()) wh.runes.push_back(Rune{(float)wh.spawn.x + 1.5f, (float)wh.spawn.y + 0.5f, 0, 0.0f});
    wh.runes.resize(1);
    wh.runes[0].st = 0; wh.runes[0].chg = 0.0f;
    CHECK(!wh.stairs_unlocked());

    NetSession host, guest;
    CHECK(host.host(0));
    guest.local_name = "Kxinha"; guest.local_cls = "Mage";
    CHECK(guest.join("127.0.0.1", host.port));

    Input idle{};
    for (int i = 0; i < 60 && !(wh.party.size() == 1 && wg.party.size() == 1 && wg.party[0].full_init); i++) {
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
        usleep(1500);
    }
    CHECK(wh.party.size() == 1 && wg.party.size() == 1 && wg.party[0].full_init);

    // Move guest onto the rune (host stays far away) and tick 1.6s -> guest wakes wardens!
    wh.hero.x = (float)wh.spawn.x + 0.5f; wh.hero.y = (float)wh.spawn.y + 0.5f;
    wh.party[0].x = wh.runes[0].x; wh.party[0].y = wh.runes[0].y;
    wh.party_ensure_full(wh.party[0]);
    for (int i = 0; i < 100 && wh.runes[0].st == 0; i++) {
        wh.tick(idle);
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
    }
    CHECK(wh.runes[0].st == 1); // Guest woke the rune wardens!
    // Clear wardens -> rune lights -> stairs unlock!
    wh.enemies.clear();
    wh.tick(idle);
    CHECK(wh.runes[0].st == 2);
    CHECK(wh.stairs_unlocked());

    // Place guest 1 tile left of stairs and walk right onto stairs via real guest input!
    int sx = wh.stairs.x, sy = wh.stairs.y;
    float gx0 = (float)sx - 0.55f, gy0 = (float)sy + 0.5f;
    if (!wh.can_stand(gx0, gy0)) gx0 = (float)sx + 0.5f;
    wh.party[0].x = gx0; wh.party[0].y = gy0;
    wh.party_ensure_full(wh.party[0]);
    Input walk_r{}; walk_r.dx = 1.0f;
    int prev_snaps = guest.snapshots_rx;
    for (int i = 0; i < 40 && !(wh.floor_num == 26 && wg.floor_num == 26); i++) {
        guest.poll(TICK_DT, wg, walk_r);
        wh.tick(idle);
        host.poll(TICK_DT, wh, idle);
        usleep(1500);
    }
    CHECK(wh.floor_num == 26);
    CHECK(wg.floor_num == 26);
    CHECK(guest.snapshots_rx > prev_snaps);
    CHECK(wg.party.size() == 1);
    CHECK(!wg.map.solid((int)wg.party[0].x, (int)wg.party[0].y));

    // 2. Sanctuary (Floor 10): guest binds a Curse (live SYNC), buys shop upgrade (MY sync),
    //    both guest & host buy their own copy of the same Market pedestal, then guest takes stairs -> Floor 11!
    wh.floor_num = 10;
    wh.gen_floor();
    CHECK(wh.is_safe);
    wh.hero.gold = 999999;
    wh.party[0].gold = 999999;
    wh.party_ensure_full(wh.party[0]);
    for (int i = 0; i < 30 && wg.floor_num != 10; i++) {
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
        usleep(1500);
    }
    CHECK(wg.floor_num == 10 && wg.is_safe);

    // Find a Curse sigil 'K' and let guest propose it with R -> starts party vote (must not bind unilaterally)
    Item sigil{};
    for (const Item& it : wh.items) if (it.k == 'K') { sigil = it; break; }
    CHECK(sigil.k == 'K');
    wh.party[0].x = sigil.x; wh.party[0].y = sigil.y;
    wh.party_ensure_full(wh.party[0]);
    Input press_r{}; press_r.door = true;
    guest.poll(TICK_DT, wg, press_r);
    for (int i = 0; i < 30 && !wg.curse_vote.active; i++) {
        wh.tick(idle);
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
        usleep(1500);
    }
    CHECK(wh.curse_vote.active && wg.curse_vote.active && wh.curses.empty());
    // Host votes Yes -> curse binds and syncs immediately to guest without floor change
    host.send_bag_act(wh, "vote", 1);
    for (int i = 0; i < 30 && wg.curses.empty(); i++) {
        wh.tick(idle);
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
        usleep(1500);
    }
    CHECK(!wh.curses.empty());
    CHECK(wg.curses.size() == wh.curses.size());
    CHECK(wg.curses[0] == wh.curses[0]);

    // Guest buys shop slot 1 (+2 ATK) -> u_atk syncs to guest via MY
    int atk0 = wh.party[0].atk;
    Input buy1{}; buy1.buy = 1;
    guest.poll(TICK_DT, wg, buy1);
    for (int i = 0; i < 30 && wg.party[0].full.u_atk == 0; i++) {
        wh.tick(idle);
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
        usleep(1500);
    }
    CHECK(wh.party[0].atk == atk0 + 2);
    CHECK(wg.party[0].full.u_atk == 1);

    // Per-hero Market pedestal: guest buys a pedestal, host can STILL buy their own copy!
    size_t mkt_idx = wh.items.size();
    for (size_t i = 0; i < wh.items.size(); i++)
        if (wh.items[i].k == 'M' && wh.items[i].mk.empty()) { mkt_idx = i; break; }
    CHECK(mkt_idx < wh.items.size());
    wh.party[0].x = wh.items[mkt_idx].x; wh.party[0].y = wh.items[mkt_idx].y;
    wh.party_ensure_full(wh.party[0]);
    guest.poll(TICK_DT, wg, press_r);
    for (int i = 0; i < 30 && !wh.market_bought(wh.items[mkt_idx], wh.party[0].pid); i++) {
        wh.tick(idle);
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
        usleep(1500);
    }
    CHECK(wh.market_bought(wh.items[mkt_idx], wh.party[0].pid));
    CHECK(!wh.market_bought(wh.items[mkt_idx], 1)); // Host has NOT bought their copy yet
    wh.hero.x = wh.items[mkt_idx].x; wh.hero.y = wh.items[mkt_idx].y;
    wh.use_market();
    CHECK(wh.market_bought(wh.items[mkt_idx], 1)); // Host bought their own copy too!

    // Guest walks onto Sanctuary stairs -> BOTH advance to Floor 11!
    wh.party[0].x = (float)wh.stairs.x - 0.55f;
    wh.party[0].y = (float)wh.stairs.y + 0.5f;
    wh.party_ensure_full(wh.party[0]);
    for (int i = 0; i < 40 && !(wh.floor_num == 11 && wg.floor_num == 11); i++) {
        guest.poll(TICK_DT, wg, walk_r);
        wh.tick(idle);
        host.poll(TICK_DT, wh, idle);
        usleep(1500);
    }
    CHECK(wh.floor_num == 11);
    CHECK(wg.floor_num == 11);
}

TEST(net_coop_revive_host_down_spells_minions_boss_void) {
    // Open test arena for co-op revive, host-down ticking, party spells, minions/shots ownership, boss zones & Void pulse
    World wh, wg;
    wh.init_game(5151, "Cleric", 1);
    wh.enemies.clear();
    wh.map.reset(30, 14, tile::WALL);
    for (int y = 1; y < 13; y++) for (int x = 1; x < 29; x++) wh.map.set(x, y, tile::FLOOR);
    wh.hero.x = 5.5f; wh.hero.y = 6.5f;
    wh.is_safe = false;

    NetSession host, guest;
    CHECK(host.host(0));
    guest.local_name = "Ally"; guest.local_cls = "Summoner";
    CHECK(guest.join("127.0.0.1", host.port));

    Input idle{};
    for (int i = 0; i < 60 && !(wh.party.size() == 1 && wg.party.size() == 1 && wg.party[0].full_init); i++) {
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
        usleep(1500);
    }
    CHECK(wh.party.size() == 1 && wg.party.size() == 1);

    // 1. Host dies while Guest is alive: simulation keeps ticking and Guest revives Host by standing near for 2.5s!
    wh.hero.alive = false; wh.hero.hp = 0; wh.hero.rev_t = 0.0f;
    wh.party[0].x = wh.hero.x + 0.5f; wh.party[0].y = wh.hero.y;
    wh.party_ensure_full(wh.party[0]);
    bool saw_rev_sync = false;
    for (int i = 0; i < 165 && !wh.hero.alive; i++) {
        wh.tick(idle);
        host.poll(TICK_DT, wh, idle);
        if (i % 5 == 0) {
            usleep(1000);
            guest.poll(TICK_DT, wg, idle);
            if (!wg.hero.alive && wg.hero.rev_t > 0.2f) saw_rev_sync = true;
        }
    }
    CHECK(saw_rev_sync);   // Guest saw live revive progress over host's grave!
    CHECK(wh.hero.alive);  // Host revived after 2.5s!
    CHECK(wh.hero.hp >= wh.hero.max_hp / 2);

    // 2. Guest dies while Host (Cleric) is alive -> Cleric Resurrection (F) revives Guest at full HP!
    wh.party[0].alive = false; wh.party[0].hp = 0;
    wh.party_ensure_full(wh.party[0]);
    wh.hero.ult = 100;
    CHECK(wh.cast_ult());
    CHECK(wh.party[0].alive);
    CHECK(wh.party[0].hp == wh.party[0].max_hp);

    // 3. Cleric Mass Heal (E) heals wounded Guest nearby & Cleric aura (grace_t) shares with Guest!
    wh.party[0].hp = 1;
    wh.party_ensure_full(wh.party[0]);
    wh.hero.mp = wh.hero.max_mp;
    wh.hero.skill_cd = 0;
    wh.cast_class_skill();
    CHECK(wh.party[0].hp > 1);
    wh.tick(idle);
    CHECK(wh.party[0].full.grace_t > 0.0f);

    // 4. Guest Summoner raises a Skeleton far from Host -> Skeleton follows GUEST (owner_pid == 2), NOT Host!
    wh.hero.x = 4.5f; wh.hero.y = 6.5f;
    wh.party[0].x = 22.5f; wh.party[0].y = 6.5f;
    wh.party_ensure_full(wh.party[0]);
    wh.party[0].full.mp = wh.party[0].full.max_mp;
    wh.party[0].full.skill_cd = 0;
    Input sk{}; sk.skill = true;
    wh.party_input(wh.party[0].pid, sk);
    CHECK(!wh.minions.empty());
    CHECK(wh.minions.back().owner_pid == wh.party[0].pid);
    for (int i = 0; i < 30; i++) wh.tick(idle);
    CHECK(std::hypot(wh.minions.back().x - wh.party[0].x, wh.minions.back().y - wh.party[0].y) < 3.0f);

    // 4b. Guest Bone Shield ground follows GUEST (owner_pid == 2), NOT Host!
    wh.party[0].lv = 10;
    wh.party[0].full.lv = 10;
    wh.party[0].full.mp = wh.party[0].full.max_mp;
    wh.party[0].full.sp_cd[1] = 0;
    Input cast2{}; cast2.spell = 2; // Summoner spell 2 = Bone Shield
    wh.party_input(wh.party[0].pid, cast2);
    CHECK(!wh.grounds.empty());
    CHECK(wh.grounds.back().owner_pid == wh.party[0].pid);
    for (int i = 0; i < 15; i++) wh.tick(idle);
    CHECK(std::hypot(wh.grounds.back().x - wh.party[0].x, wh.grounds.back().y - wh.party[0].y) < 0.2f);

    // 4c. Guest Ranger arrow credits Fury & ult to GUEST, not Host!
    wh.party_join(3, "Robin", "Ranger");
    PartyHero& rng_g = wh.party[1];
    rng_g.x = 18.5f; rng_g.y = 6.5f; rng_g.fx = 1.0f; rng_g.fy = 0.0f;
    wh.party_ensure_full(rng_g);
    rng_g.full.mp = 0.0f; rng_g.full.ult = 0;
    wh.hero.ult = 0;
    wh.spawn_minion('S', 20.5f, 6.5f);
    wh.enemies.back().x = 20.5f; wh.enemies.back().y = 6.5f;
    wh.enemies.back().hp = wh.enemies.back().max_hp = 500;
    Input shoot{}; shoot.attack = true; shoot.aim_x = 2.0f; shoot.aim_y = 0.0f;
    wh.party_input(3, shoot);
    CHECK(!wh.shots.empty());
    CHECK(wh.shots.back().owner_pid == 3);
    for (int i = 0; i < 30 && !wh.shots.empty(); i++) wh.tick(idle);
    CHECK(wh.party[1].full.mp > 0.0f);  // Guest Ranger gained Fury!
    CHECK(wh.party[1].full.ult > 0);    // Guest Ranger gained Ult charge!
    CHECK(wh.hero.ult == 0);            // Host did NOT steal Guest's Ult charge!
    wh.enemies.clear();

    // 5. Boss ground zone damages Guest inside its radius!
    wh.party[0].invuln = 0.0f;
    wh.party[0].full.bone = 0; wh.party[0].full.bone_t = 0.0f;
    wh.party_ensure_full(wh.party[0]);
    int hp_before = wh.party[0].hp;
    wh.add_zone({wh.party[0].x, wh.party[0].y}, 2.0f, 0.05f, 12);
    for (int i = 0; i < 10; i++) wh.tick(idle);
    CHECK(wh.party[0].hp < hp_before);

    // 6. Void Dark Pulse damages unsheltered Guest and shelters Guest standing next to a lit brazier!
    int vf = -1;
    for (int f = 81; f <= 5001; f += 10) if (wh.is_void(f)) { vf = f; break; }
    CHECK(vf > 0);
    wh.floor_num = vf;
    wh.is_safe = false;
    wh.won = false;
    CHECK(wh.biome_idx() == VOID_BIOME);
    wh.lit.clear();
    wh.void_t = 0.02f;
    wh.party[0].alive = true; wh.party[0].hp = wh.party[0].max_hp; wh.party[0].invuln = 0.0f;
    wh.party_ensure_full(wh.party[0]);
    int vhp0 = wh.party[0].hp;
    for (int i = 0; i < 5; i++) wh.tick(idle);
    CHECK(wh.party[0].hp < vhp0); // Unsheltered guest took Void dark pulse damage!
    wh.lit.push_back({(int)wh.party[0].x, (int)wh.party[0].y});
    wh.void_t = 0.02f;
    int vhp1 = wh.party[0].hp;
    for (int i = 0; i < 5; i++) wh.tick(idle);
    CHECK(wh.party[0].hp == vhp1); // Sheltered guest took 0 Void pulse damage!
}

TEST(net_tab_stats_sync_for_host_and_guest) {
    World wh, wg;
    wh.init_game(2042, "Paladin", 12);
    wh.hero.m_atk = 5;
    wh.hero.m_def = 4;
    Gear wpn = wh.make_item(WEAPON, 3, "Sword");
    wpn.v = 20;
    wh.hero.gear[WEAPON] = wpn;

    NetSession host, guest;
    CHECK(host.host(0));
    guest.local_name = "Mira";
    guest.local_cls = "Rogue";
    CHECK(guest.join("127.0.0.1", host.port));

    Input idle{};
    auto pump = [&](int n) {
        for (int i = 0; i < n; i++) { host.poll(0.05f, wh, idle); guest.poll(0.05f, wg, idle); usleep(2000); }
    };
    for (int i = 0; i < 60 && (wh.party.empty() || wg.party.empty() || !wg.party[0].full_init); i++) pump(1);
    CHECK(wh.party.size() == 1 && wg.party.size() == 1);

    // Give guest trophies, extra crit/ls, and weapon gear on host; verify guest receives them via MY & SYNC
    wh.party_ensure_full(wh.party[0]);
    wh.party[0].full.crit = 0.28f;
    wh.party[0].full.ls = 0.06f;
    wh.party[0].full.ms = {50, 100};
    Gear gwpn = wh.make_item(WEAPON, 3, "Dagger");
    gwpn.v = 15;
    wh.party[0].full.gear[WEAPON] = gwpn;
    wh.party_pull_full(wh.party[0]);

    for (int i = 0; i < 40 && wg.party[0].full.ms.size() != 2; i++) pump(1);
    CHECK(wg.party[0].full.ms.size() == 2);
    CHECK(wg.party[0].full.crit > 0.25f);
    CHECK(wg.party[0].full.ls > 0.05f);
    CHECK(wg.hero.disp_atk >= wh.hero.atk + 20);
    CHECK(wg.party[0].disp_atk > wh.party[0].atk);
    CHECK(host.ping_ms() == 0);
}

TEST(sanctuary_restart_returns_to_last_sanctuary_solo_and_mp) {
    // 1. Solo after Sanctuary F10: dying on F14 returns to F10 alive with hero/gear/gold kept and no Tribute farmed
    World ws;
    ws.init_game(3101, "Warrior", 10);
    CHECK(ws.is_safe && ws.last_sanctuary == 10 && ws.restart_floor() == 10);
    ws.curses.push_back("famine");
    ws.hero.lv = 15; ws.hero.gold = 1234;
    ws.floor_num = 14; ws.gen_floor();
    CHECK(!ws.is_safe && ws.last_sanctuary == 10);
    ws.hero.alive = false; ws.hero.hp = 0; ws.hero.poison_t = 5.0f;
    ws.restart_at_sanctuary();
    CHECK(ws.floor_num == 10 && ws.is_safe);
    CHECK(ws.hero.alive && ws.hero.hp == ws.hero.max_hp && ws.hero.poison_t == 0.0f);
    CHECK(ws.hero.lv == 15 && ws.hero.gold == 1234); // no Tribute gold paid on wipe!
    CHECK(ws.curses.empty());

    // 2. Solo before F10: dying on F4 returns to F1 alive at full HP/MP keeping hero progress
    World w1;
    w1.init_game(3102, "Mage", 4);
    w1.hero.lv = 5; w1.hero.gold = 300;
    w1.hero.alive = false; w1.hero.hp = 0; w1.hero.mp = 0;
    w1.restart_at_sanctuary();
    CHECK(w1.floor_num == 1 && w1.hero.alive && w1.hero.hp == w1.hero.max_hp && w1.hero.mp == w1.hero.max_mp);
    CHECK(w1.hero.lv == 5 && w1.hero.gold == 300);

    // 3. Multiplayer TCP: wipe on F14 -> Guest sends "restart" -> whole party revives in Sanctuary F10
    World wh, wg;
    wh.init_game(3103, "Paladin", 10);
    wh.floor_num = 14; wh.gen_floor();
    NetSession host, guest;
    CHECK(host.host(0));
    guest.local_name = "Ally"; guest.local_cls = "Summoner";
    CHECK(guest.join("127.0.0.1", host.port));
    Input idle{};
    auto pump = [&](int n) {
        for (int i = 0; i < n; i++) { host.poll(0.05f, wh, idle); guest.poll(0.05f, wg, idle); usleep(2000); }
    };
    for (int i = 0; i < 60 && (wh.party.empty() || wg.party.empty() || wg.floor_num != 14); i++) pump(1);
    CHECK(wh.party.size() == 1 && wg.floor_num == 14);

    // Wipe both Host and Guest
    wh.hero.alive = false; wh.hero.hp = 0;
    wh.party[0].alive = false; wh.party[0].hp = 0;
    wh.party[0].full.alive = false; wh.party[0].full.hp = 0;
    pump(6);
    CHECK(!wg.hero.alive && !wg.party[0].alive);

    // Guest presses R (sends "restart") -> Host restarts party at Sanctuary F10 & sends SNAP
    guest.send_bag_act(wg, "restart", 0);
    for (int i = 0; i < 60 && (wg.floor_num != 10 || !wg.hero.alive || !wg.party[0].alive); i++) pump(1);
    CHECK(wh.floor_num == 10 && wh.is_safe && wh.hero.alive && wh.party[0].alive);
    CHECK(wg.floor_num == 10 && wg.is_safe && wg.hero.alive && wg.party[0].alive);
}

TEST(mp_curse_vote_sync_pass_refuse_and_timeout) {
    World wh, wg;
    wh.init_game(4201, "Warrior", 10);
    CHECK(wh.is_safe);
    NetSession host, guest;
    CHECK(host.host(0));
    guest.local_name = "Lyra"; guest.local_cls = "Mage";
    CHECK(guest.join("127.0.0.1", host.port));
    Input idle{};
    auto pump = [&](int n) {
        for (int i = 0; i < n; i++) { host.poll(0.05f, wh, idle); guest.poll(0.05f, wg, idle); usleep(2000); }
    };
    for (int i = 0; i < 60 && (wh.party.empty() || wg.party.empty() || !wg.is_safe); i++) pump(1);
    CHECK(wh.party.size() == 1 && wg.party.size() == 1);

    // Find a sanctuary curse sigil 'K' and move Host next to it
    std::string sig_k;
    for (const Item& it : wh.items) {
        if (it.k == 'K') { sig_k = it.mk; wh.hero.x = it.x; wh.hero.y = it.y; break; }
    }
    CHECK(!sig_k.empty());

    // Host uses sigil -> starts vote instead of binding immediately!
    CHECK(wh.use_curse());
    CHECK(!wh.curse_has(sig_k));
    CHECK(wh.curse_vote.active && wh.curse_vote.key == sig_k && wh.curse_vote.yes == 1);
    // Second use while voting does not start a new vote or bind
    CHECK(wh.use_curse());
    CHECK(!wh.curse_has(sig_k) && wh.curse_vote.yes == 1);

    // Guest receives live curse_vote over SYNC
    for (int i = 0; i < 40 && !wg.curse_vote.active; i++) pump(1);
    CHECK(wg.curse_vote.active && wg.curse_vote.key == sig_k && wg.curse_vote.yes == 1);

    // Guest votes NO -> 1 yes, 1 no -> refused immediately, sigil stays on floor, vote_out synced
    guest.send_bag_act(wg, "vote", 0);
    for (int i = 0; i < 40 && (wh.curse_vote.active || wg.curse_vote.active); i++) pump(1);
    CHECK(!wh.curse_vote.active && !wg.curse_vote.active);
    CHECK(!wh.curse_has(sig_k) && !wg.curse_has(sig_k));
    CHECK(wg.vote_out.key == sig_k && !wg.vote_out.ok && wg.vote_out.yes == 1 && wg.vote_out.no == 1);

    // Host proposes again -> Guest votes YES -> 2 yes, 0 no -> curse bound on both Host and Guest!
    CHECK(wh.use_curse());
    for (int i = 0; i < 40 && !wg.curse_vote.active; i++) pump(1);
    guest.send_bag_act(wg, "vote", 1);
    for (int i = 0; i < 40 && !wg.curse_has(sig_k); i++) pump(1);
    CHECK(wh.curse_has(sig_k) && wg.curse_has(sig_k));
    CHECK(!wh.curse_vote.active && !wg.curse_vote.active);

    // Timeout test with 3 heroes: 1 yes, 0 no after 20 s -> passes by votes cast
    World wt;
    wt.init_game(4202, "Warrior", 10);
    wt.party_join(2, "A", "Mage");
    wt.party_join(3, "B", "Rogue");
    CHECK(wt.curse_vote_start("famine"));
    CHECK(wt.curse_vote.active);
    wt.time_s += 21.0f;
    wt.curse_vote_tick();
    CHECK(!wt.curse_vote.active && wt.curse_has("famine"));
}
