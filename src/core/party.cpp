// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Multi-hero LAN party (up to 6 heroes in the same room), floor gifts, and party curse voting.
// No Raylib here.
#include "world.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace {
std::string low_str(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = (char)std::tolower((unsigned char)c);
    return out;
}

std::string make_hid() {
    static uint32_t seq = 1;
    uint64_t t = (uint64_t)std::chrono::steady_clock::now().time_since_epoch().count();
    char buf[32];
    std::snprintf(buf, sizeof buf, "%08x%04x", (uint32_t)(t ^ (t >> 24)), (uint32_t)(seq++ & 0xffffu));
    return buf;
}

std::string eff_hid(const PartyHero& ph) {
    return ph.hid.empty() ? ("legacy:" + ph.name + ":" + ph.cls) : ph.hid;
}

bool owns_hero(const PartyHero& ph, const std::string& owner, const std::string& name) {
    if (!owner.empty() && !ph.owner.empty()) return ph.owner == owner;
    if (!name.empty() && low_str(ph.name) == low_str(name)) return true;
    return false;
}

// Pick a floor tile near c that is not already occupied by the host or another party hero.
V2i free_party_spot(const World& w, V2i c, int skip_pid = -1) {
    auto taken = [&](V2i p) {
        if ((int)w.hero.x == p.x && (int)w.hero.y == p.y) return true;
        for (const PartyHero& other : w.party) {
            if (other.pid == skip_pid) continue;
            if ((int)other.x == p.x && (int)other.y == p.y) return true;
        }
        return false;
    };
    for (int r = 1; r < 6; r++)
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++) {
                if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
                V2i spot{c.x + dx, c.y + dy};
                if (!w.map.solid(spot.x, spot.y) && !taken(spot)) return spot;
            }
    return c;
}
} // namespace

int World::party_join(int pid, const std::string& name, const std::string& cls) {
    for (const PartyHero& ph : party) if (ph.pid == pid) return pid;
    if (party.size() >= 5) return -1; // max 6 heroes total (1 host + 5 guests)
    const ClassDef* c = class_def(cls);
    if (!c) c = class_def("Warrior");
    // port: net.gd _take_back, a friend saved in this game gets the same hero back (same name and class)
    for (size_t i = 0; i < party_away.size(); i++) {
        if (party_away[i].name != name || party_away[i].cls != std::string(c->name)) continue;
        PartyHero ph = party_away[i];
        party_away.erase(party_away.begin() + (ptrdiff_t)i);
        ph.pid = pid;
        V2i spot = free_party_spot(*this, {(int)hero.x, (int)hero.y});
        ph.x = spot.x + 0.5f;
        ph.y = spot.y + 0.5f;
        party_ensure_full(ph);
        party_pull_full(ph);
        party.push_back(ph);
        dismiss_mercs_for_party();
        if (1 + (int)party.size() >= 6) stat_max("party6", 1);
        log_line = ph.name + " (" + ph.cls + ") is back in the party";
        return pid;
    }
    PartyHero ph;
    ph.pid = pid;
    ph.hid = make_hid();
    ph.name = name.empty() ? ("Hero" + std::to_string(pid)) : name;
    ph.cls = std::string(c->name);
    ph.hp = ph.max_hp = c->hp + (hero.lv - 1) * 4;
    ph.atk = c->atk + (hero.lv - 1);
    ph.def = c->def;
    ph.spd = c->spd;
    ph.lv = hero.lv;
    ph.best_fl = std::max(1, floor_num);
    for (int sl = 0; sl < SLOT_N; sl++) {
        Gear g;
        g.slot = sl;
        if (sl == WEAPON) g.kind = std::string(items::class_weapons(ph.cls)[0]);
        ph.gear[(size_t)sl] = g;
    }
    V2i spot = free_party_spot(*this, {(int)hero.x, (int)hero.y});
    ph.x = spot.x + 0.5f;
    ph.y = spot.y + 0.5f;
    party_ensure_full(ph);
    party_pull_full(ph);
    party.push_back(ph);
    dismiss_mercs_for_party();
    if (1 + (int)party.size() >= 6) stat_max("party6", 1);
    log_line = ph.name + " (" + ph.cls + ") joined the party";
    return pid;
}

