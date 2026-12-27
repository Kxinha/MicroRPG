/* Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE. */
/* SPDX-License-Identifier: GPL-3.0-or-later */

// The game state of one run and the rules that move it. No Raylib here: this compiles and runs
// without a window, so tests and the headless simulation use exactly the same code as the game.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "attrs.h"
#include "daily.h"
#include "data.h"
#include "entities.h"
#include "eternal.h"
#include "forge.h"
#include "items.h"
#include "magic.h"
#include "geom.h"
#include "map.h"
#include "rng.h"

// spells.cpp: names and levels for the HUD
const char* spell_name(const std::string& cls, int i);
int spell_level(int i);
const char* spell_icon(const std::string& cls, int i); // actors.png cell of the spell
const char* spell_text(const std::string& cls, int i); // what it does, for the tips
int spell_base_cost(const std::string& cls, int i);
float spell_base_cd(const std::string& cls, int i);
const char* ult_name(const std::string& cls); // ultimate.cpp
bool enemy_has_affix(const Enemy& e, const char* a); // elites.cpp
std::string enemy_affix_tag(const Enemy& e);
int elites_melee_atk(const Enemy& e);
bool is_deadly_mutator(const std::string& m);
std::string mutator_rule_text(const std::string& m); // mutators.cpp
bool is_elder_floor(int fl); // deep.cpp
char shot_look(const std::string& wt, const std::string& cls); // world.cpp, the picture of a weapon shot (only drawn)
struct CurseInfo { bool known = false; std::string name, desc; bool is_void = false, is_wish = false; };
CurseInfo curse_info(const std::string& k); // curses.cpp, the words of a sigil for the screens
int elder_boss_kind(int fl);
float deep_share(int fl);
int void_boss_count(int heroes, bool big); // lords on a floor of the Void
float deep_hm(char k);           // life of a kind of the Deep or the Void, x (1 for the rest)
float deep_am(char k);           // its attack, x
float deep_rank_hm(int rk);      // veterans of the deep: life x
float deep_rank_am(int rk);      // attack x
const char* deep_rank_title(int rk); // "Dread ", "Mythic ", "Eternal "
const char* void_essence_name(int idx);
bool deep_or_void_kind(char k); // a creature of the Deep or of the Void (the Eternal elite bonus hits them too)
bool void_kind(char k);         // a creature of the Void (VoidR.DEFS in Godot)
int void_lord_of_minion(char k);

