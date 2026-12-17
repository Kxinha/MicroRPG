# MicroRPG 7.0, progress

Port of the Godot MicroRPG 6.8.0 (about 31 000 lines of GDScript) to C++20 + Raylib 6.2 (OpenGL 2.1).
Order agreed with the user: core first (world, combat, enemies, loot) with text logs, then interface, last online and updater. The Godot game stays the official one until this catches up.

## Done (step 1, 2026-12-17)
- Project skeleton: CMake, `run.sh` (play, release, test, sim, shot, check), ASan + UBSan in debug, all warnings, Raylib 6.2 fetched once to the Samsung disk, built with OpenGL 2.1.
- `Rng` PCG32, deterministic everywhere.
- Floor generation ported from `world.gd gen_floor`: sizes (`floor_size`, `room_count`, `room_enemies`, `kill_quota`), rooms + corridors, farthest room gets the stairs, boss arena, loop corridors, `_widen`, layouts Cavern / Pillar Hall / Catacombs, doors, pillars, pools, braziers on dark floors, dark roll, traps, shrine, mana spring, items ($ ! C), sanctuary every 10 floors, 10 biomes, enemy pool with natives, enemy life/attack curves (hp_scale, depth, deep_atk, elites, early softening, boss life and might, Ancient every 25).
- Hero: 8 classes stats, movement with wall sliding, melee blow (reach, radius, swing cone, 3 nearest, crit x1.75, stops at walls), armor and chip damage, tanks take 35% less, potions, pickups, door key (monsters never open doors), stairs when the kill quota is met.
- Enemies: sleep far away (WAKE_DIST 20), see the hero with line of sight, hunt 12 s, walk a flow field (radius 26) around walls, melee hit.
- Headless simulation with a bot (`./run.sh sim`), state dump with map.
- Window: tiles per biome, sprites from actors.png, hero paper doll (base, head, weapon), HP bars, slashes, damage numbers, dark floors lit around the hero, HUD, zoom, F1 bot, PgDn next floor, isolated screenshots.
- Tests: 16 (determinism, reachability of stairs and every enemy on 5 seeds x 120 floors, size curve, bosses, sanctuary, combat, armor, potion, doors, death, bot clears floors 1 and 2).

## Done (step 2, 2026-12-17)
- Experience and levels ported from `_award_enemy_kill` and `_grant_xp`: XP and gold per kill (boss, elite, combo up to x5 for 5.5 s, softer first 20 floors), `xp_for_next`, level up = +4 life full heal, +1 attack, +1 point. Gold always drops as a pile.
- Boss relics (Titan Core, Blood Gem, War Crest, Wind Feather).
- Potion heal from Godot: max(8 + 2 LV, 30% life) x `deep_heal`.
- Life steal per hit (capped at 6% life) and knockback (x1.8 for Hammer and Maul, none for Orc, Golem and tank kinds).
- `req_level_for_next` shown in the floor text and the HUD turns orange when the hero is under it (Godot does not lock the stairs with it either).
- HUD: level, attack, XP bar, combo. Bot picks loot close by before the stairs.
- 26 tests. Bot now reaches floor 8 or 9 on seeds 1 to 5 (was floor 5) and dies there at LV 6 against LV 8 expected: gear and the shop are what is missing.

## TEMP (stand-ins to replace with the real port)
- Wind Feather relic adds speed without the per class cap (`spd_cap`).
- Enemy attack: every kind is melee with 1 s cooldown (real AI kinds: kiter, charger, ambush, necro, lich... not ported).
- Ranged weapons swing like a sword (no projectiles yet).
- Chest drawn with the anvil icon. No gear drops yet.
- Hero sprite has no body armor layer.
- Traps, shrine, mana spring and braziers do nothing yet.

## Next steps (in order)
1. Items: `items.gd` rarities, drops, gear stats, inventory (core only, text first). First because the Godot difficulty curve assumes gear.
2. Enemy AI kinds and projectiles (kiter, charger, ambush, necro summons, boss specials and zones).
3. Traps, shrine, spring, braziers lighting, fog of war and shadow cast sight.
4. Ranged weapons, spells (`spells.gd`), class skills.
5. Save and load (JSON), then the interface (menus, bag, HUD like Godot 5.x), audio.
6. Hell, Void, sanctuary market, mutators, runes, portals, secrets, the rest of the modules.
7. Multiplayer (authoritative server), online ranking, updater, packages, 32 bit build.

## Notes
- Raylib 6.2 also has `OPENGL_VERSION=Software` (built in software renderer, seen in its CMakeOptions.txt). Candidate for PCs with no usable GPU; not tried yet.
- Godot reference for each rule: `~/Projects/micro-rpg/world.gd` (function names kept the same, without the leading underscore).
