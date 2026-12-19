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
    for (int i = 0; i < 60 && (guest.ping_ms() < 0 || host.ping_ms() < 0); i++) {
        host.poll(0.05f, wh, in);
        guest.poll(0.05f, wg, in);
        usleep(2000);
    }
    CHECK(guest.connected);
    CHECK(guest.ping_ms() >= 0 && guest.ping_ms() < 1000);
    CHECK(host.ping_ms() >= 0 && host.ping_ms() < 1000);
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
    CHECK(host.ping_ms() >= 0 && host.ping_ms() < 500);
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

    // Guest picks up gold coins from the floor
    int g0 = wh.party[0].gold;
    wh.items.push_back({'$', wh.party[0].x, wh.party[0].y, 42});
    for (int i = 0; i < 10 && wh.party[0].gold == g0; i++) {
        host.poll(TICK_DT, wh, idle);
        guest.poll(TICK_DT, wg, idle);
        usleep(1000);
    }
    CHECK(wh.party[0].gold == g0 + 42);
    CHECK(wg.party[0].gold == g0 + 42);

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
