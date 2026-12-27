/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// Pure data structs of the game world (Hero, Enemy, Item, Minion, Ground, Shot, Input, Reaper).
// Split out of world.h to keep headers small and easy to navigate. No Raylib here.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "attrs.h"
#include "data.h"
#include "items.h"

constexpr float P_RAD = 0.26f;   // radius of a body, in tiles
constexpr float TICK_DT = 1.0f / 60.0f;
constexpr float HUNT_T = 12.0f;  // a monster keeps hunting this long after losing sight
constexpr float STA_MAX = 100.0f, DASH_COST = 33.0f; // port: stamina.gd, three dashes from a full bar

// Ability ranks (talents.cpp): 0 class skill (E), 1 to 5 spells, 6 ultimate (F)
constexpr int AB_N = 7;
constexpr int AB_MAX = 9;        // upgrades, so ranks go from 1 to 10
enum AugKey { AUG_FIERCE, AUG_WIDE, AUG_LONG, AUG_QUICK, AUG_CHEAP, AUG_N };
struct AugDef { const char* name; const char* text; };
extern const AugDef AUGS[AUG_N];
float ab_pow_of(int up);
float ab_area_of(int up);
float ab_time_of(int up);
float ab_wait_of(int up);
float ab_cost_of(int up);
int ab_more_of(int up);
int ab_cost(int up);
int aug_choices(int i);

