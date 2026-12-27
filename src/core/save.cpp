// Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Save and load a run in the middle of a floor (port: save_mgr.gd + world.gd to_dict / from_dict).
// One function per struct serves both ways (Io.rd = reading), so every field is written once.
// What is only drawn (slashes, damage numbers) is not saved. Same save = same game from there on.
#include "save.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace {
constexpr int SAVE_VERSION = 1;

struct Io {
    bool rd;
    Json* j;
    const Json* in(const char* k) const { return j->get(k); }
    void f(const char* k, int& v) { if (rd) { if (auto p = in(k); p && p->type == Json::NUM) v = (int)p->n; } else j->o[k] = Json::num(v); }
    void f(const char* k, long& v) { if (rd) { if (auto p = in(k); p && p->type == Json::NUM) v = (long)p->n; } else j->o[k] = Json::num((double)v); }
    void f(const char* k, float& v) { if (rd) { if (auto p = in(k); p && p->type == Json::NUM) v = (float)p->n; } else j->o[k] = Json::num(v); }
    void f(const char* k, bool& v) { if (rd) { if (auto p = in(k); p && p->type == Json::BOOL) v = p->b; } else j->o[k] = Json::boolean(v); }
    void f(const char* k, std::string& v) { if (rd) { if (auto p = in(k); p && p->type == Json::STR) v = p->s; } else j->o[k] = Json::str(v); }
    void f(const char* k, char& v) {
        if (rd) { if (auto p = in(k); p && p->type == Json::STR && !p->s.empty()) v = p->s[0]; }
        else j->o[k] = Json::str(std::string(1, v));
    }
    void f(const char* k, uint64_t& v) { // 64 bits do not fit a double: kept as text
        if (rd) { if (auto p = in(k); p && p->type == Json::STR) v = std::strtoull(p->s.c_str(), nullptr, 10); }
        else j->o[k] = Json::str(std::to_string(v));
    }
    // a child object or array: created when writing, nullptr when reading and it is missing
    Json* child(const char* k, Json::Type t) {
        if (!rd) { j->o[k] = t == Json::ARR ? Json::array() : Json::object(); return &j->o[k]; }
        auto it = j->o.find(k);
        return it != j->o.end() && it->second.type == t ? &it->second : nullptr;
    }
};

void io_ints(Io& io, const char* k, int* v, size_t n) {
    Json* a = io.child(k, Json::ARR);
    if (!a) return;
    if (!io.rd) { for (size_t i = 0; i < n; i++) a->a.push_back(Json::num(v[i])); return; }
    for (size_t i = 0; i < n && i < a->a.size(); i++) v[i] = (int)a->a[i].n;
}
void io_floats(Io& io, const char* k, float* v, size_t n) {
    Json* a = io.child(k, Json::ARR);
    if (!a) return;
    if (!io.rd) { for (size_t i = 0; i < n; i++) a->a.push_back(Json::num(v[i])); return; }
    for (size_t i = 0; i < n && i < a->a.size(); i++) v[i] = (float)a->a[i].n;
}
template <class T> void io_enum(Io& io, const char* k, T& v) { int i = (int)v; io.f(k, i); v = (T)i; }

void io_gear(Io& io, Gear& g) {
    io.f("slot", g.slot); io.f("lk", g.lk); io.f("kind", g.kind); io.f("tier", g.tier); io.f("v", g.v);
    io.f("up", g.up); io.f("v0", g.v0); io.f("asp", g.asp); io.f("set_k", g.set_k); io.f("rs", g.rs); io.f("name", g.name);
    io_ints(io, "mods", g.mods.data(), g.mods.size());
    if (Json* a = io.child("so", Json::ARR)) {
        if (!io.rd) for (const std::string& s : g.so) a->a.push_back(Json::str(s));
        else { g.so.clear(); for (const Json& v : a->a) g.so.push_back(v.s); }
    }
    if (Json* sp = io.child("sps", Json::ARR)) {
        if (!io.rd) for (const std::string& s : g.sps) sp->a.push_back(Json::str(s));
        else { g.sps.clear(); for (const Json& v : sp->a) g.sps.push_back(v.s); }
    }
}