struct World {
    uint64_t map_seed = 1337;
    std::string mode = "ENDLESS"; // "TRIAL" (50), "HARD" (100), "ENDLESS" (0), "DAILY" (30)
    bool won = false;             // goal floor reached: run complete
    bool daily_ranked = false;    // first Daily run of the day
    std::string daily_day;        // the UTC day of a Daily Challenge run, "" for the other modes
    std::vector<EmberGain> ember_out; // Soul Embers earned and not yet handed to the Eternal tree (main.cpp)
    int embers_waiting() const;      // their sum
    int gambles = 0;              // wagers made in the current sanctuary (gamble.gd)
    bool hell_pot = false;        // drank a potion during the current Hell stretch (for Teetotaler)
    std::vector<std::string> curses; // active curse sigil keys (curses.gd)
    int curse_won = 0;            // total curses survived in this run
    int hell_wish = 0, void_wish = 0; // Death Wish / Lifeless Void stacks
    std::vector<CurseRise> curse_q;   // Horde respawn queue
    std::vector<Minion> betrayed;     // mercenaries sent away by Betrayal
    std::string pact;             // active floor pact key (pacts.gd), "" = none
    int mkt_w = 0;                // sanctuary market hall width (16 on sanctuaries F10+)
    Bounty bounty{};              // floor bounty contract (bounties.gd)
    Nemesis nemesis{};            // active run nemesis (nemesis.gd)
    FloorEvent event{};           // rare floor event (events.gd)
    TrialAltar trial{};           // Trial Altar (world.gd)
    std::vector<PartyHero> party; // LAN co-op guest heroes (up to 5 guests + 1 host = 6)
    std::vector<PartyHero> party_away; // port: net.gd roster, friends' heroes kept in a multiplayer save while they are not playing
    bool is_multiplayer = false;  // runtime flag: true whenever hosting/joining LAN co-op (mercenaries are solo-only)
    CurseVote curse_vote{};       // multiplayer curse sigil vote
    VoteOut vote_out{};           // last resolved multiplayer vote (shows refused banner for 3 s)
    int last_sanctuary = 1;       // last sanctuary floor reached alive (or 1 before F10), for R restart
    int floor_gen_seq = 0;        // increments every gen_floor() so MP sends SNAP even on Floor 1 -> Floor 1 restart
    EternalBonuses et{};          // permanent Eternal Talents bonuses of this PC
    int floor_num = 1;
    std::string layout;          // "", "Cavern", "Pillar Hall", "Catacombs"
    std::string mutator;         // floor mutator (mutators.cpp), "" = none
    std::string mut_sub[2];      // Pandemonium's two deadly mutators
    float col_t0 = 0, col_r0 = 0, col_dur = 0; // Collapse ring state
    bool mut_paid = false;       // No Retreat chest paid
    Reaper reaper;               // floor 30+ or Doom Clock
    float void_t = 18.0f;        // Void dark pulse timer
    bool dark = false;
    bool is_safe = false;
    Map map;
    Rng rng;
    Hero hero;
    std::vector<Enemy> enemies;
    std::vector<Item> items;
    std::vector<Slash> slashes;
    std::vector<Ping> pings;     // port: world.gd pings, the party's marks on the map
    std::vector<Shot> shots;
    std::vector<Zone> zones;
    std::vector<Ground> grounds;
    std::vector<Minion> minions;
    std::vector<Rune> runes;
    std::vector<Portal> portals;
    int ground_src = 0;          // 0 a blow or spell, 1 burning ground or a cloud, 2 ground left by an ultimate
    bool pierce_next = false;    // port: _pierce, the next damage_hero comes from a Deathbound boss (skips armor, dodge, block)
    bool off_blow = false;       // port: _off_blow, the blow hit_enemy is landing comes from the off hand weapon
    std::string blow_wt;         // port: _blow_wt, the weapon of the basic attack hit_enemy is landing ("" spells, skills, minions)
    std::string hit_el;          // port: _hit_el, the school of the spell or bolt landing ("" none)
    bool minion_src = false;     // port: _minion_src, a minion lands this hit (no attributes, no aspect procs)
    std::vector<Float> floats;
    std::vector<Rect> rooms;     // kept for tests and the debug view
    V2i spawn{3, 8};
    V2i stairs{0, 0};
    int need_kills = 0, floor_kills = 0;
    long tick_n = 0;
    float time_s = 0;
    int next_eid = 1;
    uint32_t fx_seq = 0;         // monotonic tag for audio/UI watchers
    std::string log_line = "Welcome to MicroRPG 7.0";
    void tag_fx();               // port: world.gd tag_fx

    // flow field toward the hero, rebuilt when the hero changes tile (at most every 0.3 s)
    std::vector<int> flow;
    std::vector<int> flow_touched; // indices set >= 0 in flow, so rebuild clears only the ~1k BFS cells
    std::vector<V2i> flow_q;
    V2i flow_from{-1, -1};
    float flow_time = -99;

    // --- run and floors (floor_gen.cpp) ---
    void init_game(uint64_t seed, const std::string& cls = "Warrior", int start_floor = 1, const std::string& run_mode = "ENDLESS");
    void gen_floor();
    void next_floor();
    int restart_floor() const;
    void restart_at_sanctuary();
    int goal_floor() const;
    std::string mode_name() const;
    int mode_pay() const;
    void set_eternal(const EternalBonuses& b);
    V2i floor_size(int fl) const;
    int room_count(int fl) const;
    float room_enemies(int fl) const;
    float kill_quota(int fl) const;
    int biome_idx() const;
    std::string biome_name() const;
    bool is_safe_floor(int fl) const { return fl > 0 && fl % 10 == 0; }
    // port: x5 and x9, right before the sanctuary (Hell ends on x9); every floor of the Void has its lords
    bool is_boss_floor(int fl) const { return is_void(fl) || fl % 10 == 5 || fl % 10 == 9; }