struct Hero {
    std::string name = "Hero";        // shown on the bag and the HUD (the character's name)
    std::string cls = "Warrior";
    std::array<Gear, SLOT_N> gear{};  // what the hero wears, by Slot
    std::vector<Gear> inv;          // the bag
    int bag = 10;                   // bag size (BAG_START 10, up to 50 bought later)
    bool auto_equip = true;         // aeq: better pieces of the same weapon type go on at once
    bool sell_full = false;         // sfl: a full bag sells the new piece
    bool swap_worst = false;        // swp: a full bag sells its weakest piece for a better one
    float x = 0, y = 0;
    float fx = 1, fy = 0;        // facing
    int hp = 1, max_hp = 1;
    int atk = 1, def = 0;
    int disp_atk = 0, disp_def = 0; // runtime effective ATK/DEF synced to guests for TAB party table
    // port: masteries (world.gd m_atk, m_def): every level past 1 is +1 damage on each blow / +1 defense.
    // A level of attack takes m_atk x 15 blows landed, a level of defense m_def x 12 blows taken
    int m_atk = 1, m_def = 1, m_atk_xp = 0, m_def_xp = 0;
    float spd = 3.5f, crit = 0.1f, ls = 0;  // ls = life steal share of damage dealt
    int vis = 5;
    int pot = 2, gold = 0, kills = 0, xp = 0, lv = 1;
    int tp = 0;                  // attribute points (attrs.cpp, 1 per level)
    int arm_hp = 0;              // extra max_hp from Vitality (and heavy armor later)
    std::array<int, ATTR_SUB_N> at{}; // attribute sub-skill ranks (0..10)
    std::array<int, AB_N> ab{};  // upgrades of each ability (rank = ab + 1)
    std::array<std::array<int, AUG_N>, AB_N> aug{}; // Empowers picked, counted per kind (they stack)
    int combo = 0;               // kills in a row, up to 5: +10% XP each
    float combo_t = 0;           // the combo ends when this runs out
    int relics = 0, boss_kills = 0;
    int best_fl = 1;             // deepest floor reached by this hero
    int u_atk = 0, u_hp = 0, u_def = 0, u_spd = 0; // upgrades bought in the sanctuary shop
    int phx = 0;                 // floor where the Phoenix power was used (once per floor)
    int swf = 0, udf = 0;        // floors where Second Wind and Undying (Eternal Talents) saved the hero
    int knuckle_n = 0;           // hits counted by the Knuckles power (Godot shared the kill combo, see PROGRESS)
    float cd = 0;                // weapon cooldown
    float invuln = 0;            // short time without damage after a hit
    float flash = 0;
    bool alive = true;
    float rev_t = 0;             // co-op revive progress while downed (0..2.5 s)
    float poison_t = 0, poison_tick = 0; int psn_d = 1; // poisoned: 1 damage a second, never kills
    float slow_t = 0;            // 40% slower
    float mp = 0, max_mp = 0;    // mana, or Fury for Warrior, Rogue and Ranger (starts empty, hits fill it)
    float sta = 100, sta_t = 0;  // stamina: the dash and running use it, refills after a short pause
    bool winded = false;         // ran it dry: no running until it is back to 30
    float dash_cd = 0, dash_t = 0, ddx = 0, ddy = 0;
    float skill_cd = 0;          // class skill (E) wait
    float taunt_t = 0;           // Warrior and Paladin draw the monsters (matters once there are allies)
    float doom_t = 0, doom = 0, doom_tick = 0;
    // spells (spells.cpp): cooldowns, the cast that is channeling, and the buffs they leave
    std::array<float, 5> sp_cd{};
    float chan_t = 0, chan_max = 0; int chan_i = 0;
    int venom = 0; float venom_m = 1; // Poison Blade: the next hits poison
    float rage_t = 0, haste_t = 0, guard_t = 0, hide_t = 0, angel_t = 0, ward_t = 0, renew_t = 0, spirit_t = 0;
    float grace_t = 0, wind_t = 0, prot_t = 0; // class auras (Cleric, Shaman, Paladin)
    int bone = 0; float bone_t = 0;   // Bone Shield soaks this much damage
    float hot = 0, aura_t = 0;        // healing over time remainder, aura timer
    int ult = 0; float ult_f = 0, ult_g = 0; // ultimate charge (100 = ready), fractions kept
    int hits = 0;                     // hits counted for the class passives
    float aim_d = 0;                  // tiles to the cursor (0 = no mouse): where aimed spells land
    int spell_n = 0, spell_last = 0;  // audio: counts casts so the watcher knows which spell fired
    float lch = 0, thb = 0, sil_t = -1; // mutators: Leech Floor timer, Thorns budget, Silence float throttle
    bool ported = false;              // standing on a portal after warping
    std::vector<int> ms;              // depth milestones already claimed by this hero
    std::array<int, VOID_LORDS_N> ve{}; // Void Essences (voidrealm.gd)
    std::map<std::string, int> gems;  // gem bag: "kind_tier" -> count
    std::vector<std::string> aspb;    // extracted Aspect book
    std::vector<std::string> setb;    // learned sets for Attunement
    int mom_n = 0; float mom_t = 0;   // Momentum aspect stacks
    float bul_t = 0; bool bul_up = false; // Bulwark aspect barrier
    float elix_t = 0; int star_n = 0; // Elixir buff, Starfall hit counter
    std::map<std::string, int> stats; // run stats for achievements (port: p["st"])
    std::vector<std::string> book;    // learned school spells from scrolls (magic.gd)
    std::array<std::string, 5> sl{};  // custom spell key 1..5 slots ("" class, "-" empty, else spell id)
    std::map<std::string, float> mcd; // school spell cooldowns by id
    float scr_msg = -9.0f;            // scroll "already known" float throttle
    float bag_full_t = -9.0f;         // "BAG FULL" float throttle (1.5 s)
    std::string pyl{};                // active pylon kind (pylons.gd)
    float pyl_t = 0, zap_t = 0;       // pylon timer, Conduit zap timer
    float bld_t = 0, bld_d = 0, bld_acc = 0; // Fury curse bleed DoT
    float hbl_t = 0, hbl_k = 0; int hbl_d = 0; // foes.gd hero bleeding
    float hbu_t = 0, hbu_k = 0; int hbu_d = 0; // foes.gd hero burning
    float sun_t = 0, daz_t = 0, wit_t = 0;     // foes.gd sunder, daze, wither
    int asc = 0;                               // Ascension tier (shop slot 7 at F100+ Endless)
    bool has_pet = false;                      // Bat Familiar pet (loot.gd)
    float pet_x = 0, pet_y = 0;
    bool pet_has_carry = false;
    Gear pet_carry_gear{};
    int pet_carry_gold = 0;
};