std::vector<HeroOffer> World::party_offers_for(const std::string& owner, const std::string& name) const {
    std::vector<HeroOffer> out;
    for (const PartyHero& ph : party_away) {
        if (!owns_hero(ph, owner, name)) continue;
        HeroOffer o;
        o.hid = eff_hid(ph);
        o.name = ph.name;
        o.cls = ph.cls;
        o.lv = std::max(1, ph.lv);
        o.hp = std::max(0, ph.hp);
        o.max_hp = std::max(1, ph.max_hp);
        o.fl = std::max(1, ph.best_fl);
        o.gold = std::max(0, ph.gold);
        out.push_back(std::move(o));
    }
    std::sort(out.begin(), out.end(), [](const HeroOffer& a, const HeroOffer& b) {
        if (a.lv != b.lv) return a.lv > b.lv;
        return a.fl > b.fl;
    });
    if ((int)out.size() > MAX_GUEST_HERO_SLOTS) out.resize((size_t)MAX_GUEST_HERO_SLOTS);
    return out;
}

int World::party_join_saved(int pid, const std::string& hid, const std::string& owner, const std::string& name) {
    for (const PartyHero& ph : party) if (ph.pid == pid) return pid;
    if (party.size() >= 5) return -1;
    for (size_t i = 0; i < party_away.size(); i++) {
        if (!owns_hero(party_away[i], owner, name)) continue;
        if (eff_hid(party_away[i]) != hid) continue;
        PartyHero ph = party_away[i];
        party_away.erase(party_away.begin() + (ptrdiff_t)i);
        ph.pid = pid;
        if (ph.hid.empty()) ph.hid = make_hid();
        if (!owner.empty()) ph.owner = owner;
        ph.best_fl = std::max(ph.best_fl, std::max(1, floor_num));
        V2i spot = free_party_spot(*this, {(int)hero.x, (int)hero.y});
        ph.x = spot.x + 0.5f;
        ph.y = spot.y + 0.5f;
        ph.invuln = 2.0f;
        if (!ph.alive && is_safe) { ph.alive = true; ph.hp = ph.max_hp; ph.rev_t = 0.0f; }
        party_ensure_full(ph);
        party_pull_full(ph);
        party.push_back(ph);
        dismiss_mercs_for_party();
        if (1 + (int)party.size() >= 6) stat_max("party6", 1);
        log_line = ph.name + " (" + ph.cls + ") is back in the party";
        return pid;
    }
    return -1;
}

int World::party_join_new(int pid, const std::string& owner, const std::string& name, const std::string& cls) {
    for (const PartyHero& ph : party) if (ph.pid == pid) return pid;
    if (party.size() >= 5) return -1;
    int owned = 0;
    for (const PartyHero& ph : party_away) if (owns_hero(ph, owner, name)) owned++;
    if (owned >= MAX_GUEST_HERO_SLOTS) return -2; // all 6 hero slots for this player are full
    const ClassDef* c = class_def(cls);
    if (!c) c = class_def("Warrior");
    PartyHero ph;
    ph.pid = pid;
    ph.hid = make_hid();
    ph.owner = owner;
    ph.name = name.empty() ? ("Hero" + std::to_string(pid)) : name;
    ph.cls = std::string(c->name);
    ph.hp = ph.max_hp = c->hp + (hero.lv - 1) * 4;
    ph.atk = c->atk + (hero.lv - 1);
    ph.def = c->def;
    ph.spd = c->spd;
    ph.lv = hero.lv;
    ph.best_fl = std::max(1, floor_num);
    for (int sl = 0; sl < SLOT_N; sl++) {
        Gear g;
        g.slot = sl;
        if (sl == WEAPON) g.kind = std::string(items::class_weapons(ph.cls)[0]);
        ph.gear[(size_t)sl] = g;
    }
    V2i spot = free_party_spot(*this, {(int)hero.x, (int)hero.y});
    ph.x = spot.x + 0.5f;
    ph.y = spot.y + 0.5f;
    party_ensure_full(ph);
    party_pull_full(ph);
    party.push_back(ph);
    dismiss_mercs_for_party();
    if (1 + (int)party.size() >= 6) stat_max("party6", 1);
    log_line = ph.name + " (" + ph.cls + ") joined the party";
    return pid;
}

