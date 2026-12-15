# MicroRPG v4.0 (Godot 4.7, Tactical Dark-Dungeon Action RPG, No Audio, AI & Multiplayer Ready)

## v4.0 additions
- Weapons: 8 types in `World.WEAPONS` (Sword, Axe, Spear, Dagger, Hammer, Bow, Staff, Crossbow) with own cooldown, reach, area, damage; class pools in `CLASS_WEAPONS`; `weapon_type(p)`.
- Loot: Rare+ items roll bonus mods (`crit`, `ls`, `gold`, `xp`, `spd`, `thorns`, summed by `gear_mod`); Mythic/Ancient get unique names; old gear goes to the bag on auto-equip; bag `BAG_SIZE` 20; `sell_inv_item`, `sell_junk`, `sort_inv`, `sell_value`, `item_score`.
- Bosses on floors x5 and x9 (`is_boss_floor`): one unique boss per biome (`BOSS_KINDS`, ten biomes of ten floors, `BIOMES`), enrage at 50% HP with minions, specials (summon, charge, nova, shock, spiral, blink), Ancient version every 25 floors, life and attack measured against a plain enemy of the floor (`boss_life`, `boss_might`), nothing else on the floor above half the boss's life, boss loot and relic shared with the party, boss HP bar.
- Treasure Goblin (`Q`, ai `flee`): rare, runs away, escapes 12 s after being seen, drops gold x8 and 2 rare+ items.
- Maps: bigger boss arena, extra loop corridors, pillar rooms, pools `=` (lava, acid, tar, frost or void by biome, dash crosses safely), dark floors with braziers `b` (lit `B`), enemy HP scaling `1.035^floor`.
- `ranking.gd` (`Ranking`): local top 10 in `user://ranking.json`, score = asc*100 + floor, submitted on floor change, death and leaving.
- UI: Ranking menu entry, inventory with cursor/compare/sell (`W/S A/D E X J O`), weapon in HUD. RPC `req_inv(action, idx)`.
- Tests: `tests/sim.gd` (bot soak to F60), `tests/shot.gd` (screenshots, run with `xvfb-run`; uses save slot 3 and deletes it).

## Files
- `world.gd` (`World`): Tactical real-time simulation (`tick(dt)`), 5 classes (`Warrior`, `Rogue`, `Mage`, `Paladin`, `Ranger`) + class skills (`MP`), 4-branch infinite Talent Tree (`T`), Boss Relics, Kill Combos (`x2..x5`), Best Floor record, Fog of War + Line of Sight + Doors (`+`/`/`) + corner-nudging, 13 enemies (`Slime`, `Goblin`, `Orc Brute`, `Skeleton Archer`, `Dark Mage`, `Shadow Assassin`, `Necromancer`, `Vampire`, `Wraith`, `Stone Golem`, `Lich`, `Demon`, `Dungeon Boss`) with FSM AI + Elite affixes, 10 biomes + Sanctuary Safe Zone every 10 floors, Status Effects (`Poison`, `Burn`, `Slow`), Chests (`C`), Traps (`^`), Shrines (`&`), Mana Springs (`~`), 7-tier procedural gear + Inventory, exponential long-term XP + Ascension at Floor 100+.
- `save_mgr.gd` (`SaveMgr`): 3-slot JSON persistence (`save_slot_1..3.json`) with legacy migration and isolated-dir support.
- `net.gd` (`Net`): Authoritative ENet multiplayer (`:7777`, 20 Hz sync), offline pause, auto-save, party callouts (`F5-F7`), talent/shop/inventory RPCs.
- `ai_bridge.gd` (`AIBridge`): Local TCP server (`127.0.0.1:7778`) for external AI bots (~75 tokens/update, supports `TALENT 1-4`, `SPELL 1-3`, `BUY 1-5`, respects Fog of War `?`).
- `main.gd` + `main.tscn`: Mouse+Keyboard English Menu, Save Slots (`1-3`), Class Select (`1-5`), Talents (`T`), Inventory (`I`), Fullscreen Map (`M`), Help (`H`), Pause (`ESC`), VSync (`V`, default OFF), tile art per biome (`tiles.png`, built by `tools/build_tiles.py`), lit and dark floors, mouse wheel zoom, particles, HP/MP/XP bars, multiplayer nametags, minimap chests, Exit compass.
- `tests/test_world.gd`: 54 isolated automated tests (`godot --headless --path . --script res://tests/test_world.gd`).