    // --- rules (world.cpp) ---
    void tick(const Input& in);
    void tick_hero_step(const Input& in);
    int active_pid = 1; // 1 = host in this->hero, >=2 = guest pid swapped into this->hero
    bool stairs_unlocked() const;
    int enemies_left() const;
    bool boss_alive() const;
    bool can_stand(float x, float y) const;
    void move_body(float& x, float& y, float dx, float dy);
    bool has_los(float ax, float ay, float bx, float by) const;
    int sight() const;
    std::string status_line() const; // one line of text that tells everything important

    // enemy numbers (world.cpp), ported from world.gd
    float hp_scale() const;
    float depth_hp() const;
    float depth_atk() const;
    float deep_atk(float base, float per_floor, float growth) const;
    float boss_life() const;
    float boss_might() const;
    float chip_damage() const;
    float deep_heal() const;
    float early01(int fl) const;
    float early_loot(int fl) const;
    int xp_for_next(int lv) const;
    int req_level_for_next() const;
    int potion_heal() const;
    void grant_xp(int amount);
    void damage_hero(int raw, const std::string& src); // every hit the hero takes goes through here
    void spawn_minion(char k, float x, float y);
    void spawn_treasure_goblin(V2i ep);

    // --- bosses (boss.cpp) ---
    float depth01() const;
    void true_damage(float frac, const std::string& src);
    void soothe(int amount);

    // --- dash, stamina, mana, fury and the class skill (skills.cpp) ---
    bool uses_fury() const;
    bool fury_full() const;
    void refill();                         // mana classes get their bar back (new floor, level up)
    void gain_fury(float secs, int n, bool crit);
    float skill_cost() const;
    float skill_wait() const;
    float dash_cd_full() const;
    float tick_stamina(bool running);      // returns the speed multiplier
    void try_dash(V2 feet);
    void cast_class_skill();
    void envenom(Enemy& e, float secs, float mult);

    // --- school spells & scrolls (magic.cpp) ---
    bool knows_school_spell(const std::string& id) const;
    bool learn_school_spell(const std::string& id);
    bool set_spell_slot(int code);
    float school_spell_cd(const std::string& id) const;
    float school_spell_cost(const std::string& id) const;
    float school_spell_wait(const std::string& id) const;
    float school_spell_power(const std::string& id, bool staff) const;
    bool cast_school_spell(const std::string& id, bool staff);
    void magic_touch(Enemy& e, int sch, int dmg);
    void tick_magic();
    void drop_scroll(V2 at, const std::string& id = "");
    void maybe_scroll(V2 at, float chance);

    // --- spells on keys 1 to 5 (spells.cpp) ---
    bool spell_known(int i) const;
    float spell_cost(int i) const;
    float spell_wait(int i) const;
    bool cast_spell(int i);
    void spell_effect(int i);
    void tick_spells();          // cooldowns, channel, buffs, auras, healing over time
    void tick_grounds();
    void heal_hero(int amount, bool care = false); // care: from the hero's own skill, spells or passive
    float crit_mult() const; // how much a critical blow multiplies (Eternal Talents and Precision)
    bool eternal_save();     // Second Wind and Undying: a deadly blow does not kill, each once per floor
    void stun_enemy(Enemy& e, float t);
    V2 reach(V2 from, V2 dir, float dist) const;
    float aimed(float dist, float far = 0) const;
    Ground& add_ground(GroundKind k, V2 at, float life, int dmg, float r);

    // --- ability ranks, Empowers, taunt (talents.cpp) ---
    int ab_up(int i) const;
    int ab_points() const;
    bool ab_known(int i) const;
    bool ab_can(int i) const;
    bool upgrade_ability(int i);
    std::string ab_name(int i) const;
    int aug_n(int i, int key) const;
    int aug_count(int i) const;
    int aug_pending(int i) const;
    bool aug_any() const;
    bool pick_aug(int code);
    float ab_m(int i) const;     // power
    float ab_a(int i) const;     // area
    float ab_t(int i) const;     // time
    float ab_w(int i) const;     // wait
    float ab_c(int i) const;     // cost
    bool is_support() const;
    int heal_tier() const;
    float heal_area(int up) const;
    float heal_pow(int up) const;
    float taunt_reach(int up) const;
    int taunt_area(int up, float dur);