bool World::party_delete_saved(const std::string& hid, const std::string& owner, const std::string& name) {
    for (size_t i = 0; i < party_away.size(); i++) {
        if (!owns_hero(party_away[i], owner, name)) continue;
        if (eff_hid(party_away[i]) != hid) continue;
        party_away.erase(party_away.begin() + (ptrdiff_t)i);
        return true;
    }
    return false;
}

void World::party_leave(int pid, bool keep) {
    for (size_t i = 0; i < party.size(); i++) {
        if (party[i].pid == pid) {
            log_line = party[i].name + " left the party";
            if (keep) { // port: net.gd roster, the hero stays in the host's save (up to 6 per player)
                PartyHero saved = party[i];
                if (saved.hid.empty()) saved.hid = make_hid();
                saved.best_fl = std::max(saved.best_fl, std::max(1, floor_num));
                std::erase_if(party_away, [&](const PartyHero& a) {
                    if (!a.hid.empty() && !saved.hid.empty()) return a.hid == saved.hid;
                    return a.hid.empty() && a.name == saved.name && a.cls == saved.cls;
                });
                party_away.push_back(saved);
                if (party_away.size() > 48) party_away.erase(party_away.begin());
            }
            party.erase(party.begin() + (ptrdiff_t)i);
            std::erase_if(pings, [&](const Ping& g) { return g.pid == pid; });
            std::erase_if(minions, [&](const Minion& t) { return t.owner_pid == pid; });
            std::erase_if(grounds, [&](const Ground& g) { return g.owner_pid == pid; });
            if (curse_vote.active) curse_vote_check();
            return;
        }
    }
}

void World::party_to_away() {
    for (PartyHero& ph : party) {
        if (ph.hid.empty()) ph.hid = make_hid();
        ph.best_fl = std::max(ph.best_fl, std::max(1, floor_num));
        std::erase_if(party_away, [&](const PartyHero& a) {
            if (!a.hid.empty() && !ph.hid.empty()) return a.hid == ph.hid;
            return a.hid.empty() && a.name == ph.name && a.cls == ph.cls;
        });
        party_away.push_back(ph);
    }
    party.clear();
}

std::string World::party_name(int pid) const {
    if (pid == 1) return hero.name;
    for (const PartyHero& ph : party) if (ph.pid == pid) return ph.name;
    return "";
}

void World::add_ping(int pid, float x, float y, const std::string& k) {
    if (k != "go" && k != "foe" && k != "help" && k != "loot") return;
    if (!std::isfinite(x) || !std::isfinite(y)) return;
    std::string nm = party_name(pid);
    if (pid != 1 && nm.empty()) return; // port: players.has(pid)
    int n = 0;
    for (const Ping& g : pings) if (g.pid == pid) n++;
    if (n >= 3) { // no more than three marks each, the oldest goes
        for (size_t i = 0; i < pings.size(); i++)
            if (pings[i].pid == pid) { pings.erase(pings.begin() + (ptrdiff_t)i); break; }
    }
    tag_fx();
    Ping g;
    g.x = std::round(std::clamp(x, 0.0f, (float)map.w) * 10.0f) / 10.0f;
    g.y = std::round(std::clamp(y, 0.0f, (float)map.h) * 10.0f) / 10.0f;
    g.k = k;
    g.pid = pid;
    g.n = fx_seq;
    g.nm = nm;
    pings.push_back(g);
}