struct Enemy {
    int id = 0;
    char k = 'S';
    std::string name;
    Ai ai = Ai::Chase;
    float x = 0, y = 0;
    float hx = 0, hy = 0;        // home, where it was born
    int hp = 1, max_hp = 1, atk = 1;
    float spd = 1;
    float cd = 0.5f;
    float flash = 0;
    float hunt_t = 0;            // keeps hunting this long after losing sight
    float burn_t = 0, burn_tick = 0; int burn_d = 0; // burning: damage every 0.6 s
    float stun_t = 0;            // stunned: no move, no attack
    float slow_t = 0;            // half speed
    bool chase = false;          // state CHASE (else PATROL)
    float mem_x = 0, mem_y = 0, mem_t = 0;   // where it last saw the hero
    float tele_t = 0, chg_t = 0, chg_dx = 0, chg_dy = 0; // charge: telegraph, then a fast dash
    float pat_t = 0, pat_dx = 0, pat_dy = 0;  // patrol wandering
    float fuse = 0;              // Ember Imp about to blow up
    bool boom = false;           // blew itself up (or escaped): no reward
    bool paid = false;           // its death was already counted
    float face_x = 0, face_y = 0; // Shield Knight blocks hits from this side
    bool minion = false;         // summoned or split: small reward, no gear, does not count for the stairs
    float life = -1;             // Treasure Goblin escape timer
    bool blk = false;            // the straight way to the hero is blocked
    float shred_t = 0, shred_m = 0; // armor crushed: takes shred_m more damage
    bool boss = false;
    bool elite = false;
    std::string affix, affix2;   // elites.cpp: Vampiric, Swift, Armored, Berserk, Arcane, Relentless, Molten, Frozen, Teleporter, Splitter, Shielded
    int shd = 0;                 // Shielded absorb bar
    float orb_t = 3.2f, blink_t = 3.0f; // Arcane orb and Teleporter blink timers
    bool split = false;          // already split once (Splitter never chains)
    bool stk = false;            // Hunted mutator unseen stalker
    int rune = -1;               // rune index for Wardens (-1 = none)
    bool mim = false;            // woke from a Mimic chest
    float trick_t = 2.0f, grow_t = 0, pull_t = 0; // deep.gd / voidrealm.gd timers
    bool risen = false;          // Undying Knight rose once
    bool asleep = false;         // port: "zz", checked every 12 ticks
    bool nokb = false;           // knockback does not move it
    int boss_kind = -1;
    int rk = 0;                  // veteran of the deep (deep.gd RANKS): 1 Dread, 2 Mythic, 3 Eternal
    float psn_t = 0, psn_tick = 0; int psn_d = 0; // poisoned by the hero: damage every 0.8 s
    float dtn_t = 0;             // the Summoner's demon roared at it: it goes for the demon
    float tnt_t = 0;             // taunted by the hero: sees it from 12 tiles and ignores minions
    bool enr = false;            // boss enraged (below half life)
    float sp_t = 0, zn_t = 2.5f; // boss special and ground zone timers
    int sp_n = 0, zn_n = 0;      // boss special / AoE pattern rotation counters
    float mech_t = 6, cr_t = 0;  // deep boss mechanic timer, Crush wind up
    int mech_n = 0, cr_pid = 1;  // Crush target pid (1 = host, >=2 = guest)
    bool dw = false;             // Deathbound boss (Dark Wish: ignores armor/dodge/block)
    char dwk = 0;                // which wish brought it: 'h' Death Wish (Hellbound), 'v' Lifeless Void (Voidbound)
    bool iron = false;           // Sigil of Iron: halves stun/slow
    bool pk_drop = false;        // Pact of the Swarm elite: drops gear on death
    int sg = 0;                  // Sigil of the Splitter generation (0..3)
    int atk0 = 0; float vg = 1.0f; // Sigil of Vengeance base atk & multiplier
    bool wanted = false;         // Bounty wanted target
    int nem = 0;                 // Nemesis level (0 = not nemesis)
    int gf = -1;                 // floor where nemesis last grew
    float bld_t = 0, bld_tick = 0; int bld_d = 0; // arms.gd enemy bleeding
    bool hd = false;             // The Horde event wave monster
    bool trial_e = false;        // Trial Altar wave monster
    int last_pid = 0;            // runtime: hero pid that last hit/afflicted this enemy (credits kills & Soul Eater)
};

