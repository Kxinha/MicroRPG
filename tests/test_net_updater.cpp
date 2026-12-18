// LAN Multiplayer (net.gd) loopback handshake/snapshot sync & Updater (updater.gd) semver/manifest/SHA-256.
#include <unistd.h>
#include "../src/core/net.h"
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