void World::shout(int pid, const std::string& msg) {
    float x = hero.x, y = hero.y;
    if (pid != 1) {
        const PartyHero* who = nullptr;
        for (const PartyHero& ph : party) if (ph.pid == pid) who = &ph;
        if (!who) return;
        x = who->x; y = who->y;
    }
    log_line = "[" + party_name(pid) + "]: " + msg;
    spawn_float(x, y - 0.5f, msg, 4);
}

void World::party_ensure_full(PartyHero& ph) {
    if (!ph.full_init) {
        const ClassDef* c = class_def(ph.cls);
        if (!c) c = class_def("Warrior");
        Hero& f = ph.full;
        f = Hero{};
        f.name = ph.name;
        f.cls = std::string(c->name);
        f.lv = std::max(1, ph.lv);
        f.hp = ph.hp > 0 ? ph.hp : (c->hp + (f.lv - 1) * 4);
        f.max_hp = std::max(f.hp, ph.max_hp > 0 ? ph.max_hp : (c->hp + (f.lv - 1) * 4));
        f.atk = ph.atk > 0 ? ph.atk : (c->atk + (f.lv - 1));
        f.def = ph.def;
        f.spd = ph.spd > 0.1f ? ph.spd : c->spd;
        f.crit = c->crit + et.crit / 100.0f;
        f.ls = c->ls + et.ls / 100.0f;
        f.vis = c->vis + (int)et.vis;
        bool fury = (f.cls == "Warrior" || f.cls == "Rogue" || f.cls == "Ranger");
        f.max_mp = fury ? 100.0f : (float)c->mp + (float)std::max(0, f.lv - 1) * 2.0f;
        f.mp = fury ? 0.0f : f.max_mp;
        f.pot = ph.pot;
        f.gold = ph.gold;
        f.best_fl = std::max(1, ph.best_fl);
        for (int sl = 0; sl < SLOT_N; sl++) {
            if (!ph.gear[(size_t)sl].kind.empty()) f.gear[(size_t)sl] = ph.gear[(size_t)sl];
            else {
                f.gear[(size_t)sl] = default_gear(sl);
                if (sl == WEAPON) f.gear[(size_t)sl].kind = std::string(items::class_weapons(f.cls)[0]);
            }
        }
        ph.gear = f.gear;
        ph.full_init = true;
    }
    Hero& f = ph.full;
    f.name = ph.name;
    f.x = ph.x; f.y = ph.y; f.fx = ph.fx; f.fy = ph.fy;
    f.hp = ph.hp; f.max_hp = ph.max_hp; f.atk = ph.atk; f.def = ph.def;
    f.lv = ph.lv; f.pot = ph.pot; f.gold = ph.gold; f.best_fl = ph.best_fl;
    f.spd = ph.spd; f.cd = ph.cd; f.invuln = ph.invuln; f.flash = ph.flash;
    f.alive = ph.alive; f.rev_t = ph.rev_t;
    f.gear = ph.gear;
}

void World::party_pull_full(PartyHero& ph) {
    if (!ph.full_init) return;
    const Hero& f = ph.full;
    ph.name = f.name;
    ph.cls = f.cls;
    ph.x = f.x; ph.y = f.y; ph.fx = f.fx; ph.fy = f.fy;
    ph.hp = f.hp; ph.max_hp = f.max_hp; ph.atk = f.atk; ph.def = f.def;
    ph.lv = f.lv; ph.pot = f.pot; ph.gold = f.gold;
    ph.best_fl = std::max(ph.best_fl, std::max(f.best_fl, std::max(1, floor_num)));
    ph.spd = f.spd; ph.cd = f.cd; ph.invuln = f.invuln; ph.flash = f.flash;
    ph.alive = f.alive; ph.rev_t = f.rev_t;
    ph.gear = f.gear;
    std::string wt = f.gear[WEAPON].kind.empty() ? std::string(items::class_weapons(f.cls)[0]) : f.gear[WEAPON].kind;
    const WeaponDef* wd = weapon_def(wt);
    int ga = 0, gd = 0;
    for (int s = 0; s < SLOT_N; s++) {
        const Gear& g = f.gear[(size_t)s];
        if (g.empty()) continue;
        if (s == WEAPON || items::stat_of(g.kind) == "atk") ga += g.v;
        if (items::stat_of(g.kind) == "def") gd += g.v;
    }
    float gm = curse_gear_mult();
    ph.disp_atk = std::max(1, (int)std::lround((float)f.atk * (wd ? wd->mult : 1.0f) +
                                               (float)std::lround((float)ga * gm) + (float)(f.m_atk - 1)));
    ph.disp_def = f.def + (int)std::lround((float)gd * gm) + f.m_def - 1;
}