// port: zones, a telegraphed boss attack that hits whoever is still inside when t ends
struct Zone {
    float x = 0, y = 0, rad = 1, t = 1, max = 1;
    int dmg = 0;
    bool slow = false, soak = false;
    bool dw = false;             // cast by a Deathbound boss: ignores armor, dodge and block (port: zone "dw")
    char dwk = 0;                // only drawn: 'h' Hellbound fire, 'v' Voidbound violet
};

struct Item {
    char k = '$';                // '$' gold, '!' potion, 'C' chest, 'G' gear, 'J' gambler, 'H' merc post
    float x = 0, y = 0;
    int v = 0;
    bool sec = false;            // a hidden chest (vault odds)
    bool mim = false;            // a Mimic chest (floor 15+)
    uint32_t bought_mask = 0;    // Per-pid claimed/bought bitmask (bit (pid-1)&31) for market & shared floor pickups
    std::string mk{};            // hiring post kind ("guard", "archer", "imp") when k == 'H'
    Gear gear{};                 // the piece, when k is 'G'
    int owner_pid = 0;           // 0 = shared world pickup or gift, >0 = private drop owned only by that hero pid
    int gift_pid = 0;            // 0 = not a gift, >0 = dropped from bag as a gift by that hero pid
    float drop_t = 0.0f;         // time_s when dropped (gift donor can pick back up after 3 s)
};

struct Rune { float x = 0, y = 0; int st = 0; float chg = 0; }; // st: 0 unlit, 1 wardens awake, 2 lit
struct Portal { float x = 0, y = 0; int pair = 0; };
struct Slash {
    float x, y, rad, t; bool crit; uint32_t seq = 0;
    // only drawn, never read by the rules (port: the "ox"/"oy"/"wt"/"n", "bx"/"by" and "ice"/"heal"/"fire" keys of world.gd)
    float ox = 0, oy = 0;        // a weapon blow: where the hero stood, the blade sweeps from there to (x, y)
    char swing = 0;              // 0 = a blast, 'w' = a weapon swing, 's' = a spear thrust
    int n = 0;                   // 1 = the off hand: it swings the other way
    bool mine = false;           // the hero's own blow stays with the hero as it walks
    char fx = 0;                 // 'i' ice, 'h' heal, 'f' fire, 0 plain
    bool bolt = false; float bx = 0, by = 0; // lightning: a jagged line from (bx, by)
};