## Gear and rarity

`items.gd` owns names, powers, drop sources and `odds()`. `world.gd` rolls with it and `catalog.gd` (the item catalog, found gear in `user://codex.json`) shows the same numbers. Icons are `items.png`, built by `tools/build_items.py` from the CC0 Dungeon Crawl tiles. 34 kinds x 7 names in 8 slots (`Items.SLOTS`); `Items.USERS` limits kinds to classes and drops only roll kinds the finder can use. Enemy arrows come only from the Amulet power (Hunter's Eye, `World.gpow`). Heroes, monsters, props and projectiles are sprites from `actors.png` + `actors.gd`, built by `tools/build_actors.py`; heroes are a paper doll that follows the equipped gear. Floor growth is `floor_size`, `room_count` and `room_enemies` in `world.gd`; check changes with `tests/balance.gd`.

## Spells, hunting and ambience

`spells.gd` lists 5 mana spells per class (`Spells.LIST`, learned at `Spells.LEVELS` 3, 6, 10, 16, 24) on keys 1 to 5; strong ones have a cast time (`chan_t`), then `_effect` runs. Summons are totems of kind `skel` with a `mk` (`World.MINIONS`). Also the AI command `SPELL n` and the net action `spell`. `Spells.cast` does the effect, `Spells.tick` ends timed buffs (`hide_t`, `rage_t`, `angel_t`, `bone_t`); enemy statuses are `stun_t`, `slow_t` and `psn_t`. Enemies that saw a hero keep hunting for `HUNT_T` seconds and walk a cached 4 neighbour flow field (`_flow`, radius `FLOW_R`) around walls; the first one to spot a hero alerts its pack (`_alert_pack`), and a hit from the dark starts a hunt too. `game_audio.gd` downloads a second pack `update/ambience-N.zip` (built by `tools/build_ambience.py`): a looping bed per biome, a dark layer, random far noises and cries of unseen enemies; biome music only plays when a new biome starts and then rests `MUSIC_REST` seconds. Dark floors show less (`sight`) and are drawn much darker, with glowing eyes on enemies.

## The deep (4.9.0)

`deep.gd` holds the 16 kinds of floor 61 to 1501 (`DEFS`, lower case letters, one trick each in `act`), veterans (`RANKS`, enemy field `rk`) and the specials of the four elder bosses (`World.BOSS_KINDS` from `FIRST_ELDER`, floors 195, 295, 395...). Read any enemy with `World.enemy_def(k)`. Hell keeps only demons.

## Mouse, fury and passives (4.8.0)

`set_input` takes `aim`, the vector in tiles from the hero to the cursor (zero without a mouse): it sets the facing and `aim_d`, which ground spells use (`Spells._aimed`). Movement and dash follow the feet. Keyboard attacks use `_aim_help`. `World.FURY` classes keep fury in `mp` (0 to 100): `_gain_fury` on weapon hits only, `Spells.FURY_COST`, `FURY_POWER`, full bar attacks faster. `_class_passive` holds one passive per class. Compare classes with `tests/class_dps.gd`.

## Hell, speed and HD art (4.7.0)

`World.is_hell(fl)` decides from the run seed if a stretch x1 to x9 past floor 50 is Hell (`HELL_CHANCE`); it is the biome `HELL`, outside the rotation, with `HELL_POOL` enemies, `HELL_ATK` / `HELL_HP` / `HELL_PAY` in world.gd, `HELL_LUCK` / `HELL_DROPS` in items.gd and the `ARCHDEMON` boss on x9 (`is_hell_end`). `is_boss_floor` covers both kinds of boss floor. `spd_cap(p)` limits bought speed per class (`SPD_ROOM`) and `SPD_GEAR_MAX` limits gear speed. `build_actors.py` upscales the 32 px tiles to 64 px with outline and light; the dark music (`d_` tracks) lives in the ambience pack.

Trial length comes from `trial_waves()` (3 early, 5 on floors 30 to 50, 20 on 100, 30 on 200, at most 50). Long trials grow each wave, bring a champion every 5 waves, pay more prizes and hold the Reaper.

## Aspects and pylons (5.5.0)

`aspects.gd` lists 24 aspects (`Aspects.LIST`: name, name prefix, text, values for Legendary/Mythic/Ancient/Void). `make_item` rolls one on Legendary+ pieces (`it["asp"]`, `Aspects.CHANCE`), `World.title_item` builds the name with its prefix, `World.asp(p, key)` sums the worn ones. Effects live in world.gd: `_asp_dmg` (multiplier), `_asp_procs` (lightning, sparks, stars, cull; they never recurse, they only lower hp and the sweep at the start of the enemy tick kills), `_asp_on_kill`, `_asp_taken`, `echo_refund`, `_tick_aspects`; minion hits are marked by `_minion_src` (projectiles with `mn`). The forge's third tab (G) extracts an aspect into the hero's book `p["aspb"]` (`extract_aspect`, the piece is destroyed) and imprints one on a Legendary+ piece (`imprint_aspect`), net actions `asp_x` and `asp_i:KEY`. `pylons.gd` places pylons (`{"k": "Y", "pk"}`) from the floor seed; touching one buffs every living hero for 30 s (`p["pyl"]`, `p["pyl_t"]`). Tests `tests/test_v56.gd`, screens `tests/shot_v56.gd`. Every test with a window runs through `tests/iso.sh` (empty env, own Xvfb, X11, Dummy audio), never plain xvfb-run.

## Altars of Pact and elite affixes (5.6.0)

`pacts.gd` places a red altar (`{"k": "A", "pk"}`) on about one floor in five from floor 8 (never Daily or sanctuaries). The door key next to it (`use_door` then `Pacts.use`) seals the pact for the whole party in `World.pact = {"k", "by"}`: blood (monsters hit 60% harder, double drops), flesh (80% more life, double XP and +50% gold), swarm (a pack of elites with `pk_drop` that each drop gear), glass (50% more damage taken, a Legendary+ piece for every living hero on the stairs) and greed (no potions, +150% gold). `Pacts.on_stairs` pays glass and clears it; `gen_floor` clears it too. The pact syncs in `to_net`/`to_dict`. `elites.gd` gives the affixes real effects: Shielded (`e["shd"]`, 30% life shield, absorbed in the damage path), Berserk, Frozen, Arcane orbs, Teleporter blinks, Molten fire on death, Splitter halves (`split`), and from floor 60 a second affix (`affix2`). Tests `tests/test_v57.gd`, screens `tests/shot_v57.gd` (run through `tests/iso.sh`).

## Set items (5.7.0)

`sets.gd` lists 9 sets (`Sets.LIST`: name, name part, colour, 2 piece mods, 4 piece aspect, theme). From floor 15 (never in the Daily) `make_item` may tag an Epic+ piece with `it["set"]` (`Sets.CHANCE` by tier) and `title_item` puts the set's part in the name. Worn pieces of one set on different slots wake bonuses: 2 add to `World.gear_mod` (`Sets.mod`), 4 add the set's aspect at Mythic strength to `World.asp` (`Sets.aspects`), 6 add +25% `dmg` and +10% `dr`. Auto equip never swaps out a piece that holds a bonus of 2+ (`_give_gear`). Dropped set pieces carry `st` for a green beam (`Loot.gear`), the item card shows a green set box (`bag.gd`), and the Pact of Glass pays a piece of a worn set half the time. Tests `tests/test_v58.gd`, screens `tests/shot_v58.gd`.

## Curse Sigils and Heat (5.8.0)

`curses.gd`: every sanctuary from floor 10 (not the Daily) shows three sigils (`{"k": "K", "ck"}`, from the seed, never a curse already at `MAX_STACK` 3). The door key next to one (`use_door` then `Curses.use`) adds a stack to `World.curses = {key: stacks}` for the rest of the run and removes the other sigils. Heat is the sum of the stacks: drops x(1 + 0.10 Heat), gold and XP x(1 + 0.12 Heat), +6% luck per Heat. Curses hook into `_spawn_enemy` (`Curses.on_spawn`: iron, fury, haste, tyrant; `elite_bonus` for chosen), room monster count (`horde_mult`), the potion heal (`heal_mult`), `sight` (gloom) and `_count_kill` (embers fire). `init_game` clears them; they sync as `cur` in `to_net`/`to_dict`. Items "P", "A" and "K" are skipped by the walk-over pickup (5.6 crashed when a hero stood on an altar). Tests `tests/test_v59.gd`, screens `tests/shot_v59.gd`.

## Bounties (5.9.0)

`bounties.gd`: from floor 5, about one normal floor in three (not sanctuaries, boss or Void floors) posts a contract in `World.bounty = {k, need, have, t0, lim, done, fail, id}`, chosen from the floor seed in `gen_floor` after `_place_mimics`. Kinds: wanted (a marked elite `e["wanted"]` with 2.5x life, red ring and minimap mark), elites (slay N), swift (stairs within `lim` seconds, more with runes), sober (stairs with no potion), chests (open every non secret chest). Hooks: `_count_kill` (`on_kill`), the potion in `set_input` (`on_potion`), the chest pickup (`on_chest`), `tick` (`Bounties.tick`, swift timer) and the stairs (`on_stairs`). Done pays every living hero a vault grade gear roll and gold on the ground. Syncs as `bty`; `wanted` is in `NET_ENEMY_KEYS`. Tests `tests/test_v60.gd`, screens `tests/shot_v60.gd`.

## Set attunement and boss affixes (5.10.0)

A hero learns a set the first time one of its pieces reaches them (`Sets.learn` in `_give_gear` and `_bag_or_sell`, stored in `p["setb"]`; `Sets.known` also counts pieces in `inv` and `gear` so old saves work). The forge's G cycle is now Forge, Gems, Aspects, Sets (`bag.gd` `set_tab`, `_sets`): `<`/`>` (comma/period) pick a known set, K sends `set_a:KEY` and `World.attune_set` retags an Epic+ piece (`Sets.ATTUNE_TIER`) for `Sets.attune_cost(tier, floor)` gold. `aspb` and `setb` survive in MP characters (`net.gd hero_from`). Bosses roll an affix from floor 30 and two from floor 100 (`Elites.on_boss`, pool `BOSS_POOL`: Shielded, Berserk, Frozen, Arcane, Vampiric, Armored); the boss bar shows them (`Elites.boss_tag`). Tests `tests/test_v61.gd`, screens `tests/shot_v61.gd`.

## The Gambler and newer achievements (5.11.0)

`gamble.gd`: every sanctuary from floor 10 gets a golden idol (item `"J"`, placed by `Gamble.place` after `Curses.place`, skipped by the walk-over pickup). The door key next to it (`use_door` then `Gamble.use`) pays `Gamble.cost` = (150 + 30 floor) x 1.6^n, where n is that hero's wagers in this sanctuary (`World.gambles = {pid: n}`, cleared in `gen_floor`, synced as `gmb`), for a piece rolled with the `prize` odds (never Common) dropped as owned ground loot. Epic+ wagers take a set the hero knows 35% of the time. Stat `gamble`. Eleven achievements (`boss2` via stat `boss2` on a two affix boss kill, `pact1`, `heat5/15/27`, `bounty1/25`, `gamble10`, `set4/6`, `scholar`), new group "Daring". Tests `tests/test_v62.gd`, screens `tests/shot_v62.gd`.

## Mercenaries (5.12.0)

`mercs.gd`: every sanctuary from floor 10 gets three hiring posts (items `"H"` with `mk` guard, archer or imp, bottom row, skipped by the walk-over pickup). The door key next to one (`use_door` then `Mercs.use`) pays `Mercs.cost` = 250 + 35 floor and adds a totem `{kind "skel", mk golem/archer/demon, merc true, mn key, hp, mhp}`, so it runs on the Summoner minion code (`_tick_skeleton`, `_bodies`, `_hurt_minion`) and minion hits add the hero's gear like any minion. One per hero; a new hire replaces it. It survives floor changes even while its hero is down (`gen_floor` totem filter), never times out (has `mhp`), and `Mercs.refresh` in each sanctuary heals it and rescales life (hero max_hp x 1.6/0.7/1.0) and damage (hero atk x 0.6/0.85/1.0). Summoner caps skip `merc` totems (`world.gd` bones filter, `spells.gd` minion cap). Drawn gold tinted with its name (`main.gd`). Stat `mercs`. Tests `tests/test_v63.gd`, screens `tests/shot_v63.gd`.