void World::party_input(int pid, const Input& in) {
    bool want_next_floor = false;
    for (PartyHero& ph : party) {
        if (ph.pid != pid) continue;
        party_ensure_full(ph);
        if (!ph.alive) {
            ph.cd = std::max(0.0f, ph.cd - TICK_DT);
            ph.invuln = std::max(0.0f, ph.invuln - TICK_DT);
            ph.flash = std::max(0.0f, ph.flash - TICK_DT);
            ph.full.cd = ph.cd; ph.full.invuln = ph.invuln; ph.full.flash = ph.flash;
            return;
        }
        int prev_active = active_pid;
        active_pid = pid;
        std::swap(hero, ph.full);
        tick_hero_step(in);
        tag_fx();
        std::swap(hero, ph.full);
        active_pid = prev_active;
        party_pull_full(ph);
        if (ph.alive && (int)ph.x == stairs.x && (int)ph.y == stairs.y && stairs_unlocked())
            want_next_floor = true;
        break;
    }
    if (want_next_floor) next_floor();
}

bool World::party_bag_act(int pid, const std::string& cmd, int a1, int a2, const std::string& s) {
    if (cmd == "vote") return curse_vote_cast(pid, a1 != 0);
    if (cmd == "restart") {
        if (!any_hero_alive()) {
            restart_at_sanctuary();
            return true;
        }
        return false;
    }
    for (PartyHero& ph : party) {
        if (ph.pid != pid) continue;
        party_ensure_full(ph);
        int prev_active = active_pid;
        active_pid = pid;
        std::swap(hero, ph.full);
        bool ok = true;
        if (cmd == "eq") equip_inv_item(a1);
        else if (cmd == "uneq") unequip_item(a1);
        else if (cmd == "sell") sell_inv_item(a1);
        else if (cmd == "lock") lock_item(a1);
        else if (cmd == "sort") sort_inv();
        else if (cmd == "junk") sell_junk();
        else if (cmd == "all") sell_all_inv();
        else if (cmd == "aeq") toggle_auto_equip();
        else if (cmd == "sfl") toggle_bag_rule(true);
        else if (cmd == "swp") toggle_bag_rule(false);
        else if (cmd == "upg") upgrade_item(a1);
        else if (cmd == "ref") reforge_item(a1);
        else if (cmd == "drill") drill_socket(a1);
        else if (cmd == "unsock") unsocket_gem(a1, a2);
        else if (cmd == "sock") socket_gem(a1, s);
        else if (cmd == "fuse") fuse_gems(s);
        else if (cmd == "ext") extract_aspect(a1);
        else if (cmd == "imp") imprint_aspect(a1, s);
        else if (cmd == "att") attune_set(a1, s);
        else if (cmd == "void") infuse_void(a1, a2);
        else if (cmd == "off") equip_offhand(a1);
        else if (cmd == "drop") drop_gift_gear(a1);
        else if (cmd == "gold") drop_gift_gold(a1);
        else if (cmd == "ab") upgrade_ability(a1);
        else if (cmd == "aug") pick_aug(a1);
        else if (cmd == "attr") spend_attr(a1);
        else if (cmd == "slot") set_spell_slot(a1);
        else ok = false;
        tag_fx();
        std::swap(hero, ph.full);
        active_pid = prev_active;
        party_pull_full(ph);
        return ok;
    }
    return false;
}

