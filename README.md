# MicroRPG 7 (C++20 + Raylib)

MicroRPG 7 is a lightweight, fast procedural dungeon action RPG rewritten from Godot 4 (v6.8.0) into clean **C++20 + Raylib 6.2 (OpenGL 2.1)**. Designed to run smoothly even on very old hardware (Core 2 Duo, Intel GMA / OpenGL 2.1, 32-bit Windows and Linux) while keeping the full depth of MicroRPG: endless procedural dungeons, 8 classes, 42 item kinds, 8 rarities, Forge, Gems, Aspects, Sets, Eternal Talents, 7 Magic Schools, Curses, Pylons, Pacts, Bounties, Nemesis, Run Goals, Sanctuary Market Hall, Bat Familiar, Ascension, and 6-player LAN co-op.

## Highlights vs. Godot 6.8.0

- **Tiny footprint**: ~4 MB portable packages and AppImage (no engine runtime). The recorded music and sounds (58 MB, the same packs as 6.8.0) download once on the first start.
- **OpenGL 2.1 ready**: runs natively on old iGPUs without needing OpenGL 3.3 or ANGLE.
- **Old Linux too**: the Linux build needs only glibc 2.28 (Debian 10, Ubuntu 20.04, RHEL/Alma 8, openSUSE Leap 15 and newer) and falls back to Mesa's software OpenGL when the GPU driver gives no OpenGL 2.1.
- **Pure C++20 deterministic simulation**: `src/core/` has **zero** Raylib or OS UI dependencies, tested with **275 automated unit tests** (`./run.sh check`) and headless bot simulations (`./run.sh sim`).
- **The same game as 6.8.0**: every gameplay system of MicroRPG 6.8.0 is ported into small C++ files and checked against the running Godot build. Map pings, the three multiplayer saves and the online ranking client (off until a server address is set, as in 6.8.0) are in since 7.2.0; the few small differences left are listed in [PROGRESS.md](PROGRESS.md).

## Install

### Linux (one-line installer)

```sh
curl -fsSL https://raw.githubusercontent.com/Kxinha/MicroRPG/main/install.sh | bash
```

*(Or from GitLab: `curl -fsSL https://gitlab.com/kxinha/MicroRPG/-/raw/main/install.sh | MICRORPG_MIRROR=gitlab bash`. Pass `bash -s -- --user` for an AppImage install without root, or `--uninstall` to remove.)*

### Direct downloads

