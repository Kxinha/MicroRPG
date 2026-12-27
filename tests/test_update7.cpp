// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// In-game updates (updater.gd + boot.gd rules): the manifest, what the menu must do, which executable starts.
#include <string>
#include "../src/core/update7.h"
#include "check.h"

namespace {
const std::string SHA = "537f1aeba53018128ff67795d80ee9b44cf5639b2f4a4ce8b89ca4d33ca373dc";

Manifest7 man(const std::string& v) {
    Manifest7 m;
    m.version = v;
    for (const char* p : {"windows", "windows32", "linux", "linux32"})
        m.files[p] = UpdFile{std::string("MicroRPG-") + v + "-" + p + ".zip", SHA, 1000};
    return m;
}
MirrorAnswer ok(const std::string& v) { MirrorAnswer a; a.ok = true; a.m = man(v); return a; }
MirrorAnswer err(const std::string& e) { MirrorAnswer a; a.error = e; return a; }
const std::vector<std::string> NAMES = {"GitHub", "GitLab"};
} // namespace

TEST(update_manifest_round_trip_and_shapes) {
    Manifest7 m = man("7.3.0");
    m.notes = {"Faster on old PCs"};
    m.date = "2026-12-18";
    Manifest7 back;
    CHECK(parse_manifest7(manifest7_json(m), back));
    CHECK(back.version == "7.3.0" && back.notes.size() == 1 && back.files.size() == 4);
    CHECK(back.files["linux"].sha256 == SHA && back.files["linux"].size == 1000);

    Manifest7 bad = man("7.3.0");
    bad.files["linux"].file = "../evil.zip";
    CHECK(!parse_manifest7(manifest7_json(bad), back));
    bad = man("7.3.0");
    bad.files["linux"].sha256 = "abc";
    CHECK(!parse_manifest7(manifest7_json(bad), back));
    bad = man("7.3.x");
    CHECK(!parse_manifest7(manifest7_json(bad), back));
    CHECK(!parse_manifest7(R"({"version":"7.3.0","files":{}})", back));
    CHECK(!parse_manifest7("not json", back));
    // the Godot manifest on main is not a 7.x one (it has no "files")
    CHECK(!parse_manifest7(R"({"version":"6.8.0","min_build":2,"pack":{"file":"a.zip","sha256":")" + SHA + R"("}})", back));
}

TEST(update_newer_version_blocks_the_menu) {
    UpdDecision d = update_decide({ok("7.3.0"), ok("7.3.0")}, NAMES, false, {}, "7.2.0", "");
    CHECK(d.state == UpdState::Needed && d.m.version == "7.3.0" && d.source == 0);
    CHECK(update_blocks_play(d.state));
    CHECK(d.remember); // a restart offline still knows it

    d = update_decide({ok("7.2.0"), ok("7.2.0")}, NAMES, false, {}, "7.2.0", "");
    CHECK(d.state == UpdState::Current && !update_blocks_play(d.state));

    // the newest of the two forges wins (one may be a few minutes behind)
    d = update_decide({ok("7.3.0"), ok("7.4.0")}, NAMES, false, {}, "7.2.0", "");
    CHECK(d.m.version == "7.4.0" && d.source == 1);
}

TEST(update_offline_plays_unless_a_known_update_waits) {
    UpdDecision d = update_decide({err("no internet"), err("timed out")}, NAMES, false, {}, "7.2.0", "");
    CHECK(d.state == UpdState::Offline && !update_blocks_play(d.state));
    CHECK(d.note.find("GitHub: no internet") != std::string::npos);

    // seen once, then the PC went offline: still required
    d = update_decide({err("no internet"), err("no internet")}, NAMES, true, man("7.3.0"), "7.2.0", "");
    CHECK(d.state == UpdState::Needed && d.source == -1 && !d.remember);
    // a stale mirror does not undo it either
    d = update_decide({ok("7.2.0"), err("x")}, NAMES, true, man("7.3.0"), "7.2.0", "");
    CHECK(d.state == UpdState::Needed && d.m.version == "7.3.0");
    // once installed it is forgotten
    d = update_decide({ok("7.3.0"), ok("7.3.0")}, NAMES, true, man("7.3.0"), "7.3.0", "");
    CHECK(d.state == UpdState::Current && d.forget);
}

TEST(update_fails_clearly) {
    Manifest7 m = man("7.3.0");
    m.files.erase(update_platform());
    MirrorAnswer a;
    a.ok = true;
    a.m = m;
    UpdDecision d = update_decide({a}, NAMES, false, {}, "7.2.0", "");
    CHECK(d.state == UpdState::Failed && update_blocks_play(d.state));
    d = update_decide({ok("7.3.0")}, NAMES, false, {}, "7.2.0", "7.3.0");
    CHECK(d.state == UpdState::Failed && d.error.find("three times") != std::string::npos);
}

TEST(boot_starts_the_update_and_falls_back_after_three_failed_starts) {
    BootState b;
    b.version = "7.3.0";
    CHECK(boot_pick(b, "7.2.0", true) == "7.3.0" && b.tries == 1);
    CHECK(boot_pick(b, "7.2.0", false) == "");          // its files are gone
    CHECK(boot_pick(b, "7.3.0", true) == "");           // the installed game is as new
    CHECK(boot_pick(b, "7.4.0", true) == "");           // or newer (a fresh package)
    CHECK(boot_pick(b, "7.2.0", true) == "7.3.0" && b.tries == 2);
    CHECK(boot_pick(b, "7.2.0", true) == "7.3.0" && b.tries == 3);
    CHECK(boot_pick(b, "7.2.0", true) == "" && b.bad == "7.3.0");
    CHECK(boot_pick(b, "7.2.0", true) == "");           // never again
    BootState back;
    CHECK(boot_state_parse(boot_state_json(b), back) && back.bad == "7.3.0" && back.version == "7.3.0");
}