void World::party_sync_floor() {
    for (size_t i = 0; i < party.size(); i++) {
        V2i spot = free_party_spot(*this, spawn, party[i].pid);
        party[i].x = spot.x + 0.5f;
        party[i].y = spot.y + 0.5f;
        party[i].best_fl = std::max(party[i].best_fl, std::max(1, floor_num));
        party[i].rev_t = 0.0f;
        if (is_safe) { party[i].alive = true; party[i].hp = party[i].max_hp; }
        else if (!party[i].alive) { party[i].alive = true; party[i].hp = std::max(1, party[i].max_hp / 2); }
        party_ensure_full(party[i]);
        party[i].full.rev_t = 0.0f;
        if (is_safe) {
            party[i].full.poison_t = 0; party[i].full.slow_t = 0; party[i].full.doom_t = 0;
            party[i].full.sta = STA_MAX;
            if (party[i].cls != "Warrior" && party[i].cls != "Rogue" && party[i].cls != "Ranger")
                party[i].full.mp = party[i].full.max_mp;
        }
        party_pull_full(party[i]);
    }
}

bool World::any_hero_alive() const {
    if (hero.alive) return true;
    for (const PartyHero& ph : party) {
        if (ph.pid == active_pid) {
            if (ph.full.alive) return true;
        } else if (ph.alive) {
            return true;
        }
    }
    return false;
}

void World::tick_party_revive() {
    constexpr float REVIVE_DIST = 1.45f;
    constexpr float REVIVE_TIME = 2.5f;
    float rate = 1.0f + et.revive / 100.0f;
    float hp_frac = std::clamp(0.5f + et.revhp / 100.0f, 0.1f, 1.0f);

    if (!hero.alive) {
        bool helper = false;
        for (const PartyHero& ph : party)
            if (ph.alive && std::hypot(ph.x - hero.x, ph.y - hero.y) <= REVIVE_DIST) { helper = true; break; }
        hero.rev_t = helper ? (hero.rev_t + TICK_DT * rate) : std::max(0.0f, hero.rev_t - TICK_DT * 0.5f);
        if (hero.rev_t >= REVIVE_TIME) {
            hero.alive = true;
            hero.hp = std::clamp((int)((float)hero.max_hp * hp_frac), 1, hero.max_hp);
            hero.invuln = 2.0f;
            hero.rev_t = 0.0f;
            hero.poison_t = 0.0f; hero.slow_t = 0.0f; hero.doom_t = 0.0f;
            spawn_float(hero.x, hero.y - 0.8f, "REVIVED!", 2);
            log_line = hero.name + " was revived";
        }
    } else {
        hero.rev_t = 0.0f;
    }

    for (size_t i = 0; i < party.size(); i++) {
        PartyHero& ph = party[i];
        if (ph.alive) {
            ph.rev_t = 0.0f;
            if (ph.full_init) ph.full.rev_t = 0.0f;
            continue;
        }
        bool helper = hero.alive && std::hypot(hero.x - ph.x, hero.y - ph.y) <= REVIVE_DIST;
        if (!helper) {
            for (size_t j = 0; j < party.size(); j++) {
                if (j == i || !party[j].alive) continue;
                if (std::hypot(party[j].x - ph.x, party[j].y - ph.y) <= REVIVE_DIST) { helper = true; break; }
            }
        }
        ph.rev_t = helper ? (ph.rev_t + TICK_DT * rate) : std::max(0.0f, ph.rev_t - TICK_DT * 0.5f);
        if (ph.full_init) ph.full.rev_t = ph.rev_t;
        if (ph.rev_t >= REVIVE_TIME) {
            party_ensure_full(ph);
            ph.full.alive = true;
            ph.full.hp = std::clamp((int)((float)ph.full.max_hp * hp_frac), 1, ph.full.max_hp);
            ph.full.invuln = 2.0f;
            ph.full.rev_t = 0.0f;
            ph.full.poison_t = 0.0f; ph.full.slow_t = 0.0f; ph.full.doom_t = 0.0f;
            party_pull_full(ph);
            spawn_float(ph.x, ph.y - 0.8f, "REVIVED!", 2);
            log_line = ph.name + " was revived";
        }
    }
}