    // --- elites (elites.cpp) ---
    void elites_on_spawn(Enemy& e);
    void elites_on_boss(Enemy& e);
    int elites_absorb(Enemy& e, int dmg);
    void elites_on_melee(Enemy& e);
    void elites_tick(Enemy& e, V2 dir, float dist);
    void elites_on_death(const Enemy& e);

    // --- forge, gems, aspects, sets (forge.cpp) ---
    Gear* item_at(int idx);           // idx < 100 bag, 100 + slot worn
    bool pay_gold(int cost);
    void roll_one_mod(Gear& g);
    bool upgrade_item(int idx);
    bool reforge_item(int idx);
    bool infuse_void(int idx, int ess);
    bool socket_gem(int idx, const std::string& code);
    bool unsocket_gem(int idx, int sock);
    bool drill_socket(int idx);
    bool fuse_gems(const std::string& code);
    bool extract_aspect(int bag_idx);
    bool imprint_aspect(int idx, const std::string& key);
    void learn_set(const Gear& g);
    int set_worn(const std::string& key) const;
    bool attune_set(int idx, const std::string& key);
    int gear_extra_mod(const std::string& stat) const;
    int asp(const std::string& key) const;
    void try_gem_drop(Source src);

    // --- deep, hell, void (deep.cpp) ---
    bool is_hell(int fl) const;
    bool is_void(int fl) const;
    bool cursed_stretch() const;
    bool is_hell_end(int fl) const;
    bool is_void_end(int fl) const;
    float biome_hp() const;
    float biome_atk() const;
    float biome_pay() const;
    char deep_pick(int fl);
    void deep_scale_enemy(Enemy& e);
    int deep_roll_rank();
    std::vector<int> void_pick_lords(int n, bool last);
    bool in_light(float x, float y) const;
    bool deep_cheats_death(Enemy& e);
    void deep_pull(Enemy& e);
    void deep_act(Enemy& e, V2 dir, float dist);
    void void_boss_special(Enemy& e, const std::string& sp, V2 dir);
    void elder_boss_special(Enemy& e, const std::string& sp, V2 dir);
    void deep_zone(V2 at, float rad, float t, float dmg, bool slow = false);
    void tick_void_pulse();
    void void_on_kill(const Enemy& e);

    // --- events: runes, portals, mimics, milestones (events.cpp) ---
    int runes_left() const;
    bool rune_at(int x, int y) const;
    void place_runes();
    void wake_rune(int i);
    void light_rune(int i);
    void tick_runes();
    void place_portals();
    void tick_portals();
    void place_mimics();
    void wake_mimic(const Item& it);
    void check_milestone();
    void roll_floor_event();
    void tick_floor_event();
    void event_on_kill(const Enemy& e);
    bool use_ghost_merchant();
    void place_secrets();
    void place_trial();
    int trial_waves() const;
    void tick_trial();
    void finish_trial();