// a list of structs: fn(Io&, T&) per element
template <class T, class F> void io_list(Io& io, const char* k, std::vector<T>& v, F fn) {
    Json* a = io.child(k, Json::ARR);
    if (!a) return;
    if (!io.rd) {
        for (T& x : v) { a->a.push_back(Json::object()); Io sub{false, &a->a.back()}; fn(sub, x); }
        return;
    }
    v.clear();
    for (Json& e : a->a) {
        if (e.type != Json::OBJ) continue;
        v.emplace_back();
        Io sub{true, &e};
        fn(sub, v.back());
    }
}

void io_hero(Io& io, Hero& h) {
    io.f("cls", h.cls); io.f("hname", h.name);
    io.f("m_atk", h.m_atk); io.f("m_def", h.m_def); io.f("m_atk_xp", h.m_atk_xp); io.f("m_def_xp", h.m_def_xp);
    if (Json* g = io.child("gear", Json::ARR)) {
        if (!io.rd) for (Gear& x : h.gear) { g->a.push_back(Json::object()); Io sub{false, &g->a.back()}; io_gear(sub, x); }
        else for (size_t i = 0; i < h.gear.size() && i < g->a.size(); i++) { Io sub{true, &g->a[i]}; io_gear(sub, h.gear[i]); }
    }
    io_list(io, "inv", h.inv, io_gear);
    io.f("bag", h.bag); io.f("aeq", h.auto_equip); io.f("sfl", h.sell_full); io.f("swp", h.swap_worst);
    io.f("x", h.x); io.f("y", h.y); io.f("fx", h.fx); io.f("fy", h.fy);
    io.f("hp", h.hp); io.f("max_hp", h.max_hp); io.f("atk", h.atk); io.f("def", h.def);
    io.f("spd", h.spd); io.f("crit", h.crit); io.f("ls", h.ls); io.f("vis", h.vis);
    io.f("pot", h.pot); io.f("gold", h.gold); io.f("kills", h.kills); io.f("xp", h.xp); io.f("lv", h.lv); io.f("tp", h.tp);
    io.f("arm_hp", h.arm_hp);
    io_ints(io, "at", h.at.data(), h.at.size());
    io_ints(io, "ab", h.ab.data(), h.ab.size());
    for (int i = 0; i < AB_N; i++) io_ints(io, ("aug" + std::to_string(i)).c_str(), h.aug[(size_t)i].data(), AUG_N);
    io.f("combo", h.combo); io.f("combo_t", h.combo_t); io.f("relics", h.relics); io.f("best_fl", h.best_fl); io.f("boss_kills", h.boss_kills);
    io.f("u_atk", h.u_atk); io.f("u_hp", h.u_hp); io.f("u_def", h.u_def); io.f("u_spd", h.u_spd);
    io.f("phx", h.phx); io.f("swf", h.swf); io.f("udf", h.udf); io.f("knuckle_n", h.knuckle_n); io.f("cd", h.cd); io.f("invuln", h.invuln); io.f("alive", h.alive); io.f("rev_t", h.rev_t); io.f("ported", h.ported);
    io_ints(io, "ve", h.ve.data(), h.ve.size());
    if (Json* gm = io.child("gems", Json::OBJ)) {
        if (!io.rd) for (const auto& kv : h.gems) gm->o[kv.first] = Json::num(kv.second);
        else { h.gems.clear(); for (const auto& kv : gm->o) if ((int)kv.second.n > 0) h.gems[kv.first] = (int)kv.second.n; }
    }
    if (Json* st = io.child("stats", Json::OBJ)) {
        if (!io.rd) for (const auto& kv : h.stats) st->o[kv.first] = Json::num(kv.second);
        else { h.stats.clear(); for (const auto& kv : st->o) h.stats[kv.first] = (int)kv.second.n; }
    }
    if (Json* bk = io.child("book", Json::ARR)) {
        if (!io.rd) for (const std::string& s : h.book) bk->a.push_back(Json::str(s));
        else { h.book.clear(); for (const Json& v : bk->a) h.book.push_back(v.s); }
    }
    if (Json* sl = io.child("sl", Json::ARR)) {
        if (!io.rd) for (int i = 0; i < 5; i++) sl->a.push_back(Json::str(h.sl[(size_t)i]));
        else { for (int i = 0; i < 5 && i < (int)sl->a.size(); i++) h.sl[(size_t)i] = sl->a[(size_t)i].s; }
    }
    if (Json* mc = io.child("mcd", Json::OBJ)) {
        if (!io.rd) for (const auto& kv : h.mcd) mc->o[kv.first] = Json::num(kv.second);
        else { h.mcd.clear(); for (const auto& kv : mc->o) if (kv.second.n > 0) h.mcd[kv.first] = (float)kv.second.n; }
    }
    if (Json* a = io.child("aspb", Json::ARR)) {
        if (!io.rd) for (const std::string& s : h.aspb) a->a.push_back(Json::str(s));
        else { h.aspb.clear(); for (const Json& v : a->a) h.aspb.push_back(v.s); }
    }
    if (Json* a = io.child("setb", Json::ARR)) {
        if (!io.rd) for (const std::string& s : h.setb) a->a.push_back(Json::str(s));
        else { h.setb.clear(); for (const Json& v : a->a) h.setb.push_back(v.s); }
    }
    if (Json* a = io.child("ms", Json::ARR)) {
        if (!io.rd) for (int v : h.ms) a->a.push_back(Json::num(v));
        else { h.ms.clear(); for (const Json& v : a->a) h.ms.push_back((int)v.n); }
    }
    io.f("poison_t", h.poison_t); io.f("poison_tick", h.poison_tick); io.f("psn_d", h.psn_d); io.f("slow_t", h.slow_t);
    io.f("mp", h.mp); io.f("max_mp", h.max_mp); io.f("sta", h.sta); io.f("sta_t", h.sta_t); io.f("winded", h.winded);
    io.f("dash_cd", h.dash_cd); io.f("dash_t", h.dash_t); io.f("ddx", h.ddx); io.f("ddy", h.ddy);
    io.f("skill_cd", h.skill_cd); io.f("taunt_t", h.taunt_t); io.f("doom_t", h.doom_t); io.f("doom", h.doom); io.f("doom_tick", h.doom_tick);
    io_floats(io, "sp_cd", h.sp_cd.data(), h.sp_cd.size());
    io.f("chan_t", h.chan_t); io.f("chan_max", h.chan_max); io.f("chan_i", h.chan_i); io.f("venom", h.venom); io.f("venom_m", h.venom_m);
    io.f("rage_t", h.rage_t); io.f("haste_t", h.haste_t); io.f("guard_t", h.guard_t); io.f("hide_t", h.hide_t);
    io.f("angel_t", h.angel_t); io.f("ward_t", h.ward_t); io.f("renew_t", h.renew_t); io.f("spirit_t", h.spirit_t);
    io.f("grace_t", h.grace_t); io.f("wind_t", h.wind_t); io.f("prot_t", h.prot_t); io.f("bone", h.bone); io.f("bone_t", h.bone_t);
    io.f("hot", h.hot); io.f("aura_t", h.aura_t); io.f("ult", h.ult); io.f("ult_f", h.ult_f); io.f("ult_g", h.ult_g);
    io.f("hits", h.hits); io.f("aim_d", h.aim_d);
    io.f("pyl", h.pyl); io.f("pyl_t", h.pyl_t); io.f("zap_t", h.zap_t);
    io.f("bld_t", h.bld_t); io.f("bld_d", h.bld_d); io.f("bld_acc", h.bld_acc);
    io.f("hbl_t", h.hbl_t); io.f("hbl_d", h.hbl_d); io.f("hbu_t", h.hbu_t); io.f("hbu_d", h.hbu_d);
    io.f("sun_t", h.sun_t); io.f("daz_t", h.daz_t); io.f("wit_t", h.wit_t);
    io.f("asc", h.asc); io.f("has_pet", h.has_pet); io.f("pet_x", h.pet_x); io.f("pet_y", h.pet_y);
}