Choose a package from [GitHub Releases](https://github.com/Kxinha/MicroRPG/releases/latest) or [GitLab Releases](https://gitlab.com/kxinha/MicroRPG/-/releases/permalink/latest):

| System | Package | How to run |
| --- | --- | --- |
| Any Linux (one line) | `curl -fsSL https://raw.githubusercontent.com/Kxinha/MicroRPG/main/install.sh \| bash` | Auto-detects `.deb`, `.rpm`, `.pkg.tar.zst`, or AppImage |
| Windows 10/11 (64-bit) | `MicroRPG-7.3.0-windows-x86_64.zip` | Extract and run `MicroRPG.exe` |
| Windows (32-bit / older CPUs) | `MicroRPG-7.3.0-windows-x86_32.zip` | Extract and run `MicroRPG.exe` |
| Debian, Ubuntu, Mint, Pop!_OS | `microrpg_7.3.0-1_amd64.deb` | `sudo apt install ./microrpg_7.3.0-1_amd64.deb` |
| Fedora, openSUSE, Nobara | `microrpg-7.3.0-1.x86_64.rpm` | `sudo dnf install ./microrpg-7.3.0-1.x86_64.rpm` |
| Arch Linux, Manjaro, CachyOS | `microrpg-7.3.0-1-x86_64.pkg.tar.zst` | `sudo pacman -U microrpg-7.3.0-1-x86_64.pkg.tar.zst` |
| Any Linux (no install) | `MicroRPG-7.3.0-x86_64.AppImage` | `chmod +x` and run |
| Portable Linux (64-bit) | `MicroRPG-7.3.0-linux-x86_64.zip` | Extract and run `./MicroRPG.sh` |
| Portable Linux (32-bit) | `MicroRPG-7.3.0-linux-x86_32.zip` | Extract and run `./MicroRPG.sh` |

Verify downloads with `sha256sum -c --ignore-missing SHA256SUMS`.

**Updates install from the game itself** (7.3.0 and newer): when a new version is out the main menu offers **Update now**, downloads it, checks it and restarts. Nothing to download again from this page, no password, also for the `.deb`, `.rpm`, pacman and AppImage installs.

**Needs** a graphics card with OpenGL 2.1 and its driver (any GPU from about 2006 on). Linux needs glibc 2.28 or newer. On Windows without a GPU driver (Microsoft Basic Display Adapter, most virtual machines) the game downloads Mesa's OpenGL once (23 MB) into its data folder and draws with every processor core; until then `MicroRPG-software.exe` plays. A real graphics driver is still faster. Music downloads with the system's `curl` (Windows 10 and 11 have it; on Linux `curl` or `wget`).

## Gameplay Systems

- **8 Classes**: Warrior, Mage, Paladin, Rogue, Ranger, Shaman, Summoner, Cleric, each with a unique class skill (`E`), 5 class spells (`1`–`5`), Ultimate (`F`), Ranks 1–10, and Empowers (`Fierce`, `Wide`, `Lasting`, `Quick`, `Thrifty`).
- **35 Attributes & 7 Magic Schools**: Strength, Combat Agility, Dexterity, Resilience, Precision, Agility, Intelligence + Fire, Ice, Storm, Poison, Necro, Demonic, and Divine spellbooks (`28` spells, scrolls, custom hotbar slots, and Staff/Wand/Scepter extra slots `6`/`7`/`8`).
- **Gear, Arsenal & Crafting**: 42 item kinds, 8 rarities (Common to Void), dual-wielding, damage types & elemental resistances, Forge (`+1` to `+10`, Reforge, Void Infuse), Gems (drill, socket, fuse), Aspects (extract, imprint), and 6-piece Sets (attune).
- **Endgame & World**: Trial (F50), Hard (F100), Endless, Daily Challenge, Hell & Void Realms, 15 Curse Sigils & 2 Dark Wishes, Pylons, Altars of Pact, Bounties, Nemesis, Rare Floor Events (Gold Rain, Blood Moon, The Horde, Ghost Merchant), Trial Altars, Secret Vaults, Bat Familiar, and Floor 100+ Ascension.
- **Progression & Meta**: 90-node Eternal Talents tree (Soul Embers), 48 Achievements, Run Goals, 3-page Item Catalog (Codex), Local Ranking, Character Roster, and Sanctuary Market Hall (Gambler, Mercenaries, 20 gear/scroll pedestals).
- **6-Player LAN Co-op**: Host-authoritative TCP networking (port `7777`) with up to 6 heroes in the same room, floor gifts, tank Crush intercept, Burden head-sharing, and party curse voting.

## Controls

| Action | Default Key |
| --- | --- |
| Move | `W` `A` `S` `D` / Arrow keys |
| Attack / Class Skill | Left Click or `Space` / Right Click or `E` |
| Spells / Ultimate | `1`–`5` (and `6`–`8` with Staff/Wand/Scepter) / `F` |
| Dash / Potion | `Shift` / `Q` |
| Inventory & Forge | `I` (`U` upgrade, `R` reforge, `G` drill, `K` socket, `C` fuse, `F`/`P` aspect, `T` set, `V` void, `H` off-hand, `Y` drop 100g) |
| Talents, Attributes & Spellbook | `T` |
| Big Map / Pause / Options | `M` / `Esc` |
| Save / Load / Auto-Bot | `F5` / `F9` / `F1` |

Every key can be rebound in **Options > Controls**.

## Building from Source

Requires `cmake` (>= 3.24), `ninja` (optional), a C++20 compiler (`g++` or `clang++`), and X11/OpenGL dev libraries for Raylib (Raylib 6.2 is fetched automatically via CMake FetchContent).

| Task | Command |
| --- | --- |
| Build & play (debug + sanitizers) | `./run.sh` |
| Build & play (optimized release) | `./run.sh release` |
| Run all 275 unit tests | `./run.sh test` |
| Run headless bot simulation | `./run.sh sim --seed 1337 --every 600` |
| Take isolated screenshot (Xvfb) | `./run.sh shot --floor 3 --auto` |
| Full check (build + tests + sim) | `./run.sh check` |
| Build all distribution packages | `./tools/package.sh` (Linux builds in an AlmaLinux 8 podman box) |

## Architecture

- `src/core/`: pure C++20 game simulation, dungeon generation, combat, AI, items, crafting, progression, JSON save/load, LAN networking, and updater (zero Raylib dependency).
- `src/game/`: Raylib 6.2 renderer, HUD, menus, inventory/forge UI, skills/attributes/spellbook UI, recorded music and sound effects (OGG packs downloaded once), and input handling.
- `src/headless/`: text mode bot simulator and soak tester.
- `tests/`: 275 deterministic unit and integration tests, plus `tests/launcher.sh` for the Linux launcher.
- `packaging/` & `tools/`: cross platform packaging scripts (`.deb`, `.rpm`, `.pkg.tar.zst`, `AppImage`, Windows 64/32-bit, Linux 64/32-bit).

## License & Credits

- **Code**: [GPL-3.0-or-later](LICENSE). Copyright (C) 2026 Kxinha. If you share it, changed or not, the source code has to stay open under the same license and the credit to Kxinha with the link to this repository has to stay (section 7(b) of the GPL, at the end of [LICENSE](LICENSE)).
- **Art**: Dungeon Crawl Stone Soup tiles (CC0).
- **Fonts**: Source Sans 3 and Cinzel (SIL Open Font License, in `assets/fonts`).
- **Music and sounds**: human composers and recorded sound packs (CC0 and CC-BY), the same packs as MicroRPG 6.8.0; every track and its author in [AUDIO_CREDITS.md](AUDIO_CREDITS.md).