struct Shot {
    Shot() = default;
    Shot(float x_, float y_, float vx_, float vy_, float t_, int dmg_, bool from_hero_, bool crit_, float fury_ = 0)
        : x(x_), y(y_), vx(vx_), vy(vy_), t(t_), dmg(dmg_), from_hero(from_hero_), crit(crit_), fury(fury_) {}
    float x = 0, y = 0, vx = 0, vy = 0, t = 1;
    int dmg = 1;
    bool from_hero = false, crit = false;
    float fury = 0;              // a weapon shot: weapon cooldown, fills Fury when it lands (0 = none)
    bool pierce = false;         // goes through every enemy (hits each once)
    bool dw = false;             // shot by a Deathbound boss: ignores armor, dodge and block (port: projectile "dw")
    float stun = 0;              // stuns what it hits
    float psn = 0;               // poisons what it hits (Fan of Knives), power
    float boom = 0; int boom_dmg = 0; // Explosive Arrow: blast radius and damage
    float bf_t = 0, bf_r = 0; int bf_dmg = 0; // and the fire it leaves
    std::vector<int> hit_ids;    // pierce: who was already hit
    int el = -1;                 // school index 0..6 for school bolts (-1 = none)
    int owner_pid = 1;           // hero pid that fired this shot (1 = host, >=2 = guest)
    bool from_minion = false;    // fired by a minion/totem (uses minion_src = true on hit)
    uint32_t seq = 0;
    char look = 0;               // only drawn: 'a' arrow, 'b' bolt, 's' spirit, 'r' arc, 'i' ice, 0 flame
};

// port: a minion of the hero (world.gd totems of kind "skel" and the Shaman's Spirit Totem).
// mk: skel, archer, golem, wolf, demon, totem. A Summoner's minions have life (mhp > 0) and never fade.
struct Minion {
    std::string mk = "skel";
    float x = 0, y = 0, t = 30, life = 30, cd = 0.4f, hit_t = 0;
    int dmg = 1, hp = 0, mhp = 0;
    float m = 1, r = 3.5f;       // power, totem reach
    float area = 1.0f, dur = 1.0f; // AoE radius mult (golem slam, demon roar/cleave) & effect duration mult
    float roar = 1;              // demon roar timer
    bool army = false;           // raised by the ultimate: counts apart
    bool merc = false;           // hired mercenary (mercs.gd)
    std::string mn{};            // merc key ("guard", "archer", "imp")
    int until = 0;               // last floor of contract (yy9)
    bool fade = false;           // school summon: fades after 25 s even for Summoner
    int owner_pid = 1;           // hero pid that owns this minion/totem/merc
};

// port: spell ground (world.gd totems of kind fire, toxic, frost, storm, holy, trap, rain, stormt, bones)
enum class GroundKind { Fire, Toxic, Frost, Storm, Holy, Trap, Rain, StormTotem, Bones };
struct Ground {
    GroundKind kind = GroundKind::Fire;
    float x = 0, y = 0, t = 1, life = 1, cd = 0;
    int dmg = 1;
    float r = 1;
    float st = 2.2f;             // trap stun
    float m = 1;                 // power (poison, heal)
    bool nu = false;             // left by an ultimate: never charges the next one
    int owner_pid = 1;           // hero pid that cast this ground
};

struct Float { float x, y, t; std::string text; int kind; uint32_t seq = 0; }; // kind 0 hit, 1 crit, 2 heal, 3 hurt, 4 info

struct Input {
    float dx = 0, dy = 0;        // wanted movement, any length up to 1
    float aim_x = 0, aim_y = 0;  // where the attack goes (0,0 = keep facing)
    bool attack = false;
    bool potion = false;
    bool door = false;
    int buy = 0;                 // sanctuary shop slot 1 to 6, 0 = nothing
    bool sell_junk = false;
    bool dash = false;           // pressed this tick
    bool run = false;            // run key held: run while stamina lasts
    bool skill = false;          // class skill (E)
    int spell = 0;               // spell key 1 to 5, 0 = none
    bool ult = false;            // ultimate (F)
    int rank_up = 0;             // raise ability 1 to 7 (skill, spells 1 to 5, ultimate), 0 = none
    int aug_pick = 0;            // pick an Empower: ability * 10 + choice, plus 1 (0 = none)
    int attr_up = 0;             // raise attribute sub-skill 1..ATTR_SUB_N, 0 = none
    int staff_spell = 0;         // staff extra spell key 6/7/8 -> 1..3, 0 = none
    int slot_code = -1;          // spellbook slot assignment: key * 64 + what (-1 = none)
};