void io_enemy(Io& io, Enemy& e) {
    io.f("id", e.id); io.f("k", e.k); io.f("name", e.name); io_enum(io, "ai", e.ai);
    io.f("x", e.x); io.f("y", e.y); io.f("hx", e.hx); io.f("hy", e.hy);
    io.f("hp", e.hp); io.f("max_hp", e.max_hp); io.f("atk", e.atk); io.f("spd", e.spd); io.f("cd", e.cd);
    io.f("hunt_t", e.hunt_t); io.f("burn_t", e.burn_t); io.f("burn_tick", e.burn_tick); io.f("burn_d", e.burn_d);
    io.f("stun_t", e.stun_t); io.f("slow_t", e.slow_t); io.f("chase", e.chase);
    io.f("mem_x", e.mem_x); io.f("mem_y", e.mem_y); io.f("mem_t", e.mem_t);
    io.f("tele_t", e.tele_t); io.f("chg_t", e.chg_t); io.f("chg_dx", e.chg_dx); io.f("chg_dy", e.chg_dy);
    io.f("pat_t", e.pat_t); io.f("pat_dx", e.pat_dx); io.f("pat_dy", e.pat_dy); io.f("fuse", e.fuse);
    io.f("boom", e.boom); io.f("paid", e.paid); io.f("face_x", e.face_x); io.f("face_y", e.face_y);
    io.f("minion", e.minion); io.f("life", e.life); io.f("blk", e.blk); io.f("shred_t", e.shred_t); io.f("shred_m", e.shred_m);
    io.f("boss", e.boss); io.f("elite", e.elite); io.f("affix", e.affix); io.f("affix2", e.affix2);
    io.f("shd", e.shd); io.f("orb_t", e.orb_t); io.f("blink_t", e.blink_t); io.f("split", e.split); io.f("stk", e.stk); io.f("rune", e.rune); io.f("mim", e.mim); io.f("risen", e.risen);
    io.f("asleep", e.asleep); io.f("nokb", e.nokb); io.f("boss_kind", e.boss_kind); io.f("rk", e.rk);
    io.f("psn_t", e.psn_t); io.f("psn_tick", e.psn_tick); io.f("psn_d", e.psn_d); io.f("dtn_t", e.dtn_t); io.f("tnt_t", e.tnt_t);
    io.f("enr", e.enr); io.f("sp_t", e.sp_t); io.f("zn_t", e.zn_t); io.f("mech_t", e.mech_t); io.f("cr_t", e.cr_t); io.f("mech_n", e.mech_n); io.f("cr_pid", e.cr_pid);
    io.f("dw", e.dw); io.f("dwk", e.dwk); io.f("iron", e.iron); io.f("pk_drop", e.pk_drop); io.f("sg", e.sg); io.f("atk0", e.atk0); io.f("vg", e.vg);
    io.f("wanted", e.wanted); io.f("nem", e.nem); io.f("gf", e.gf);
    io.f("bld_t", e.bld_t); io.f("bld_tick", e.bld_tick); io.f("bld_d", e.bld_d); io.f("hd", e.hd); io.f("trial_e", e.trial_e);
}