    // --- multiplayer party, gifts & curse vote (party.cpp) ---
    int party_join(int pid, const std::string& name, const std::string& cls);
    std::vector<HeroOffer> party_offers_for(const std::string& owner, const std::string& name) const;
    int party_join_saved(int pid, const std::string& hid, const std::string& owner, const std::string& name);
    int party_join_new(int pid, const std::string& owner, const std::string& name, const std::string& cls);
    bool party_delete_saved(const std::string& hid, const std::string& owner, const std::string& name);
    // port: world.gd add_ping, at most 3 marks each (the oldest goes); kinds go, foe, help, loot
    void add_ping(int pid, float x, float y, const std::string& k);
    // port: net.gd _apply_callout, a shout over the hero and in the log
    void shout(int pid, const std::string& msg);
    std::string party_name(int pid) const; // 1 = the host's hero
    // a saved multiplayer game is hosted again: the friends in it wait in `party_away` until they join
    void party_to_away();
    void party_leave(int pid, bool keep = true); // keep: the hero waits in `party_away` (and in the save) for its player
    void party_input(int pid, const Input& in);
    bool party_bag_act(int pid, const std::string& cmd, int a1 = 0, int a2 = 0, const std::string& s = "");
    void party_ensure_full(PartyHero& ph);
    void party_pull_full(PartyHero& ph);
    void party_sync_floor();
    void tick_party_revive();
    void tick_party_auras();
    bool any_hero_alive() const;
    bool party_tank_intercept() const;
    template <class Fn> void with_hero_pid(int pid, Fn&& fn) {
        if (pid == active_pid) { fn(); return; }
        int prev = active_pid;
        if (prev == 1) {
            for (PartyHero& ph : party) {
                if (ph.pid != pid) continue;
                party_ensure_full(ph);
                active_pid = pid;
                std::swap(hero, ph.full);
                fn();
                std::swap(hero, ph.full);
                active_pid = 1;
                party_pull_full(ph);
                return;
            }
            return;
        }
        PartyHero* cur = nullptr;
        for (PartyHero& ph : party) if (ph.pid == prev) { cur = &ph; break; }
        if (!cur) return;
        if (pid == 1) {
            active_pid = 1;
            std::swap(hero, cur->full);
            fn();
            std::swap(hero, cur->full);
            active_pid = prev;
            return;
        }
        PartyHero* dst = nullptr;
        for (PartyHero& ph : party) if (ph.pid == pid) { dst = &ph; break; }
        if (!dst) return;
        std::swap(hero, cur->full);
        party_pull_full(*cur);
        party_ensure_full(*dst);
        active_pid = pid;
        std::swap(hero, dst->full);
        fn();
        std::swap(hero, dst->full);
        party_pull_full(*dst);
        party_ensure_full(*cur);
        active_pid = prev;
        std::swap(hero, cur->full);
    }
    template <class Fn> void for_each_hero_pid(Fn&& fn) {
        std::vector<int> pids;
        pids.reserve(1 + party.size());
        pids.push_back(1);
        for (const PartyHero& ph : party) pids.push_back(ph.pid);
        for (int pid : pids) with_hero_pid(pid, [&]() { fn(pid); });
    }
    template <class Fn> void for_each_ally_near(V2 origin, float radius, bool include_self, bool need_alive, Fn&& fn) {
        int self_pid = active_pid;
        float r2 = radius * radius;
        for_each_hero_pid([&](int pid) {
            if (!include_self && pid == self_pid) return;
            if (need_alive && !hero.alive) return;
            if (radius > 0.0f) {
                float dx = hero.x - origin.x, dy = hero.y - origin.y;
                if (dx * dx + dy * dy > r2) return;
            }
            fn(pid);
        });
    }
    int drop_gift_gold(int amount);
    bool drop_gift_gear(int inv_idx);
    bool curse_vote_start(const std::string& key);
    bool curse_vote_cast(int pid, bool yes);
    bool curse_vote_cast(bool yes);
    void curse_vote_tick();
    void curse_vote_check();

    // --- bat familiar pet (pet.cpp) ---
    int pet_cost() const;
    void place_pet_perch();
    const Item* pet_perch_near() const;
    bool buy_pet();
    void tick_pet();
    void pet_rescue_floor();

    // --- arsenal, dual wield, elemental damage & resistances (arms.cpp) ---
    int arms_on_hit(Enemy& e, const std::string& wt, int dmg, bool crit);
    void arms_bleed(Enemy& e, float secs, float mult);
    void arms_tick_bleed(Enemy& e);
    float armor_weight_fx(const char* key) const;
    bool dual_active() const;
    float dual_cd_mult() const;
    float dual_main_mult() const;
    float dual_off_mult() const;
    bool equip_offhand(int inv_idx);
    void foe_afflict_hero(const std::string& t, int dmg, float odds);
    void foe_tick_hero();
    void foe_cure_hero();
    int foe_gear_cut(const std::string& t, int dmg) const;