void World::tick_party_auras() {
    if (party.empty()) return;
    constexpr float AURA_SHARE_R2 = 7.0f * 7.0f;
    struct Src { float x, y; int kind; }; // 0 Cleric, 1 Shaman, 2 Paladin
    Src srcs[6];
    int sn = 0;
    auto push_src = [&](bool alive, const std::string& cls, float x, float y) {
        if (!alive || sn >= 6) return;
        if (cls == "Cleric") srcs[sn++] = {x, y, 0};
        else if (cls == "Shaman") srcs[sn++] = {x, y, 1};
        else if (cls == "Paladin") srcs[sn++] = {x, y, 2};
    };
    push_src(hero.alive, hero.cls, hero.x, hero.y);
    for (const PartyHero& ph : party) push_src(ph.alive, ph.cls, ph.x, ph.y);
    if (sn == 0) return;

    auto apply_to = [&](Hero& h) {
        if (!h.alive) return;
        for (int i = 0; i < sn; i++) {
            float dx = h.x - srcs[i].x, dy = h.y - srcs[i].y;
            if (dx * dx + dy * dy > AURA_SHARE_R2) continue;
            if (srcs[i].kind == 0) h.grace_t = std::max(h.grace_t, 1.2f);
            else if (srcs[i].kind == 1) h.wind_t = std::max(h.wind_t, 1.2f);
            else h.prot_t = std::max(h.prot_t, 1.2f);
        }
    };
    apply_to(hero);
    for (PartyHero& ph : party) {
        if (!ph.alive) continue;
        party_ensure_full(ph);
        apply_to(ph.full);
    }
}

bool World::party_tank_intercept() const {
    for (const PartyHero& ph : party) {
        if (ph.pid == active_pid) {
            if (ph.full.alive && (ph.full.cls == "Warrior" || ph.full.cls == "Paladin") &&
                std::hypot(ph.full.x - hero.x, ph.full.y - hero.y) <= 2.5f)
                return true;
            continue;
        }
        if (!ph.alive) continue;
        if ((ph.cls == "Warrior" || ph.cls == "Paladin") && std::hypot(ph.x - hero.x, ph.y - hero.y) <= 2.5f)
            return true;
    }
    return false;
}

int World::drop_gift_gold(int amount) {
    amount = std::min(amount, hero.gold);
    if (amount <= 0) return 0;
    hero.gold -= amount;
    V2 at{hero.x + hero.fx * 0.7f, hero.y + hero.fy * 0.7f};
    if (!can_stand(at.x, at.y)) at = {hero.x, hero.y};
    Item g{};
    g.k = '$';
    g.x = at.x; g.y = at.y;
    g.v = amount;
    g.gift_pid = active_pid;
    g.drop_t = time_s;
    items.push_back(g);
    spawn_float(hero.x, hero.y - 0.6f, "-" + std::to_string(amount) + "G", 4);
    return amount;
}

bool World::drop_gift_gear(int inv_idx) {
    if (inv_idx < 0 || inv_idx >= (int)hero.inv.size()) return false;
    if (hero.inv[(size_t)inv_idx].lk) { log_line = hero.inv[(size_t)inv_idx].name + " is locked"; return false; }
    Gear g = hero.inv[(size_t)inv_idx];
    hero.inv.erase(hero.inv.begin() + (ptrdiff_t)inv_idx);
    V2 at{hero.x + hero.fx * 0.7f, hero.y + hero.fy * 0.7f};
    if (!can_stand(at.x, at.y)) at = {hero.x, hero.y};
    Item it{};
    it.k = 'G'; it.x = at.x; it.y = at.y; it.gear = g;
    it.gift_pid = active_pid;
    it.drop_t = time_s;
    items.push_back(it);
    spawn_float(hero.x, hero.y - 0.6f, "DROPPED", 4);
    return true;
}

