# MicroRPG

MicroRPG is a procedural dungeon action RPG written in GDScript for Godot 4.7.2. Play solo or host a cooperative run for up to six players. The host simulates the world. Clients send actions and receive world snapshots.

![MicroRPG running a dungeon encounter](docs/screenshots/play.png)

## Install

Choose a file from [GitHub Releases](https://github.com/Kxinha/MicroRPG/releases/latest) or [GitLab Releases](https://gitlab.com/kxinha/MicroRPG/-/releases/permalink/latest). The downloads target x86-64, plus one Windows ZIP for older processors and 32 bit Windows 10.

| System | Download | Start the game |
| --- | --- | --- |
| Windows 10 or 11, PC from about 2010 or newer | Windows ZIP (x86_64) | Extract the folder somewhere writable and open MicroRPG.exe. |
| Windows 10 on an older processor (Core 2 Duo, Pentium Dual-Core, Athlon II, Phenom II, AMD E-350, Atom) or 32 bit Windows 10 | Windows ZIP (x86_32) | Same as above. Updates arrive in the 32 bit build too. |
| Debian, Ubuntu and derivatives | .deb | Install with apt, then launch MicroRPG from the applications menu. |
| Fedora, openSUSE and derivatives | .rpm | Install with dnf or zypper, then open MicroRPG. |
| Arch Linux and derivatives | .pkg.tar.zst | Install the local file with pacman -U, then open MicroRPG. |
| Other compatible Linux distributions | .AppImage or Linux ZIP | Mark the AppImage executable and run it, or extract the ZIP and launch MicroRPG.x86_64. |

Each release includes SHA256SUMS. On Linux, place it beside your downloaded asset and run `sha256sum -c --ignore-missing SHA256SUMS`.

### Old and weak PCs

- **Processor**: the Linux files run on any x86-64 processor. They are built with `tools/build-linux-template.sh`, the official Godot 4.7.2 template without SSE4.2, because the official one dies with "Illegal instruction" on a Core 2 Duo, Athlon II, Phenom II, AMD E-350 or Atom. On Windows those processors take the 32 bit ZIP (the 64 bit one says "A CPU with SSE4.2 instruction set support is required").
- **Video card**: OpenGL 3.3 is enough. Windows falls back to Direct3D 11 through ANGLE, also with no video driver at all (Microsoft Basic Render Driver). Linux launchers (`MicroRPG.sh`, the AppImage, `/usr/bin/microrpg`) start the game again with Mesa's software renderer when the card has no OpenGL 3.3, and remember it for 30 days; `MICRORPG_SOFTWARE_GL=1` forces it.
- **System**: Windows 10 or 11 (Godot 4.7 does not start on Windows 7 or 8: it needs WinRT and SHCore functions that came with 8.1 and 10), Linux with glibc 2.28 or newer (2019 and later distros).
- **Graphics**: AUTO starts on LOW without a real GPU (software renderers) and on any GPU that already ran under 40 fps for 6 seconds on that PC. LOW draws the screen at 800x560 and holds 30 fps. The window opens at 85% of the screen, F11 or Alt+Enter switches full screen and the last window size comes back on the next start.
- **Updates and music on a fresh Windows**: a new Windows has about 17 root certificates and fetches the rest only when Windows itself needs them, so Godot's TLS check failed for GitHub and GitLab. `https.gd` retries with Mozilla's root list shipped in `certs/cacert.crt`.
- **Tested on**: Windows 11 and 32 bit Windows 10 freshly installed, with no video driver (Basic Render Driver) and no sound card; Debian 10, 11, 12 and 13, Ubuntu 20.04, 22.04, 24.04 and 26.04, AlmaLinux 8 and 9, Fedora 43 and 45, openSUSE Leap 15.6 and Tumbleweed, Arch (`tests/distros.sh`: zip, native package and AppImage, real drawing with Mesa, HTTPS). Ubuntu 18.04 and other systems older than glibc 2.28 get the error "GLIBC_2.28 not found".
- **Benchmark**: `MicroRPG -- --bench` plays four fixed scenes (same seed on every PC, nothing saved) and prints average fps, 1% low fps and the world tick; the table is also written to `bench.txt` in the save folder. `-- --bench --bench-quit` closes the game at the end.

## Updates from the menu

The installed game checks GitHub and GitLab for a version manifest. When a newer version is required, the menu blocks starting or joining a run. Choose **Update now** to download, verify and install the update. The game restarts automatically. A known pending update stays mandatory across offline restarts. A fresh installation can start offline if it has never discovered an update.

![Required update in the main menu](docs/screenshots/update.png)
![Update download progress](docs/screenshots/update-downloading.png)

## Working on the code

Open `project.godot` in Godot 4.7.2 stable or run `godot --path .` from the repository root. Development runs use the working tree directly. Install matching export templates to build packages or exercise the exported updater.

| Entry point | Responsibility |
| --- | --- |
| `main.tscn`, `main.gd` | Input, menus, rendering, session transitions and update controls |
| `eternal.gd` | Eternal Talents tree, Soul Ember profile and its screen |
| `hud.gd`, `bag.gd`, `skills.gd` | Action bar and globes, inventory with forge, abilities and talents screen |
| `world.gd` | Procedural floors, simulation, combat, items and progression |
| `net.gd` | Host-authoritative ENet sessions, state replication and client version checks |
| `save_mgr.gd`, `ranking.gd` | Local character slots and rankings in Godot's user data directory |
| `game_audio.gd` | Music themes, sound effects and their one time download |
| `ai_bridge.gd` | Local TCP interface for bot players on loopback port 7778 |
| `boot.gd`, `updater.gd` | Mount the active code pack at startup, check mirrors and install updates |
| `packaging/`, `tools/` | Platform layouts, package recipes, manifest generation and publication |

## Heroes, abilities and gear

The action bar holds the class skill (E), five spells (1 to 5, learned at levels 3, 6, 10, 16 and 24) and the ultimate (F), between a life globe and a mana or fury globe. Fury fills by hitting and stays until it is spent. Every level gives a talent point and an **ability point**. Press **T** (or click a **+** over a slot, or Ctrl plus its key) to raise an ability up to rank 10: each rank adds power, area, duration, a shorter wait and a lower cost, ranks 4, 7 and 10 each let you pick an **Empower** for that ability (Fierce, Wide, Lasting, Quick or Thrifty, picking one again stacks it), and ranks 5 and 10 raise the limit of minions and totems. Damage classes leave burning ground and poison clouds behind: Meteor's crater burns for 10 seconds, Flame Wave lays a line of fire, Smoke Bomb leaves poison, and burn and poison grow with your attack. Support classes heal and shield in wide areas: the Cleric's Sanctuary and the Paladin's Consecrate are circles that walk with their caster, and Cleric, Shaman and Paladin carry an aura for friends within 5 steps. Summons survive the stairs, and new skeletons never replace other minions.

Every key of the game can be changed in **Options > Controls**: click an action and press the new key. A key that another action already uses is swapped between the two, and Default keys brings the original layout back. The left mouse button always attacks and the right one casts the class skill.

The inventory (**I**) shows the hero with its eight worn pieces, a 20 slot bag and a forge. **Upgrade** raises a piece up to +10 (+5 and +10 add a bonus stat), **Reforge** rolls its bonus stats again, and **Lock** keeps it safe from selling and from automatic swaps. The detail card shows how every stat changes if you wear the piece.

![Inventory with forge](docs/screenshots/inventory.png)
![Abilities and their ranks](docs/screenshots/talents.png)

## Modes and Eternal Talents

**Singleplayer** and **Multiplayer > Host** ask for a mode before the class. The window fills any screen shape (4:3, 16:9, 21:9): a wider screen shows more of the dungeon instead of black bars.

| Mode | Goal | Hell (demon floors) | Reward |
| --- | --- | --- | --- |
| Trial | Floor 50 | 3% chance that floors 51 to 59 open, then the run ends on 60 | 1 Soul Ember |
| Hard | Floor 100 | Each stretch from 51 to 99 has a 50% chance | 3 Soul Embers |
| Endless | None | 3% per stretch past 50 | Ranking, ascension from floor 100 |

Soul Embers are also dropped by the boss of every floor ending in 9, with a 1% chance per hero. They are spent in **Eternal Talents** on the main menu, a permanent tree of 90 nodes in six branches (Wrath, Bulwark, Arcana, Spirit, Swiftness, Fortune) with tier gates, keystone choices, bridges between branches and a crown at the top. Mastering it costs about 1500 embers. The tree is stored in `user://eternal.json`, applies to every hero of the PC and can be reset for free. In co-op each player brings their own tree; the host applies it.

For co-op, every player can name their hero at the top of **Multiplayer**; the name shows over the hero for the whole party. The host opens **Host a game**, which has three multiplayer saves: an empty one asks for the mode, a saved one opens at once with its floor, the host's hero and the hero of every friend who played in it (shown on the save card). Hosted games save on every new floor, from Save in the menu and when the host leaves. The same screen lists the host's addresses (LAN, Radmin VPN, ZeroTier) with a Copy button. Other players choose **Join by IP** and type or paste the address (Paste button or Ctrl+V, `IP` or `IP:port`). After connecting, a friend the host already knows sees the heroes it saved for them (class, level, best floor, gold) and can **Continue** one or make a **New hero** from zero; the old ones stay saved. The host knows a friend by a random player id kept in that PC's `settings.cfg`, or by the hero name when the friend plays from another PC. Multiplayer works on a local network only, at home or on a virtual LAN such as Radmin VPN or ZeroTier. The host needs UDP port 7777 open in its firewall, and every machine needs the same game version. A shaky link does not end the game: the party waits up to about 15 s for a quiet VPN, and a guest that loses the host reconnects by itself for a minute and gets the same hero back without asking.

## Publishing changes

For ordinary game changes, edit the source on main and run the update publisher with a new version and an English release note. It exports the small script pack, writes its digest and pushes both repositories. Existing installations pick it up from the menu. Editing source alone does not change the version clients see.

```sh
tools/publish-update.sh 4.1.2 "Describe the change players will receive"
```

Engine or bootstrap changes require new executables. The [update and release guide](docs/UPDATES.md) describes the two workflows and the tests. See the [changelog](CHANGELOG.md) for version history and [LICENSE](LICENSE) for licensing. Music and sound authors are listed in the [audio credits](AUDIO_CREDITS.md). Titles use the [Cinzel](https://github.com/google/fonts/tree/main/ofl/cinzel) font under the [SIL Open Font License](fonts/OFL.txt).