    // --- mutators & reaper (mutators.cpp) ---
    bool has_mut(const char* k) const;
    std::string mutator_desc() const;
    std::string mutator_text() const; // what the mutator does, "" when none (world.gd MUTATORS)
    void roll_mutator();
    void mut_on_spawn(Enemy& e);
    void mut_after_spawn();
    float collapse_radius() const;
    bool hunter_hidden(const Enemy& e) const;
    void true_damage_hero(float frac, const std::string& src);
    void mut_tick(bool moved);
    void mut_on_enemy_melee(Enemy& e);
    void mut_on_player_hit(int dmg);
    void mut_on_kill(const Enemy& e);
    bool mut_silenced();
    float mut_xp_mult() const;
    float mut_gold_mult() const;
    float mut_drop_mult() const; // port: mutators.gd drop_mult, Silence doubles the gear drops
    float mut_luck() const;      // port: mutators.gd luck, Doom Clock: much better gear

    // --- attributes (attrs.cpp) ---
    int attr_rank(int sub) const;
    float attr_val(int sub) const;
    float attr_mult(int sub) const;
    int attr_hit(Enemy& e, int dmg);          // port: _attr_hit, attributes and the monster's weakness on a hit
    float weak_mult(const Enemy& e, float m); // port: _weak_mult, "WEAK" / "RESISTS" now and then
    float attr_cut(int sub) const;
    int attr_points_in(int group) const;
    bool attr_can(int sub) const;
    void armor_life();
    bool spend_attr(int sub);
    int blow_targets() const;
    float attr_attack_mult(bool ranged) const;
    float attr_speed_mult(bool ranged) const;
    float attr_dodge() const;
    int attr_taken(int dmg, bool magic) const;
    float attr_threat() const;
    float dash_cost() const;

    // --- fog of war and sight (sight.cpp) ---
    struct VisKey {
        int w = -1, h = -1, rev = -1, hx = -999, hy = -999, s = -1;
        bool alive = false;
        uint64_t party_hash = 0;
        void clear() { w = -1; }
        bool operator==(const VisKey&) const = default;
    };
    std::vector<uint8_t> explored, visible; // one byte per tile
    std::vector<int> vis_cells;             // indices currently set in visible[] (fast clear on 320x220 maps)
    std::vector<V2i> lit;                   // lit braziers and fallen stars
    int lit_rev = -1;                       // map.rev when lit was last scanned
    VisKey vis_key;                         // what the last sight was made for
    int vis_rev = 0;                        // grows each time the sight changes
    void find_lit();
    void refresh_visibility();              // cheap: only looks again when the hero tile or the map changed
    void update_visibility();
    void see_from(int cx, int cy, int rad);
    void cast_light(int cx, int cy, int rad, int row, float start, float end, const int o[4]);
    bool is_visible(int x, int y) const;
    bool is_explored(int x, int y) const;

    // --- the tile under the hero (tiles.cpp) ---
    std::string liquid() const;
    void activate_shrine();
    void tile_effects();

    // --- minions of the hero (minions.cpp) ---
    void raise_minion(const std::string& mk, V2 at, float life, int dmg, int most, float m = 1, float area = 1.0f, float dur = 1.0f);
    void plant_totem(float m = 1, float lng = 1, int more = 0, float ha = 1, float hm = 1);
    void tick_minions();
    bool minion_blocks(Enemy& e, float hd); // a hurtable minion in reach takes the blow
    bool chase_demon(Enemy& e);
    void hurt_minion(Minion& t, int raw);

    // --- class passives and the ultimate (ultimate.cpp) ---
    int class_passive(Enemy& e, int dmg);
    void charge_ult(int amount);
    bool cast_ult();
    void ult_strike(float rad, float mult, int max_hits, bool need_los);
    void add_zone(V2 pos, float rad, float t, int dmg, bool slow = false);
    void tick_zones();

