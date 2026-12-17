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