void io_item(Io& io, Item& it) {
    io.f("k", it.k); io.f("x", it.x); io.f("y", it.y); io.f("v", it.v); io.f("sec", it.sec); io.f("mim", it.mim); io.f("mk", it.mk);
    int bm = (int)it.bought_mask; io.f("bm", bm); it.bought_mask = (uint32_t)bm;
    io.f("op", it.owner_pid); io.f("gf", it.gift_pid); io.f("t0", it.drop_t);
    if (it.k == 'G' || it.k == 'M' || io.rd) if (Json* g = io.child("gear", Json::OBJ)) { Io sub{io.rd, g}; io_gear(sub, it.gear); }
}

void io_rune(Io& io, Rune& r) { io.f("x", r.x); io.f("y", r.y); io.f("st", r.st); io.f("chg", r.chg); }
void io_portal(Io& io, Portal& p) { io.f("x", p.x); io.f("y", p.y); io.f("pair", p.pair); }
void io_party(Io& io, PartyHero& ph) {
    io.f("pid", ph.pid); io.f("hid", ph.hid); io.f("owner", ph.owner);
    io.f("name", ph.name); io.f("cls", ph.cls);
    io.f("x", ph.x); io.f("y", ph.y); io.f("fx", ph.fx); io.f("fy", ph.fy);
    io.f("hp", ph.hp); io.f("max_hp", ph.max_hp); io.f("atk", ph.atk); io.f("def", ph.def);
    io.f("lv", ph.lv); io.f("pot", ph.pot); io.f("best_fl", ph.best_fl); io.f("gold", ph.gold);
    io.f("spd", ph.spd); io.f("alive", ph.alive); io.f("rev_t", ph.rev_t);
    if (Json* g = io.child("gear", Json::ARR)) {
        if (!io.rd) for (Gear& x : ph.gear) { g->a.push_back(Json::object()); Io sub{false, &g->a.back()}; io_gear(sub, x); }
        else for (size_t i = 0; i < ph.gear.size() && i < g->a.size(); i++) { Io sub{true, &g->a[i]}; io_gear(sub, ph.gear[i]); }
    }
    if (!io.rd) {
        if (ph.full_init) {
            if (Json* fh = io.child("full", Json::OBJ)) { Io sub{false, fh}; io_hero(sub, ph.full); }
        }
    } else if (Json* fh = io.child("full", Json::OBJ)) {
        Io sub{true, fh};
        io_hero(sub, ph.full);
        ph.full_init = true;
    }
}

