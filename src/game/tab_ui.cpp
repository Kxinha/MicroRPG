// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Hold-TAB (ACT_INFO) full stats, floor, and party overlay (port: main.gd _draw_tab_panel).
#include "tab_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "../core/arms.h"
#include "../core/forge.h"
#include "hud.h"
#include "menus.h"
#include "ui.h"

using namespace ui;

namespace {
constexpr int MILESTONES[9] = {50, 100, 200, 300, 500, 750, 1000, 1500, 2000};

const char* role_of(const std::string& c) {
    if (c == "Warrior" || c == "Paladin") return "TANK";
    if (c == "Cleric") return "HEALER";
    if (c == "Shaman") return "SUPPORT";
    return "DAMAGE";
}

Color role_col(const std::string& c) {
    if (c == "Warrior" || c == "Paladin") return {115, 179, 255, 255};
    if (c == "Cleric" || c == "Shaman") return UI_GREEN;
    return UI_RED;
}

Color hp_col(float ratio) {
    if (ratio > 0.5f) return UI_GREEN;
    if (ratio > 0.25f) return UI_GOLD;
    return UI_RED;
}

std::string fmt_clock(float sec) {
    int s = std::max(0, (int)sec);
    char buf[32];
    if (s >= 3600) std::snprintf(buf, sizeof buf, "%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
    else std::snprintf(buf, sizeof buf, "%d:%02d", s / 60, s % 60);
    return buf;
}

std::string short_curse_name(const std::string& name) {
    for (const char* pre : {"Sigil of the ", "Sigil of "}) {
        std::string p(pre);
        if (name.rfind(p, 0) == 0) return name.substr(p.size());
    }
    return name;
}

std::string pact_title(const std::string& k) {
    if (k == "blood") return "Blood";
    if (k == "flesh") return "Flesh";
    if (k == "swarm") return "Swarm";
    if (k == "glass") return "Glass";
    if (k == "greed") return "Greed";
    return k;
}

std::string event_title(const FloorEvent& ev) {
    if (ev.k == "rain") return "Gold rain";
    if (ev.k == "moon") return "Blood moon";
    if (ev.k == "horde") {
        if (ev.done) return "Horde broken";
        if (ev.wave > 0) return "Horde wave " + std::to_string(ev.wave) + "/3";
        return "Horde incoming";
    }
    if (ev.k == "merchant") return "Ghost merchant";
    return ev.k;
}

std::string pylon_title(const std::string& k) {
    if (k == "power") return "Power";
    if (k == "conduit") return "Conduit";
    if (k == "shield") return "Shield";
    if (k == "channel") return "Channel";
    if (k == "fortune") return "Fortune";
    return k;
}

std::string next_trophy_text(const World& w, const std::vector<int>& ms) {
    for (int fl : MILESTONES) {
        bool got = std::find(ms.begin(), ms.end(), fl) != ms.end();
        if (!got && fl >= w.floor_num) return "F" + std::to_string(fl);
    }
    return "All";
}

// port: main.gd _res_total (armor resistance combined with Resilience attribute)
int res_total(const World& w, bool magic) {
    auto [p0, m0] = foe_res_of(w.hero.gear[ARMOR]);
    auto [p1, m1] = foe_res_of(w.hero.gear[HEAD]);
    float g = magic ? std::min(45.0f, m0 + m1) : std::min(45.0f, p0 + p1);
    float keep = (1.0f - g / 100.0f) * w.attr_cut(magic ? AT_RMAG : AT_RPHYS);
    return (int)std::lround((1.0f - keep) * 100.0f);
}

int hero_gear_atk_def(const Hero& h, std::string_view stat, float gear_mult) {
    int total = 0;
    for (int s = 0; s < SLOT_N; s++) {
        const Gear& g = h.gear[(size_t)s];
        if (g.empty()) continue;
        if ((s == WEAPON && stat == "atk") || items::stat_of(g.kind) == stat) total += g.v;
    }
    return (int)std::lround((float)total * gear_mult);
}

struct MyStats {
    std::string name, cls;
    int lv = 1, asc = 0;
    int hp = 1, max_hp = 1;
    bool alive = true;
    int hit_dmg = 1, dps = 1, total_def = 0;
    float eff_spd = 3.5f;
    int crit_pct = 0, crit_dmg_pct = 175;
    int phys_res = 0, mag_res = 0;
    int xp_pct = 0;
    int leech_pct = 0, dodge_pct = 0;
    int m_atk = 1, m_def = 1;
    int gold_bonus = 0, xp_bonus = 0;
    int trophies = 0;
    std::string next_trophy;
    int kills = 0, boss_kills = 0, relics = 0, pot = 0, gold = 0;
    bool uses_fury = false;
    int mp = 0, max_mp = 100, sta = 100, ult = 0;
    int attr_pts = 0, ab_pts = 0;
    int thorns = 0;
    bool has_pet = false;
    std::string pyl;
    float pyl_t = 0.0f;
    std::string sets_summary;
};

struct PartyRow {
    int pid = 1;
    bool is_me = false;
    std::string name, cls;
    int lv = 1;
    int hp = 1, max_hp = 1;
    bool alive = true;
    float rev_t = 0.0f;
    int atk = 1, def = 0;
    int pot = 0, gold = 0;
    int ping_ms = -1;
};

MyStats collect_my_stats(const World& w) {
    MyStats m;
    const Hero& h = w.hero;
    m.name = h.name;
    m.cls = h.cls;
    m.lv = h.lv;
    m.asc = h.asc;
    m.hp = h.hp;
    m.max_hp = std::max(1, h.max_hp);
    m.alive = h.alive;

    const WeaponDef* wd = weapon_def(w.weapon_type());
    if (!wd) wd = weapon_def("Sword");
    float hit = h.atk * wd->mult * w.dual_main_mult() + (float)w.gear_stat("atk") + (float)(h.m_atk - 1);
    float crit = w.eff_crit();
    float rate = (1.0f + w.et.aspd / 100.0f) / std::max(0.05f, wd->cd * w.dual_cd_mult());
    float both = hit;
    if (w.dual_active()) {
        const Gear& off = h.gear[OFF];
        both += h.atk * w.dual_off_mult() + (float)off.v * 0.45f + (float)(h.m_atk - 1);
    }
    m.hit_dmg = std::max(1, (int)std::lround(hit));
    m.dps = std::max(1, (int)std::lround(both * rate * (1.0f + crit * (w.crit_mult() - 1.0f))));
    m.total_def = h.def + w.gear_stat("def") + h.m_def - 1;

    float gear_spd = 1.0f + std::min(25.0f + w.et.spdcap, w.et.spd + (float)(w.gear_mod(M_SPD) + w.gear_stat("spd") + w.gpow("Cloak"))) / 100.0f;
    m.eff_spd = std::min(h.spd, w.spd_cap()) * gear_spd * w.attr_mult(AT_WALK) * w.curse_speed_mult();
    m.crit_pct = (int)std::lround(crit * 100.0f);
    m.crit_dmg_pct = (int)std::lround(w.crit_mult() * 100.0f);
    m.phys_res = res_total(w, false);
    m.mag_res = res_total(w, true);
    m.xp_pct = std::clamp((int)(100.0f * (float)h.xp / std::max(1.0f, (float)w.xp_for_next(h.lv))), 0, 99);

    m.leech_pct = (int)std::lround(h.ls * 100.0f + (float)w.gear_mod(M_LS));
    float dodge_ch = ((float)w.gpow("Leather") + w.et.dodge + w.armor_weight_fx("dodge")) + w.attr_dodge() * 100.0f;
    m.dodge_pct = std::clamp((int)std::lround(dodge_ch), 0, 65);
    m.m_atk = h.m_atk;
    m.m_def = h.m_def;
    m.gold_bonus = w.gear_mod(M_GOLD) + std::min(100, w.gear_stat("gold")) + (int)std::lround(w.et.gold);
    m.xp_bonus = w.gear_mod(M_XP) + std::min(100, w.gear_stat("xp")) + (int)std::lround(w.et.xp);
    m.trophies = (int)h.ms.size();
    m.next_trophy = next_trophy_text(w, h.ms);

    m.kills = h.kills;
    m.boss_kills = h.boss_kills;
    m.relics = h.relics;
    m.pot = h.pot;
    m.gold = h.gold;

    m.uses_fury = w.uses_fury();
    m.mp = (int)std::lround(h.mp);
    m.max_mp = std::max(1, (int)std::lround(m.uses_fury ? 100.0f : h.max_mp));
    m.sta = std::clamp((int)std::lround(h.sta), 0, 100);
    m.ult = std::clamp(h.ult, 0, 100);
    m.attr_pts = h.tp;
    m.ab_pts = w.ab_points();
    m.thorns = w.gear_mod(M_THORNS) + (int)(h.atk * w.et.thorn / 100.0f);
    m.has_pet = h.has_pet;
    m.pyl = h.pyl;
    m.pyl_t = h.pyl_t;

    for (const SetDef& sd : SETS) {
        int have = w.set_worn(sd.key);
        if (have >= 2) {
            if (!m.sets_summary.empty()) m.sets_summary += ", ";
            m.sets_summary += std::string(sd.name) + " " + std::to_string(have) + "/6";
        }
    }
    return m;
}

std::vector<PartyRow> collect_party_rows(const World& w, int local_pid, bool net_active, int my_ping_ms) {
    std::vector<PartyRow> rows;
    rows.reserve(1 + w.party.size());
    float gmult = w.curse_gear_mult();

    // Host hero (pid 1)
    {
        PartyRow r;
        r.pid = 1;
        r.is_me = (local_pid == 1);
        r.name = w.hero.name;
        r.cls = w.hero.cls;
        r.lv = w.hero.lv;
        r.hp = w.hero.hp;
        r.max_hp = std::max(1, w.hero.max_hp);
        r.alive = w.hero.alive;
        r.rev_t = w.hero.rev_t;
        if (w.hero.disp_atk > 0) {
            r.atk = w.hero.disp_atk;
            r.def = w.hero.disp_def;
        } else {
            const WeaponDef* wd = weapon_def(w.weapon_type());
            float mult = wd ? wd->mult : 1.0f;
            r.atk = std::max(1, (int)std::lround((float)w.hero.atk * mult * w.dual_main_mult() +
                                                 (float)hero_gear_atk_def(w.hero, "atk", gmult) + (float)(w.hero.m_atk - 1)));
            r.def = w.hero.def + hero_gear_atk_def(w.hero, "def", gmult) + w.hero.m_def - 1;
        }
        r.pot = w.hero.pot;
        r.gold = w.hero.gold;
        r.ping_ms = net_active ? 0 : -1; // Host ping is always 0 ms
        rows.push_back(std::move(r));
    }

    // Connected party guests (pid >= 2)
    for (const PartyHero& ph : w.party) {
        PartyRow r;
        r.pid = ph.pid;
        r.is_me = (local_pid == ph.pid);
        r.name = ph.name;
        r.cls = ph.cls;
        r.lv = ph.lv;
        r.hp = ph.hp;
        r.max_hp = std::max(1, ph.max_hp);
        r.alive = ph.alive;
        r.rev_t = ph.rev_t;
        if (ph.disp_atk > 0) {
            r.atk = ph.disp_atk;
            r.def = ph.disp_def;
        } else if (ph.full_init) {
            std::string wt = ph.full.gear[WEAPON].kind.empty() ? std::string(items::class_weapons(ph.cls)[0]) : ph.full.gear[WEAPON].kind;
            const WeaponDef* wd = weapon_def(wt);
            float mult = wd ? wd->mult : 1.0f;
            r.atk = std::max(1, (int)std::lround((float)ph.full.atk * mult +
                                                 (float)hero_gear_atk_def(ph.full, "atk", gmult) + (float)(ph.full.m_atk - 1)));
            r.def = ph.full.def + hero_gear_atk_def(ph.full, "def", gmult) + ph.full.m_def - 1;
        } else {
            r.atk = ph.atk;
            r.def = ph.def;
        }
        r.pot = ph.pot;
        r.gold = ph.gold;
        r.ping_ms = ph.ping_ms >= 0 ? ph.ping_ms : (r.is_me && net_active ? my_ping_ms : -1);
        rows.push_back(std::move(r));
    }
    return rows;
}

struct ModLine { std::string text; Color col; };

std::vector<ModLine> collect_floor_mods(const World& w) {
    std::vector<ModLine> out;
    if (!w.mutator.empty()) {
        bool deadly = is_deadly_mutator(w.mutator);
        std::string txt = "Mutator: " + w.mutator;
        if (w.mutator == "Pandemonium" && !w.mut_sub[0].empty() && !w.mut_sub[1].empty())
            txt += "  —  " + w.mut_sub[0] + " + " + w.mut_sub[1];
        else if (!w.mutator_text().empty())
            txt += "  —  " + w.mutator_text();
        out.push_back({txt, deadly ? UI_RED : Color{255, 168, 77, 255}});
    }

    int heat = w.curse_heat();
    bool has_dw = w.curse_has("deathwish") || w.hell_wish > 0;
    bool has_lv = w.curse_has("lifeless") || w.void_wish > 0;
    if (heat > 0 || has_dw || has_lv) {
        std::string names;
        for (const std::string& ck : w.curses) {
            CurseInfo ci = curse_info(ck);
            if (!ci.known || ci.is_wish) continue;
            if (!names.empty()) names += ", ";
            names += short_curse_name(ci.name);
        }
        std::string line;
        if (heat > 0) {
            int until = (w.floor_num / 10) * 10 + 10;
            line = "Curses (" + std::to_string(heat) + "): " + names + "  ·  +" + std::to_string(heat * 75) +
                   "% gold/XP, +" + std::to_string(heat * 60) + "% drops  ·  Tribute F" + std::to_string(until);
        }
        if (has_dw) {
            if (!line.empty()) line += "  ·  ";
            line += "Death Wish";
            if (w.hell_wish > 0) line += " x" + std::to_string(w.hell_wish) + " (+" + std::to_string(w.hell_wish * 10) + "% Hell)";
        }
        if (has_lv) {
            if (!line.empty()) line += "  ·  ";
            line += "Lifeless Void";
            if (w.void_wish > 0) line += " x" + std::to_string(w.void_wish) + " (+" + std::to_string(w.void_wish * 10) + "% Void)";
        }
        if (!line.empty()) out.push_back({line, UI_VIOLET});
    }

    std::string extras;
    auto add_ex = [&](const std::string& s) {
        if (s.empty()) return;
        if (!extras.empty()) extras += "   ·   ";
        extras += s;
    };
    if (!w.pact.empty()) add_ex("Pact: " + pact_title(w.pact));
    if (!w.event.k.empty()) add_ex("Event: " + event_title(w.event));
    if (!w.bounty.k.empty()) {
        std::string bt = w.bounty.done ? "Contract done" : w.bounty.fail ? "Contract failed" : w.bounty_text();
        add_ex(bt);
    }
    if (w.nemesis.active) add_ex("Nemesis: " + w.nemesis.nm + " LV " + std::to_string(w.nemesis.lv));
    if (w.dark && !w.is_safe) add_ex("Dark floor");
    if (w.reaper.active && !w.is_safe) {
        if (w.reaper.on) add_ex("THE REAPER IS HERE");
        else add_ex("Reaper in " + std::to_string(std::max(0, (int)std::ceil(w.reaper.left))) + "s");
    }
    if (!extras.empty()) out.push_back({extras, UI_GOLD});
    return out;
}

std::string trim_name(const std::string& s, size_t max_len) {
    return s.size() <= max_len ? s : s.substr(0, max_len - 1) + ".";
}
} // namespace

void draw_tab_panel(World& w, const Art& art, const Settings& cfg, int sw, int sh,
                    int fps, bool net_active, int my_ping_ms, int local_pid) {
    (void)art;
    // 1. Collect party rows while World is unswapped (pid 1 = w.hero, pid >= 2 = w.party)
    std::vector<PartyRow> rows = collect_party_rows(w, local_pid, net_active, my_ping_ms);
    std::vector<ModLine> mods = collect_floor_mods(w);

    // 2. Collect local hero's full stats (temporarily swapping guest hero into w.hero if needed)
    PartyHero* swapped = nullptr;
    if (local_pid > 1) {
        for (PartyHero& ph : w.party) {
            if (ph.pid == local_pid && ph.full_init) { swapped = &ph; break; }
        }
    }
    if (swapped) std::swap(w.hero, swapped->full);
    MyStats my = collect_my_stats(w);
    if (swapped) std::swap(w.hero, swapped->full);

    // Keep local row ATK/DEF identical to YOUR STATS tiles
    for (PartyRow& pr : rows) {
        if (pr.is_me) { pr.atk = my.hit_dmg; pr.def = my.total_def; break; }
    }

    // 3. Measure dynamic height so solo, 6-player co-op, and heavy modifiers all fit cleanly inside 560 px
    const float pw = std::min(700.0f, (float)sw - 24.0f);
    const float pad = 16.0f;
    const float iw = pw - pad * 2.0f;
    const float mod_h = mods.empty() ? 0.0f : (10.0f + (float)mods.size() * 16.0f + 8.0f);
    const float row_h = 26.0f;
    const float ph = 48.0f          // header
                     + 20.0f        // floor info line
                     + mod_h        // optional floor modifiers box
                     + 24.0f        // YOUR STATS header
                     + 44.0f + 6.0f // Row 1 tiles
                     + 38.0f + 4.0f // Row 2 tiles
                     + 20.0f        // Resource / extras line
                     + 8.0f         // divider gap
                     + 18.0f        // PARTY header
                     + 15.0f        // table column headers
                     + (float)rows.size() * row_h
                     + 22.0f;       // footer + bottom padding

    Rectangle r{std::round(((float)sw - pw) * 0.5f),
                std::round(std::max(14.0f, ((float)sh - ph) * 0.44f)),
                pw, ph};

    Color accent = w.is_void(w.floor_num) ? UI_VIOLET
                 : w.is_hell(w.floor_num) ? Color{255, 92, 61, 255}
                 : w.is_safe ? UI_GOLD
                 : UI_BLUE;

    std::string header = "FLOOR " + std::to_string(w.floor_num) + "   " + w.biome_name();
    if (w.is_safe) header += "  ·  SANCTUARY";
    panel(r, header, accent, 0.30f);

    // Header right-aligned meta: Mode | Clock | FPS (| Ping)
    std::string mode_tag = w.mode_name();
    if (int goal = w.goal_floor(); goal > 0)
        mode_tag += " " + std::to_string(w.floor_num) + "/" + std::to_string(goal);
    std::string right_hdr = mode_tag + "   |   " + fmt_clock(w.time_s) + "   |   " + std::to_string(std::max(0, fps)) + " FPS";
    if (net_active) {
        int pm = (local_pid == 1) ? 0 : my_ping_ms;
        right_hdr += "   |   " + (pm >= 0 ? (std::to_string(pm) + " ms") : std::string("-- ms"));
    }
    t({r.x, r.y + 30.0f}, right_hdr, 11, UI_DIM, r.width - 18.0f, 2);

    float x = r.x + pad;
    float y = r.y + 50.0f;

    // 4. Floor Info Strip (port: main.gd Map / Enemies left / Sanctuary / Next trophy)
    {
        float cx = x;
        auto seg = [&](const std::string& s, Color c) {
            t({cx, y + 12.0f}, s, 11, c);
            cx += tw(s, 11) + 14.0f;
        };
        seg("Map " + std::to_string(w.map.w) + "x" + std::to_string(w.map.h), UI_DIM);
        if (w.is_safe) {
            seg("Safe floor", UI_GOLD);
        } else {
            if (w.boss_alive()) seg("Boss alive", UI_RED);
            else if (w.stairs_unlocked()) seg("Stairs open", UI_GREEN);
            seg("Enemies left " + std::to_string(w.enemies_left()), w.enemies_left() == 0 ? UI_GREEN : UI_TEXT);
        }
        if (w.runes_left() > 0) seg("Runes " + std::to_string(w.runes_left()), UI_BLUE);
        if (!w.layout.empty()) seg(w.layout, UI_DIM);
        int next_sanc = (w.floor_num / 10 + 1) * 10;
        seg("Sanctuary F" + std::to_string(next_sanc), UI_DIM);
        t({x, y + 12.0f}, "Next trophy " + my.next_trophy, 11, my.next_trophy == "All" ? UI_DIM : UI_GOLD, iw, 2);
        y += 20.0f;
    }

    // 5. Active Floor Modifiers Box (mutator, curses, dark wishes, pact, event, bounty, nemesis, reaper)
    if (!mods.empty()) {
        float bh = 10.0f + (float)mods.size() * 16.0f;
        Rectangle mb{x, y, iw, bh};
        box(mb, Color{20, 15, 22, 220}, alpha(accent, 0.45f), 5.0f, 1.0f);
        float my_y = mb.y + 15.0f;
        for (const ModLine& ml : mods) {
            int sz = tw(ml.text, 11) <= iw - 16.0f ? 11 : 10;
            t({mb.x + 8.0f, my_y}, ml.text, sz, ml.col, iw - 16.0f);
            my_y += 16.0f;
        }
        y += bh + 8.0f;
    }

    // 6. YOUR STATS Section (local hero)
    {
        rule({x, y}, iw);
        y += 17.0f;
        float cx = x;
        t({cx, y}, "YOUR STATS", 11, UI_BLUE);
        cx += tw("YOUR STATS", 11) + 12.0f;
        std::string nm = trim_name(my.name, 16);
        t({cx, y}, nm, 13, class_color(my.cls));
        cx += tw(nm, 13) + 8.0f;
        std::string clv = my.cls + " LV " + std::to_string(my.lv) + (my.asc > 0 ? ("  A" + std::to_string(my.asc)) : "");
        t({cx, y}, clv, 11, UI_TEXT);
        cx += tw(clv, 11) + 8.0f;
        t({cx, y}, role_of(my.cls), 10, role_col(my.cls));

        std::string counters = "Kills " + short_num(my.kills) + "   ·   Bosses " + std::to_string(my.boss_kills) +
                               "   ·   Relics " + std::to_string(my.relics) + "   ·   Potions " + std::to_string(my.pot) +
                               "   ·   " + short_num(my.gold) + " G";
        t({x, y}, counters, 11, UI_GOLD, iw, 2);
        y += 7.0f;

        // Primary 8 stat tiles
        char spdbuf[16];
        std::snprintf(spdbuf, sizeof spdbuf, "%.1f", (double)my.eff_spd);
        float hp_r = (float)my.hp / (float)my.max_hp;
        struct Tile { const char* lbl; std::string val; Color col; };
        const Tile row1[8] = {
            {"LIFE",      my.alive ? (short_num(my.hp) + "/" + short_num(my.max_hp)) : "DOWN", my.alive ? hp_col(hp_r) : UI_RED},
            {"ATTACK",    short_num(my.hit_dmg), UI_TEXT},
            {"DEFENSE",   short_num(my.total_def), UI_TEXT},
            {"SPEED",     spdbuf, UI_TEXT},
            {"CRIT",      std::to_string(my.crit_pct) + "%", my.crit_pct >= 30 ? UI_GOLD : UI_TEXT},
            {"PHYS RES",  std::to_string(my.phys_res) + "%", my.phys_res > 0 ? Color{230, 217, 166, 255} : UI_DIM},
            {"MAGIC RES", std::to_string(my.mag_res) + "%", my.mag_res > 0 ? Color{191, 179, 255, 255} : UI_DIM},
            {"XP",        std::to_string(my.xp_pct) + "%", UI_GREEN},
        };
        const float gap = 5.0f;
        const float tw_tile = (iw - 7.0f * gap) / 8.0f;
        for (int i = 0; i < 8; i++) {
            Rectangle b{x + (float)i * (tw_tile + gap), y, tw_tile, 44.0f};
            box(b, UI_CARD, UI_LINE, 5.0f, 1.0f);
            t({b.x, b.y + 15.0f}, row1[i].lbl, 9, UI_DIM, b.width, 1);
            int vsz = tw(row1[i].val, 14) <= b.width - 6.0f ? 14 : (tw(row1[i].val, 12) <= b.width - 6.0f ? 12 : 11);
            t({b.x, b.y + 35.0f}, row1[i].val, vsz, row1[i].col, b.width, 1);
        }
        y += 44.0f + 6.0f;

        // Secondary 8 stat tiles
        const Tile row2[8] = {
            {"DPS",      short_num(my.dps), UI_GOLD},
            {"CRIT DMG", std::to_string(my.crit_dmg_pct) + "%", UI_TEXT},
            {"LEECH",    std::to_string(my.leech_pct) + "%", my.leech_pct > 0 ? UI_GREEN : UI_DIM},
            {"DODGE",    std::to_string(my.dodge_pct) + "%", my.dodge_pct > 0 ? UI_BLUE : UI_DIM},
            {"MASTERY",  "A" + std::to_string(my.m_atk) + "/D" + std::to_string(my.m_def), UI_TEXT},
            {"GOLD +",   "+" + std::to_string(my.gold_bonus) + "%", my.gold_bonus > 0 ? UI_GOLD : UI_DIM},
            {"XP +",     "+" + std::to_string(my.xp_bonus) + "%", my.xp_bonus > 0 ? UI_GREEN : UI_DIM},
            {"TROPHIES", std::to_string(my.trophies), my.trophies > 0 ? UI_GOLD : UI_DIM},
        };
        for (int i = 0; i < 8; i++) {
            Rectangle b{x + (float)i * (tw_tile + gap), y, tw_tile, 38.0f};
            box(b, Color{22, 20, 27, 235}, alpha(UI_LINE, 0.8f), 5.0f, 1.0f);
            t({b.x, b.y + 13.0f}, row2[i].lbl, 9, UI_DIM, b.width, 1);
            int vsz = tw(row2[i].val, 13) <= b.width - 6.0f ? 13 : 11;
            t({b.x, b.y + 31.0f}, row2[i].val, vsz, row2[i].col, b.width, 1);
        }
        y += 38.0f + 4.0f;

        // Compact resource & active bonuses strip
        std::string res_line = (my.uses_fury ? "Fury " : "Mana ") + std::to_string(my.mp) + "/" + std::to_string(my.max_mp) +
                               "   ·   Stamina " + std::to_string(my.sta) + "%   ·   Ult " + std::to_string(my.ult) + "%";
        if (my.thorns > 0) res_line += "   ·   Thorns " + short_num(my.thorns);
        if (my.has_pet) res_line += "   ·   Bat Familiar";
        if (!my.pyl.empty() && my.pyl_t > 0.0f)
            res_line += "   ·   Pylon: " + pylon_title(my.pyl) + " (" + std::to_string((int)std::ceil(my.pyl_t)) + "s)";
        if (!my.sets_summary.empty()) res_line += "   ·   Sets: " + my.sets_summary;
        t({x, y + 14.0f}, res_line, 10, UI_DIM, iw - 150.0f);

        if (my.attr_pts > 0 || my.ab_pts > 0) {
            std::string pts = "Unspent:";
            if (my.attr_pts > 0) pts += " " + std::to_string(my.attr_pts) + " Attr";
            if (my.ab_pts > 0) pts += " " + std::to_string(my.ab_pts) + " Skill";
            t({x, y + 14.0f}, pts, 10, UI_GOLD, iw, 2);
        }
        y += 20.0f;
    }

    // 7. PARTY Table (all heroes: host + connected guests)
    {
        rule({x, y + 2.0f}, iw);
        y += 8.0f;
        int alive_n = 0;
        for (const PartyRow& pr : rows) if (pr.alive) alive_n++;
        std::string p_hdr = rows.size() > 1 ? ("PARTY  (" + std::to_string(rows.size()) + "/6)") : "PARTY";
        t({x, y + 13.0f}, p_hdr, 11, UI_BLUE);
        if (rows.size() > 1) {
            std::string al = std::to_string(alive_n) + "/" + std::to_string(rows.size()) + " alive";
            t({x, y + 13.0f}, al, 10, alive_n == (int)rows.size() ? UI_GREEN : UI_GOLD, iw, 2);
        }
        y += 18.0f;

        const bool show_ping = net_active || rows.size() > 1;
        const float col_hero = x + 8.0f;
        const float col_cls  = x + 126.0f;
        const float col_role = x + 236.0f;
        const float col_hp   = x + 298.0f;
        const float hp_w     = 144.0f;
        const float col_ad   = x + 448.0f;
        const float col_pot  = x + 522.0f;
        const float col_gold = x + 554.0f;
        const float gold_w   = show_ping ? 62.0f : (iw - (col_gold - x) - 8.0f);
        const float col_ping = x + 620.0f;
        const float ping_w   = iw - (col_ping - x) - 6.0f;

        t({col_hero, y + 10.0f}, "HERO", 9, UI_DIM);
        t({col_cls,  y + 10.0f}, "CLASS & LV", 9, UI_DIM);
        t({col_role, y + 10.0f}, "ROLE", 9, UI_DIM);
        t({col_hp,   y + 10.0f}, "LIFE", 9, UI_DIM, hp_w, 1);
        t({col_ad,   y + 10.0f}, "ATK / DEF", 9, UI_DIM, 70.0f, 1);
        t({col_pot,  y + 10.0f}, "POT", 9, UI_DIM, 30.0f, 1);
        t({col_gold, y + 10.0f}, "GOLD", 9, UI_DIM, gold_w, 2);
        if (show_ping) t({col_ping, y + 10.0f}, "PING", 9, UI_DIM, ping_w, 2);
        y += 15.0f;

        for (size_t i = 0; i < rows.size(); i++) {
            const PartyRow& pr = rows[i];
            Rectangle rb{x, y, iw, row_h - 2.0f};
            Color bg = pr.is_me ? Color{36, 32, 44, 240} : (i % 2 == 0 ? Color{22, 20, 27, 225} : Color{18, 17, 23, 215});
            Color brd = pr.is_me ? alpha(UI_GOLD, 0.7f) : alpha(UI_LINE, 0.55f);
            box(rb, bg, brd, 4.0f, 1.0f);

            float ty = rb.y + 16.0f;
            std::string tag = trim_name(pr.name, pr.is_me ? 11 : 14);
            if (pr.is_me && rows.size() > 1) tag += " *";
            t({col_hero, ty}, tag, 12, pr.alive ? class_color(pr.cls) : UI_DIM);
            t({col_cls, ty}, pr.cls + " LV " + std::to_string(pr.lv), 11, pr.alive ? UI_TEXT : UI_DIM);
            t({col_role, ty}, role_of(pr.cls), 10, pr.alive ? role_col(pr.cls) : UI_DIM);

            float ratio = pr.alive ? std::clamp((float)pr.hp / (float)pr.max_hp, 0.0f, 1.0f) : 0.0f;
            std::string hp_lbl;
            Color bcol = hp_col(ratio);
            if (pr.alive) {
                hp_lbl = short_num(pr.hp) + "/" + short_num(pr.max_hp);
            } else if (pr.rev_t > 0.0f) {
                ratio = std::clamp(pr.rev_t / 2.5f, 0.0f, 1.0f);
                bcol = UI_GREEN;
                hp_lbl = "REV " + std::to_string((int)(ratio * 100.0f)) + "%";
            } else {
                hp_lbl = "DOWN";
                bcol = UI_RED;
            }
            bar({col_hp, rb.y + 4.0f, hp_w, 15.0f}, ratio, bcol, hp_lbl);

            t({col_ad, ty}, short_num(pr.atk) + " / " + short_num(pr.def), 11, pr.alive ? UI_TEXT : UI_DIM, 70.0f, 1);
            t({col_pot, ty}, std::to_string(pr.pot), 11, pr.pot > 0 ? UI_TEXT : UI_DIM, 30.0f, 1);
            t({col_gold, ty}, short_num(pr.gold) + " G", 11, UI_GOLD, gold_w, 2);

            if (show_ping) {
                std::string ps = pr.ping_ms >= 0 ? (std::to_string(pr.ping_ms) + " ms") : "--";
                Color pc = pr.ping_ms < 0 ? UI_DIM : (pr.ping_ms <= 60 ? UI_GREEN : (pr.ping_ms <= 130 ? UI_GOLD : UI_RED));
                t({col_ping, ty}, ps, 10, pc, ping_w, 2);
            }
            y += row_h;
        }
    }

    // Footer hint
    std::string foot = "Hold " + cfg.key_name(ACT_INFO) + " to inspect floor, stats & party   |   Shows hero names on screen";
    t({r.x, r.y + r.height - 9.0f}, foot, 10, UI_DIM, r.width, 1);
}
