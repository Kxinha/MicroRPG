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
        party.push_back(ph);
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
    party.push_back(ph);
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
        if (!ph.alive && is_safe) { ph.alive = true; ph.hp = ph.max_hp; }
        party.push_back(ph);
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
    party.push_back(ph);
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
        // Light an unlit brazier when a party hero steps on it
        int tx = (int)ph.x, ty = (int)ph.y;
        if (map.at(tx, ty) == tile::BRAZIER) {
            map.set(tx, ty, tile::BRAZIER_LIT);
            spawn_float((float)tx + 0.5f, (float)ty + 0.5f, "LIT!", 4);
        }
        if (in.aim_x != 0 || in.aim_y != 0) {
            V2 f = V2{in.aim_x, in.aim_y}.norm();
            ph.fx = f.x; ph.fy = f.y;
        }
        if (in.door) {
            int best_x = -1, best_y = -1;
            float best = 1.6f;
            int cx = (int)ph.x, cy = (int)ph.y;
            for (int y = cy - 2; y <= cy + 2; y++)
                for (int x = cx - 2; x <= cx + 2; x++) {
                    char c = map.at(x, y);
                    if (c != tile::DOOR && c != tile::DOOR_OPEN && c != tile::SECRET) continue;
                    float d = V2{(float)x + 0.5f - ph.x, (float)y + 0.5f - ph.y}.len();
                    if (d < best) { best = d; best_x = x; best_y = y; }
                }
            if (best_x >= 0) {
                char c = map.at(best_x, best_y);
                if (c == tile::SECRET) {
                    map.set(best_x, best_y, tile::FLOOR);
                    flow.clear();
                    spawn_float((float)best_x + 0.5f, (float)best_y + 0.5f, "SECRET!", 4);
                    log_line = "Found a secret vault";
                } else if (c == tile::DOOR) {
                    map.set(best_x, best_y, tile::DOOR_OPEN);
                    flow.clear();
                } else {
                    auto on = [&](float ox, float oy) { return (int)std::floor(ox) == best_x && (int)std::floor(oy) == best_y; };
                    bool blocked = on(hero.x, hero.y);
                    for (const PartyHero& o : party) if (on(o.x, o.y)) blocked = true;
                    for (const Enemy& e : enemies) if (on(e.x, e.y)) blocked = true;
                    if (!blocked) { map.set(best_x, best_y, tile::DOOR); flow.clear(); }
                }
            }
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
        party[i].best_fl = std::max(party[i].best_fl, std::max(1, floor_num));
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