void io_ping(Io& io, Ping& g) {
    io.f("x", g.x); io.f("y", g.y); io.f("t", g.t); io.f("k", g.k); io.f("pid", g.pid); io.f("nm", g.nm);
    int n = (int)g.n; io.f("n", n); g.n = (uint32_t)n;
}

void io_zone(Io& io, Zone& z) {
    io.f("x", z.x); io.f("y", z.y); io.f("rad", z.rad); io.f("t", z.t); io.f("max", z.max); io.f("dmg", z.dmg);
    io.f("slow", z.slow); io.f("soak", z.soak);
}

void io_ground(Io& io, Ground& g) {
    io_enum(io, "kind", g.kind);
    io.f("x", g.x); io.f("y", g.y); io.f("t", g.t); io.f("life", g.life); io.f("cd", g.cd); io.f("dmg", g.dmg);
    io.f("r", g.r); io.f("st", g.st); io.f("m", g.m); io.f("nu", g.nu); io.f("opid", g.owner_pid);
}

void io_minion(Io& io, Minion& t) {
    io.f("mk", t.mk); io.f("x", t.x); io.f("y", t.y); io.f("t", t.t); io.f("life", t.life); io.f("cd", t.cd);
    io.f("hit_t", t.hit_t); io.f("dmg", t.dmg); io.f("hp", t.hp); io.f("mhp", t.mhp); io.f("m", t.m); io.f("r", t.r);
    io.f("area", t.area); io.f("dur", t.dur);
    io.f("roar", t.roar); io.f("army", t.army); io.f("merc", t.merc); io.f("mn", t.mn); io.f("until", t.until); io.f("fade", t.fade); io.f("opid", t.owner_pid);
}

void io_shot(Io& io, Shot& s) {
    io.f("x", s.x); io.f("y", s.y); io.f("vx", s.vx); io.f("vy", s.vy); io.f("t", s.t); io.f("dmg", s.dmg);
    io.f("from_hero", s.from_hero); io.f("crit", s.crit); io.f("fury", s.fury); io.f("pierce", s.pierce);
    io.f("stun", s.stun); io.f("psn", s.psn); io.f("boom", s.boom); io.f("boom_dmg", s.boom_dmg);
    io.f("bf_t", s.bf_t); io.f("bf_r", s.bf_r); io.f("bf_dmg", s.bf_dmg); io.f("el", s.el); io.f("opid", s.owner_pid);
    Json* a = io.child("hit", Json::ARR);
    if (!a) return;
    if (!io.rd) for (int id : s.hit_ids) a->a.push_back(Json::num(id));
    else for (const Json& v : a->a) s.hit_ids.push_back((int)v.n);
}