bool World::curse_vote_start(const std::string& key) {
    if (curse_vote.active || !is_safe) return false;
    CurseInfo ci = curse_info(key);
    if (!ci.known) return false;
    int proposer = active_pid;
    std::string pname = party_name(proposer);
    if (pname.empty()) pname = hero.name.empty() ? "Hero" : hero.name;
    curse_vote = CurseVote{};
    curse_vote.active = true;
    curse_vote.key = key;
    curse_vote.by_pid = proposer;
    curse_vote.by_name = pname;
    curse_vote.yes_pids = {proposer};
    curse_vote.no_pids.clear();
    curse_vote.end_t = time_s + 20.0f;
    curse_vote.yes = 1;
    curse_vote.no = 0;
    curse_vote.left = 20.0f;
    log_line = pname + " wants to bind " + ci.name + ". Vote yes or no";
    curse_vote_check();
    return true;
}

bool World::curse_vote_cast(int pid, bool yes) {
    if (!curse_vote.active) return false;
    bool valid = (pid == 1);
    if (!valid) {
        for (const PartyHero& ph : party) if (ph.pid == pid) { valid = true; break; }
    }
    if (!valid) return false;
    auto has_pid = [](const std::vector<int>& v, int p) { return std::find(v.begin(), v.end(), p) != v.end(); };
    if (has_pid(curse_vote.yes_pids, pid) || has_pid(curse_vote.no_pids, pid)) return false;
    (yes ? curse_vote.yes_pids : curse_vote.no_pids).push_back(pid);
    curse_vote_check();
    return true;
}

bool World::curse_vote_cast(bool yes) {
    if (!curse_vote.active) return false;
    auto voted = [&](int p) {
        return std::find(curse_vote.yes_pids.begin(), curse_vote.yes_pids.end(), p) != curse_vote.yes_pids.end() ||
               std::find(curse_vote.no_pids.begin(), curse_vote.no_pids.end(), p) != curse_vote.no_pids.end();
    };
    if (!voted(active_pid)) return curse_vote_cast(active_pid, yes);
    if (!voted(1)) return curse_vote_cast(1, yes);
    for (const PartyHero& ph : party)
        if (!voted(ph.pid)) return curse_vote_cast(ph.pid, yes);
    return false;
}

void World::curse_vote_tick() {
    if (!curse_vote.active) return;
    if (!is_safe) { curse_vote = CurseVote{}; return; }
    curse_vote_check();
}

void World::curse_vote_check() {
    if (!curse_vote.active) return;
    auto in_party = [&](int p) {
        if (p == 1) return true;
        for (const PartyHero& ph : party) if (ph.pid == p) return true;
        return false;
    };
    int y = 0, n = 0;
    for (int p : curse_vote.yes_pids) if (in_party(p)) y++;
    for (int p : curse_vote.no_pids) if (in_party(p)) n++;
    curse_vote.yes = y;
    curse_vote.no = n;
    curse_vote.left = std::max(0.0f, curse_vote.end_t - time_s);
    int total = 1 + (int)party.size();
    int rem = std::max(0, total - y - n);
    bool decided = false, ok = false;
    if (y > n + rem) { decided = true; ok = true; }          // yes strictly outnumbers no even if rest say no
    else if (y + rem <= n) { decided = true; ok = false; }   // yes cannot strictly outnumber no
    else if (time_s >= curse_vote.end_t) { decided = true; ok = (y > n); } // time up: votes cast decide
    if (!decided) return;
    std::string k = curse_vote.key;
    int by = curse_vote.by_pid;
    curse_vote = CurseVote{};
    vote_out = VoteOut{k, ok, y, n, time_s};
    if (ok) {
        bind_curse(by, k);
    } else {
        CurseInfo ci = curse_info(k);
        log_line = "The party refused " + (ci.known ? ci.name : k) + ", " + std::to_string(y) + " yes and " + std::to_string(n) + " no";
    }
}
