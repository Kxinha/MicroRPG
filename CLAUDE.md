# MicroRPG 7.0, rules for any AI working here

C++20 port of the Godot MicroRPG. Since 2026-12-19 this is THE game: it lives on `main` of GitHub and GitLab.
The old Godot game is gone from the forges (branch deleted 2026-12-19 by the user: "ja era, agora e C++ com Raylib"). Never bring it back; the old 6.x tags and releases stay untouched.
`v7` is kept as a mirror of `main` only because copies up to 7.3.11 look for updates there (publish-update.sh pushes both).
`update/audio-2.zip` and `update/ambience-2.zip` must stay on `main`: every 7.x copy downloads its music from there.
Read `PROGRESS.md` first: what is done, what is TEMP, what comes next.

## Commands (always through run.sh)
- `./run.sh check`  build + all tests + short bot simulation. Run before every commit. Must end with `check OK`.
- `./run.sh test [name]`  tests only.
- `./run.sh sim --seed 1337 --floor 1 --ticks 36000 --every 600 [--map] [--class Rogue]`  bot plays with no window, one text line per N ticks. `--map` also prints the map and every enemy at the end. Exit 2 = bot stuck.
- `./run.sh shot --seed 1337 --floor 3 --auto --frames 300`  picture to `/tmp/mrpg7_shot.png` (`SHOT=path` to change). Runs in its own Xvfb with an empty environment: never opens a window on the desktop. Never run the game window any other way in tests.
- Game flags: `--slot N` / `--load N` (saves in ~/.local/share/microrpg7). Screenshot flags: `--bag` (bag screen), `--talents` (Abilities tab), `--attrs` (Attributes tab), `--spellbook` (Spellbook tab), `--bigmap` (map), `--screen menu|slots|mode|class|multi|help|options|controls|eternal|achievements|catalog|ranking|pause|dead|victory`, `--lv N`, `--boss`, `--wish h|v|hv` (Hellbound / Voidbound bosses), `--bind KEY` (a sigil bound on frame 3, e.g. deathwish), `--class X`.
- `./run.sh build [release]`  only build. Use this to compile: `play` and `release` OPEN THE GAME WINDOW on the user's desktop, only the user runs those.
- `./run.sh` / `./run.sh play --seed 5`  play (debug build with sanitizers). `./run.sh release` optimized. Never run these from an AI session.

Builds live in `/mnt/Samsung980Pro/ArchLinux/DESENVOLVIMENTO/microrpg7` (debug, release, deps). Never build on the system SSD; if the Samsung is not mounted, stop and tell the user.

## Publishing (user policy, 2026-12-18)
- Players get new versions INSIDE the game: `tools/publish-update.sh VERSION "notes"` puts the zips and
  `update/manifest.json` on `main` (and the `v7` mirror) of both forges. NO release for routine work ("não gosto de ficar
  lançando release à toa"); a release only for a new install base. The game refuses to start a run while an
  update is pending (update screen: Update / Quit). Never delete releases or files on the forges.
- `tests/update_e2e.sh` before publishing anything that touches the updater.

## Code rules
- `src/core/` = the game rules, **no Raylib include ever**. Tests and the simulation link only this.
- `src/game/` = window, drawing, input. Reads `World`, never holds game rules.
- `src/headless/` = the simulation. `tests/` = one file per subject, `TEST(name)` + `CHECK(cond)` from `tests/check.h`.
- Simple C++: structs, functions, `std::vector`, `std::string`. No inheritance trees, no template tricks, no ECS library, no exceptions for flow.
- One subject per file, clear names (`floor_gen.cpp`, `world.cpp`). When a file passes ~800 lines, split it by subject.
- Randomness only through `Rng` (`src/core/rng.h`), seeded from `map_seed` + floor. Never `rand()` or `<random>` distributions. Same seed = same floor, tests depend on it.
- Logic runs at a fixed 60 Hz (`TICK_DT`), never with frame time.
- When porting from Godot keep the same numbers and mark the function `port`. Anything invented as a stand-in is marked `TEMP` and listed in PROGRESS.md.
- Every new rule gets a test. Every bug found gets a test that fails before the fix.
- Git: **no commits unless the user asks** (2026-12-17: the user wants everything local for now). When asked, small commits, one step each, message says what changed for the player.

## Art
`assets/tiles.png` (34 px cells, row per biome, row 13 special tiles) and `assets/actors.png` (64 px, cells in `src/game/actor_cells.h`, made by `tools/gen_actor_cells.py` from the Godot `actors.gd`). Both come from the Godot build (CC0 Dungeon Crawl Stone Soup tiles).