void io_world(Io& io, World& w) {
    io.f("seed", w.map_seed); io.f("mode", w.mode); io.f("won", w.won); io.f("day", w.daily_day); io.f("drk", w.daily_ranked); io.f("gambles", w.gambles); io.f("hell_pot", w.hell_pot);
    io.f("curse_won", w.curse_won); io.f("hell_wish", w.hell_wish); io.f("void_wish", w.void_wish); io.f("pact", w.pact); io.f("mkt_w", w.mkt_w);
    io.f("last_sanct", w.last_sanctuary);
    io.f("cv_act", w.curse_vote.active); io.f("cv_k", w.curse_vote.key); io.f("cv_by", w.curse_vote.by_pid);
    io.f("cv_nm", w.curse_vote.by_name); io.f("cv_end", w.curse_vote.end_t);
    io.f("cv_y", w.curse_vote.yes); io.f("cv_n", w.curse_vote.no); io.f("cv_l", w.curse_vote.left);
    if (Json* vy = io.child("cv_yp", Json::ARR)) {
        if (!io.rd) for (int p : w.curse_vote.yes_pids) vy->a.push_back(Json::num(p));
        else { w.curse_vote.yes_pids.clear(); for (const Json& v : vy->a) w.curse_vote.yes_pids.push_back((int)v.n); }
    }
    if (Json* vn = io.child("cv_np", Json::ARR)) {
        if (!io.rd) for (int p : w.curse_vote.no_pids) vn->a.push_back(Json::num(p));
        else { w.curse_vote.no_pids.clear(); for (const Json& v : vn->a) w.curse_vote.no_pids.push_back((int)v.n); }
    }
    io.f("vo_k", w.vote_out.key); io.f("vo_ok", w.vote_out.ok); io.f("vo_y", w.vote_out.yes); io.f("vo_n", w.vote_out.no); io.f("vo_t", w.vote_out.t);
    io.f("bn_k", w.bounty.k); io.f("bn_need", w.bounty.need); io.f("bn_have", w.bounty.have); io.f("bn_t0", w.bounty.t0);
    io.f("bn_lim", w.bounty.lim); io.f("bn_done", w.bounty.done); io.f("bn_fail", w.bounty.fail); io.f("bn_id", w.bounty.id);
    io.f("nm_act", w.nemesis.active); io.f("nm_k", w.nemesis.k); io.f("nm_nm", w.nemesis.nm); io.f("nm_af", w.nemesis.af);
    io.f("nm_lv", w.nemesis.lv); io.f("nm_due", w.nemesis.due);
    io.f("ev_k", w.event.k); io.f("ev_t", w.event.t); io.f("ev_wave", w.event.wave);
    io.f("ev_next", w.event.next); io.f("ev_left", w.event.left); io.f("ev_done", w.event.done);
    io.f("ev_x", w.event.x); io.f("ev_y", w.event.y); io.f("ev_sold", w.event.offer_sold);
    int evm = (int)w.event.offer_mask; io.f("ev_mask", evm); w.event.offer_mask = (uint32_t)evm;
    io.f("ev_price", w.event.offer_price); io.f("ev_has", w.event.has_offer);
    io.f("tr_on", w.trial.present); io.f("tr_x", w.trial.x); io.f("tr_y", w.trial.y);
    io.f("tr_chg", w.trial.chg); io.f("tr_w", w.trial.wave); io.f("tr_l", w.trial.left);
    if (Json* cu = io.child("curses", Json::ARR)) {
        if (!io.rd) for (const std::string& s : w.curses) cu->a.push_back(Json::str(s));
        else { w.curses.clear(); for (const Json& v : cu->a) w.curses.push_back(v.s); }
    }
    io.f("floor", w.floor_num); io.f("layout", w.layout);
    if (io.rd && w.last_sanctuary <= 1 && w.floor_num >= 10) w.last_sanctuary = (w.floor_num / 10) * 10;
    io.f("mutator", w.mutator); io.f("mut_s0", w.mut_sub[0]); io.f("mut_s1", w.mut_sub[1]);
    io.f("col_t0", w.col_t0); io.f("col_r0", w.col_r0); io.f("col_dur", w.col_dur); io.f("mut_paid", w.mut_paid);
    io.f("rp_act", w.reaper.active); io.f("rp_on", w.reaper.on); io.f("rp_left", w.reaper.left);
    io.f("rp_x", w.reaper.x); io.f("rp_y", w.reaper.y); io.f("rp_cd", w.reaper.cd); io.f("void_t", w.void_t);
    io.f("dark", w.dark); io.f("safe", w.is_safe);
    io.f("rng_state", w.rng.state); io.f("rng_inc", w.rng.inc);
    io.f("need_kills", w.need_kills); io.f("floor_kills", w.floor_kills); io.f("tick_n", w.tick_n); io.f("time_s", w.time_s);
    io.f("next_eid", w.next_eid); io.f("log", w.log_line); io.f("ground_src", w.ground_src);
    io.f("spawn_x", w.spawn.x); io.f("spawn_y", w.spawn.y); io.f("stairs_x", w.stairs.x); io.f("stairs_y", w.stairs.y);
    // the map as one text row per line, explored as a string of 0 and 1
    int mw = w.map.w, mh = w.map.h;
    io.f("map_w", mw); io.f("map_h", mh);
    std::string tiles(w.map.t.begin(), w.map.t.end()), seen;
    for (uint8_t e : w.explored) seen += e ? '1' : '0';
    io.f("tiles", tiles); io.f("explored", seen);
    if (io.rd) {
        if (mw <= 0 || mh <= 0 || (int)tiles.size() != mw * mh) return; // broken: World::load says no
        w.map.reset(mw, mh, tile::WALL);
        w.map.t.assign(tiles.begin(), tiles.end());
        w.explored.assign((size_t)(mw * mh), 0);
        for (size_t i = 0; i < seen.size() && i < w.explored.size(); i++) w.explored[i] = seen[i] == '1';
    }
    // the path field of the monsters (recomputed every 0.3 s, saved so a load plays the same)
    io.f("flow_x", w.flow_from.x); io.f("flow_y", w.flow_from.y); io.f("flow_time", w.flow_time);
    if (Json* a = io.child("flow", Json::ARR)) {
        if (!io.rd) for (int v : w.flow) a->a.push_back(Json::num(v));
        else { w.flow.clear(); for (const Json& v : a->a) w.flow.push_back((int)v.n); }
    }
    if (Json* h = io.child("hero", Json::OBJ)) { Io sub{io.rd, h}; io_hero(sub, w.hero); }
    io_list(io, "enemies", w.enemies, io_enemy);
    io_list(io, "items", w.items, io_item);
    io_list(io, "zones", w.zones, io_zone);
    io_list(io, "grounds", w.grounds, io_ground);
    io_list(io, "minions", w.minions, io_minion);
    io_list(io, "shots", w.shots, io_shot);
    io_list(io, "runes", w.runes, io_rune);
    io_list(io, "portals", w.portals, io_portal);
    io_list(io, "party", w.party, io_party);
    io_list(io, "away", w.party_away, io_party);
    io_list(io, "pings", w.pings, io_ping);
}
} // namespace