    // --- gear (gear.cpp) ---
    std::string weapon_type() const;      // kind of the worn weapon
    int gear_stat(std::string_view stat) const; // strength of worn pieces with that stat ("atk" counts the weapon)
    int gear_mod(int mod) const;          // sum of a bonus mod on worn pieces
    float eff_crit() const;
    Gear make_item(int slot, int tier, std::string kind = "");
    Gear default_gear(int slot) const;
    bool try_gear_drop(Source src, V2 at);  // rolls the drop chance first
    void roll_gear_drop(Source src, V2 at); // always drops a piece (owned by active_pid)
    bool give_gear(const Gear& g);        // equip or bag; false when there was no room
    void gear_plan(const Gear& g, bool& equip, std::string& room) const;
    bool gear_fits(const Gear& g) const;  // give_gear would take it
    std::string bag_room(const Gear& g, bool taken_off) const;
    static bool gear_has_gems(const Gear& g);
    float keep_score(const Gear& g) const; // -1 for unusable gear, else items::score(g)
    int worst_bag_idx() const;             // weakest unlocked, ungemmed bag piece (-1 if none)
    bool beats_worst(const Gear& g) const; // true if usable and beats weakest bag piece (or bag empty)
    bool item_taken(const Item& it, int pid = 0) const;
    void mark_item_taken(Item& it, int pid = 0);
    bool all_party_took(const Item& it) const;
    void drop_gold(V2 at, int amount, int pid);
    void return_unclaimed_gifts();

    // --- item powers (powers.cpp) ---
    int gpow(std::string_view kind) const; // power of the worn piece of that kind, 0 without one
    int dot_power() const;
    void ignite(Enemy& e, float secs, float mult);
    int weapon_power(Enemy& e, const std::string& kind, int v, int dmg, bool crit);

    // --- curses (curses.cpp) ---
    bool curse_has(const std::string& k) const;
    int curse_heat() const;
    std::vector<std::string> curse_names_held() const; // short names, for the floor banner
    bool curse_wish_on() const;
    float curse_gold_mult() const;
    float curse_xp_mult() const;
    float curse_drop_mult() const;
    float curse_luck() const;
    bool curse_no_potions() const;
    bool curse_no_regen() const;
    bool curse_no_leech() const;
    bool curse_no_dash() const;
    bool curse_no_crit() const;
    bool curse_no_map() const;
    float curse_speed_mult() const;
    float curse_gear_mult() const;
    float curse_attack_rate() const;
    int curse_bosses() const;
    void place_curses();
    const Item* curse_near() const;
    void bind_curse(int pid, const std::string& key);
    bool use_curse();
    void curse_tribute();
    void curse_on_spawn(Enemy& e, bool boss);
    void curse_on_death(const Enemy& e);
    void curse_tick();
    int curse_blow(int raw);
    void curse_bleed(int dmg);

    // --- pylons & pacts (pylons_pacts.cpp) ---
    std::string pylon_active() const;
    float pylon_dmg_bonus() const;
    float pylon_drop_mult() const;
    float pylon_gold_mult() const;
    float pylon_guard() const;
    bool pylon_free_cast() const;
    void place_pylons();
    void activate_pylon(const Item& it);
    void tick_pylons();
    float pact_drop_mult() const;
    float pact_gold_mult() const;
    float pact_xp_mult() const;
    float pact_hurt_mult() const;
    bool pact_no_potions() const;
    void place_pact();
    const Item* pact_near() const;
    bool use_pact();
    void pact_on_kill(const Enemy& e);
    void pact_on_stairs();

    // --- bounties & nemesis (bounties_nemesis.cpp) ---
    bool bounty_active() const;
    void place_bounty();
    void bounty_on_kill(const Enemy& e);
    void bounty_on_potion();
    void bounty_on_chest(const Item& it);
    void bounty_tick();
    void bounty_on_stairs();
    std::string bounty_text() const;
    void nemesis_on_down(const std::string& src);
    void place_nemesis();
    void nemesis_on_kill(const Enemy& e);

