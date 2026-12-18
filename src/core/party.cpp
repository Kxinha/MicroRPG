// Multi-hero LAN party (up to 6 heroes in the same room), floor gifts, and party curse voting.
// No Raylib here.
#include "world.h"

#include <algorithm>
#include <cmath>

namespace {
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
        party.push_back(ph);
        if (1 + (int)party.size() >= 6) stat_max("party6", 1);
        log_line = ph.name + " (" + ph.cls + ") is back in the party";
        return pid;
    }
    PartyHero ph;
    ph.pid = pid;
    ph.name = name.empty() ? ("Hero" + std::to_string(pid)) : name;
    ph.cls = std::string(c->name);
    ph.hp = ph.max_hp = c->hp + (hero.lv - 1) * 4;
    ph.atk = c->atk + (hero.lv - 1);
    ph.def = c->def;
    ph.spd = c->spd;
    ph.lv = hero.lv;
    for (int sl = 0; sl < SLOT_N; sl++) {
        Gear g;
        g.slot = sl;
        if (sl == WEAPON) g.kind = std::string(items::class_weapons(ph.cls)[0]);
        ph.gear[(size_t)sl] = g;
    }
    V2i spot = free_party_spot(*this, {(int)hero.x, (int)hero.y});
    ph.x = spot.x + 0.5f;
    ph.y = spot.y + 0.5f;
    party.push_back(ph);
    if (1 + (int)party.size() >= 6) stat_max("party6", 1);
    log_line = ph.name + " (" + ph.cls + ") joined the party";
    return pid;
}

void World::party_leave(int pid, bool keep) {
    for (size_t i = 0; i < party.size(); i++) {
        if (party[i].pid == pid) {
            log_line = party[i].name + " left the party";
            if (keep) { // port: net.gd roster, the hero stays in the host's save
                std::erase_if(party_away, [&](const PartyHero& a) { return a.name == party[i].name && a.cls == party[i].cls; });
                party_away.push_back(party[i]);
                if (party_away.size() > 24) party_away.erase(party_away.begin()); // the oldest friend goes first
            }
            party.erase(party.begin() + (ptrdiff_t)i);
            std::erase_if(pings, [&](const Ping& g) { return g.pid == pid; });
            return;
        }
    }
}

void World::party_to_away() {
    for (PartyHero& ph : party) {
        std::erase_if(party_away, [&](const PartyHero& a) { return a.name == ph.name && a.cls == ph.cls; });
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

void World::party_input(int pid, const Input& in) {
    for (PartyHero& ph : party) {
        if (ph.pid != pid) continue;
        ph.cd = std::max(0.0f, ph.cd - TICK_DT);
        ph.invuln = std::max(0.0f, ph.invuln - TICK_DT);
        ph.flash = std::max(0.0f, ph.flash - TICK_DT);
        if (!ph.alive) return;

        V2 mv{in.dx, in.dy};
        if (mv.len() > 1.0f) mv = mv.norm();
        if (mv.len() > 0.01f) {
            move_body(ph.x, ph.y, mv.x * ph.spd * TICK_DT, mv.y * ph.spd * TICK_DT);
            if (in.aim_x == 0 && in.aim_y == 0) { ph.fx = mv.x; ph.fy = mv.y; }
        }
        if (in.aim_x != 0 || in.aim_y != 0) {
            V2 f = V2{in.aim_x, in.aim_y}.norm();
            ph.fx = f.x; ph.fy = f.y;
        }
        if (in.potion && ph.pot > 0 && ph.hp < ph.max_hp) {
            ph.pot--;
            ph.hp = std::min(ph.max_hp, ph.hp + potion_heal());
            spawn_float(ph.x, ph.y - 0.5f, "+HP", 2);
        }
        if (in.attack && ph.cd <= 0.0f) {
            const WeaponDef* wd = weapon_def(ph.gear[WEAPON].kind);
            if (!wd) wd = weapon_def("Sword");
            ph.cd = wd->cd;
            int dmg = std::max(1, (int)std::lround((float)ph.atk * wd->mult));
            V2 f = V2{ph.fx, ph.fy}.norm();
            if (f.len() < 0.1f) f = {1.0f, 0.0f};
            if (wd->ranged) {
                shots.push_back({ph.x + f.x * 0.4f, ph.y + f.y * 0.4f, f.x * wd->pspd, f.y * wd->pspd, wd->life, dmg, true, false, 0.0f});
                shots.back().look = shot_look(ph.gear[WEAPON].kind, ph.cls);
            } else {
                Slash blade{ph.x + f.x * wd->reach, ph.y + f.y * wd->reach, wd->rad, 0.15f, false};
                blade.ox = ph.x; blade.oy = ph.y; blade.swing = ph.gear[WEAPON].kind == "Spear" ? 's' : 'w';
                slashes.push_back(blade);
                for (Enemy& e : enemies) {
                    if (e.hp <= 0) continue;
                    if (std::hypot(e.x - ph.x, e.y - ph.y) <= wd->reach + wd->rad && has_los(ph.x, ph.y, e.x, e.y)) {
                        e.hp -= dmg;
                        e.flash = 0.14f;
                        spawn_float(e.x, e.y - 0.3f, std::to_string(dmg), 0);
                    }
                }
                sweep_dead();
            }
        }
        return;
    }
}

void World::party_sync_floor() {
    for (size_t i = 0; i < party.size(); i++) {
        V2i spot = free_party_spot(*this, spawn, party[i].pid);
        party[i].x = spot.x + 0.5f;
        party[i].y = spot.y + 0.5f;
        if (is_safe) { party[i].alive = true; party[i].hp = party[i].max_hp; }
        else if (!party[i].alive) { party[i].alive = true; party[i].hp = std::max(1, party[i].max_hp / 2); }
    }
}

bool World::party_tank_intercept() const {
    for (const PartyHero& ph : party) {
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
    items.push_back(it);
    spawn_float(hero.x, hero.y - 0.6f, "DROPPED", 4);
    return true;
}

bool World::curse_vote_start(const std::string& key) {
    if (curse_vote.active || !is_safe) return false;
    curse_vote = CurseVote{true, key, 1, 0, 20.0f};
    log_line = "Party vote started for curse " + key + " (1 yes, 0 no)";
    return true;
}

bool World::curse_vote_cast(bool yes) {
    if (!curse_vote.active) return false;
    if (yes) curse_vote.yes++;
    else curse_vote.no++;
    int total = 1 + (int)party.size();
    if (curse_vote.yes * 2 > total) {
        if (!curse_has(curse_vote.key)) curses.push_back(curse_vote.key);
        log_line = "Party bound curse " + curse_vote.key;
        curse_vote = CurseVote{};
        return true;
    }
    if (curse_vote.no * 2 >= total) {
        log_line = "Party refused curse " + curse_vote.key;
        curse_vote = CurseVote{};
        return true;
    }
    return false;
}