// port: the meta of a slot shows on the load screen without reading the whole world
std::string save_text(const World& w) {
    Json root = Json::object();
    root.o["version"] = Json::num(SAVE_VERSION);
    Json meta = Json::object();
    meta.o["floor"] = Json::num(w.floor_num);
    meta.o["biome"] = Json::str(w.biome_name());
    meta.o["cls"] = Json::str(w.hero.cls);
    meta.o["lv"] = Json::num(w.hero.lv);
    meta.o["gold"] = Json::num(w.hero.gold);
    meta.o["mode"] = Json::str(w.mode);
    meta.o["goal"] = Json::num(w.goal_floor());
    meta.o["won"] = Json::boolean(w.won);
    meta.o["alive"] = Json::boolean(w.hero.alive);
    meta.o["day"] = Json::str(w.daily_day);
    meta.o["name"] = Json::str(w.hero.name);
    if (!w.party.empty() || !w.party_away.empty()) { // port: save_mgr.gd save_mp meta.friends, [name, class, level]
        Json fr = Json::array();
        for (const auto* list : {&w.party, &w.party_away})
            for (const PartyHero& ph : *list) {
                Json one = Json::array();
                one.a.push_back(Json::str(ph.name));
                one.a.push_back(Json::str(ph.cls));
                one.a.push_back(Json::num(ph.lv));
                fr.a.push_back(std::move(one));
            }
        meta.o["friends"] = std::move(fr);
    }
    root.o["meta"] = meta;
    root.o["world"] = Json::object();
    Io io{false, &root.o["world"]};
    io_world(io, const_cast<World&>(w)); // writing only reads the world
    return root.dump();
}