    // --- run stats, gambler, mercenaries & market (sanctuary.cpp) ---
    int sanct_cx() const;
    void build_market();
    const Item* market_near() const;
    bool market_bought(const Item& it, int pid = 0) const;
    bool use_market();
    int stat(const std::string& k) const;
    void stat_add(const std::string& k, int n = 1);
    void stat_max(const std::string& k, int v);
    void place_gambler();
    const Item* gambler_near() const;
    int gambler_cost() const;
    bool use_gambler();
    bool is_solo() const;                 // true only in singleplayer (no multiplayer session or party roster)
    void dismiss_mercs_for_party();       // removes solo-only mercenary posts and active mercenaries in multiplayer
    std::pair<int, int> merc_stats_for(const std::string& key) const; // {max_hp, dmg} preview/actual
    void place_mercs();
    const Item* merc_near() const;
    int merc_cost() const;
    static int merc_until(int fl);
    bool use_merc();
    void expire_mercs();
    void refresh_mercs(bool full_heal = true);

    // --- sanctuary shop and the bag (shop.cpp) ---
    float spd_cap() const;
    bool spd_full() const;
    int shop_cost(int slot) const;        // 1 +2 ATK, 2 +6 life, 3 +1 DEF, 4 speed + sight, 5 potion, 6 bag +5
    bool buy_upgrade(int slot);
    bool ascend();                        // shop slot 7: F100+ Endless ascension
    int sell_inv_item(int idx);
    int sell_junk();
    bool equip_inv_item(int idx);
    void sort_inv();
    int sell_all_inv();
    bool unequip_item(int slot);
    bool lock_item(int idx);           // idx < 100 bag, 100 + slot worn
    void toggle_auto_equip();
    void toggle_bag_rule(bool sell);   // true Sell when full, false Swap the worst

    // every hit of the hero on a monster goes through here (blow_wt, hit_el, off_blow, minion_src say what lands it)
    void hit_enemy(Enemy& e, int dmg, bool crit, V2 kb);

private:
    // floor_gen.cpp
    void carve_room(const Rect& r);
    void carve_corridor(V2i a, V2i b);
    void widen();
    void place_doors();
    void try_door(int x, int y);
    std::string pick_layout() const;
    bool pick_dark() const;
    void carve_layout();
    void carve_catacombs(Rng& lr);
    void try_rock(int x, int y);
    void place_braziers();
    Rect nearest_room(const Rect& r) const;
    V2i rand_floor_in(const Rect& r);
    V2i find_free_near(V2i c, int offset) const;
    std::vector<char> enemy_pool() const;
    void spawn_enemy(V2i ep, bool boss, char force = 0);
    void place_stars(const Rect& r, V2i stairs_at);
    float party_hp() const { return 1.0f + 0.45f * (float)party.size(); }
    float party_atk() const { return 1.0f + 0.06f * (float)party.size(); }
    std::vector<int> void_lords; // the lords of this floor of the Void (boss kinds), picked at floor start
    int force_elite = 0;         // Elite Pack: elites this room still owes

    // world.cpp
    void hero_attack();
    int melee_blow(const std::string& wt, const WeaponDef& wd, float dmg, bool crit, int n);
    void award_kill(const Enemy& e);
    void award_boss_relic();
    void tick_enemies();
    void tick_shots();
    void enemy_ai(size_t idx);
    void enemy_act(size_t i);   // enemy_ai + the Deathbound mark on what it shot or cast
    void move_enemy(Enemy& e, V2 dir, float dt);
    V2 path_dir(const Enemy& e);
    V2 walk_dir(Enemy& e, V2 dir);
    bool sees_hero(const Enemy& e) const;
    void alert_pack(const Enemy& e);
    void boss_phase(size_t idx, V2 dir);
    void boss_mech(Enemy& e);
    void boss_zones(Enemy& e, std::string_view style, V2 dir);
    void tick_crush(Enemy& e);
    void tick_doom();
    void burst_soak(const Zone& z);

    void kill_enemy(Enemy& e);
    void sweep_dead();   // pays the kill of an enemy whose life reached 0 (hits, burns, thorns)
    void build_flow();
    void pickup();
    void use_door();
    void spawn_float(float x, float y, std::string text, int kind);
};