// Double-tap movement detector for Dash (WW, AA, SS, DD), Terraria-style.
struct DoubleTapDash {
    static constexpr double WINDOW = 0.25; // max seconds between two taps in the same direction
    int last_dir = -1;                     // 0=up, 1=down, 2=left, 3=right
    double last_t = -10.0;
    void reset() { last_dir = -1; last_t = -10.0; }
    bool press(int dir, double now) {
        if (dir < 0 || dir > 3) return false;
        if (last_dir == dir && now >= last_t && (now - last_t) <= WINDOW) {
            last_dir = -1;
            last_t = -10.0;
            return true;
        }
        last_dir = dir;
        last_t = now;
        return false;
    }
};

struct Reaper {
    bool active = false, on = false;
    float left = 0, x = 0, y = 0, cd = 0;
};

struct CurseRise { char k = 'S'; float t = 0; };

struct Bounty {
    std::string k{};
    int need = 1, have = 0, id = 0;
    float t0 = 0, lim = 0;
    bool done = false, fail = false;
};

struct Nemesis {
    bool active = false;
    char k = 'S';
    std::string nm{}, af{};
    int lv = 1, due = 0;
};

struct FloorEvent {
    std::string k{};             // "", "rain", "moon", "horde", "merchant"
    float t = 0, acc = 0, next = 0, x = 0, y = 0;
    int wave = 0, left = 0, offer_price = 0;
    bool done = false, has_offer = false, offer_sold = false;
    uint32_t offer_mask = 0;     // Per-pid purchase bitmask for Ghost Merchant
    Gear offer_gear{};
};

struct TrialAltar {
    bool present = false;
    float x = 0, y = 0, chg = 0;
    int wave = 0, left = 0;
};

struct PartyHero {
    int pid = 0;
    std::string hid;    // unique hero save id on this host
    std::string owner;  // guest's persistent player_id
    std::string name = "Ally";
    std::string cls = "Warrior";
    float x = 0, y = 0, fx = 1, fy = 0;
    int hp = 1, max_hp = 1, atk = 1, def = 0, lv = 1, pot = 2;
    int best_fl = 1, gold = 0;
    float spd = 3.5f, cd = 0, invuln = 0, flash = 0;
    bool alive = true;
    float rev_t = 0;  // co-op revive progress while downed (0..2.5 s)
    int ping_ms = -1; // runtime LAN ping in ms (not persisted)
    int disp_atk = 0, disp_def = 0; // runtime effective ATK/DEF synced for TAB party table
    std::array<Gear, SLOT_N> gear{};
    Hero full{};          // authoritative full Hero state for co-op guests (abilities, spells, bag, attrs, buffs)
    bool full_init = false;
};

constexpr int MAX_GUEST_HERO_SLOTS = 6;
struct HeroOffer {
    std::string hid;
    std::string name;
    std::string cls = "Warrior";
    int lv = 1, hp = 1, max_hp = 1, fl = 1, gold = 0;
};

// port: world.gd pings, a mark on the map for the whole party ("go", "foe", "help", "loot"), 6 s
struct Ping {
    float x = 0, y = 0, t = 6.0f;
    std::string k = "go";
    int pid = 1;           // who made it (1 = the host's hero, 2+ = guests)
    uint32_t n = 0;        // fx tag
    std::string nm;        // the name of who made it
};

struct CurseVote {
    bool active = false;
    std::string key;
    int by_pid = 1;
    std::string by_name;
    std::vector<int> yes_pids;
    std::vector<int> no_pids;
    float end_t = 0.0f;         // world.time_s when vote expires (20 s from start)
    int yes = 0, no = 0;        // live valid vote counts (kept in sync by curse_vote_check)
    float left = 0.0f;          // seconds remaining
};

struct VoteOut {
    std::string key;
    bool ok = false;
    int yes = 0, no = 0;
    float t = -99.0f;           // world.time_s when the vote resolved (for refused banner)
};