bool load_text(const std::string& text, World& w) {
    Json root;
    if (!Json::parse(text, root)) return false;
    const Json* wj = root.get("world");
    if (!wj || wj->type != Json::OBJ) return false;
    World fresh;
    Io io{true, const_cast<Json*>(wj)};
    io_world(io, fresh);
    if (fresh.map.w <= 0 || fresh.map.t.size() != (size_t)(fresh.map.w * fresh.map.h)) return false;
    if (fresh.mode != "DAILY") fresh.daily_day.clear(); // port: world.gd from_dict, the day belongs to a Daily run only
    fresh.daily_ranked = fresh.daily_ranked && !fresh.daily_day.empty();
    w = std::move(fresh);
    w.vis_key.clear();
    w.refresh_visibility();
    return true;
}

SaveMeta read_meta(const std::string& text) {
    SaveMeta m;
    Json root;
    if (!Json::parse(text, root)) return m;
    const Json* mj = root.get("meta");
    if (!mj) return m;
    m.ok = true;
    if (auto p = mj->get("floor")) m.floor = (int)p->n;
    if (auto p = mj->get("lv")) m.lv = (int)p->n;
    if (auto p = mj->get("gold")) m.gold = (int)p->n;
    if (auto p = mj->get("cls")) m.cls = p->s;
    if (auto p = mj->get("biome")) m.biome = p->s;
    if (auto p = mj->get("mode")) m.mode = p->s;
    if (auto p = mj->get("goal")) m.goal = (int)p->n;
    if (auto p = mj->get("won")) m.won = p->b;
    if (auto p = mj->get("alive")) m.alive = p->b;
    else if (auto wj = root.get("world"))
        if (auto hj = wj->get("hero"))
            if (auto ap = hj->get("alive")) m.alive = ap->b;
    if (auto p = mj->get("day")) m.day = p->s;
    if (auto p = mj->get("name")) m.name = p->s;
    if (auto p = mj->get("friends"); p && p->type == Json::ARR)
        for (const Json& f : p->a)
            if (f.type == Json::ARR && f.a.size() >= 3)
                m.friends.push_back(f.a[0].s + " " + f.a[1].s + " " + std::to_string((int)f.a[2].n));
    return m;
}

// port: written to a .tmp first and renamed, so a crash while writing never eats the old save
bool save_file(const World& w, const std::string& path) {
    std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << save_text(w);
        if (!f.good()) return false;
    }
    // std::filesystem::rename replaces the old file on Windows too (MoveFileEx); C rename() refuses there
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}

bool read_file(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

bool load_file(const std::string& path, World& w) {
    std::string text;
    return read_file(path, text) && load_text(text, w);
}

// port: save_slot_1..3.json, the Daily Challenge in save_daily.json (SaveMgr.DAILY_SLOT)
std::string slot_path(const std::string& dir, int slot) {
    return dir + "/save_slot_" + std::to_string(std::clamp(slot, 1, MAX_SLOTS)) + ".json";
}
std::string daily_save_path(const std::string& dir) { return dir + "/save_daily.json"; }
