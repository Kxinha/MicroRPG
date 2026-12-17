# MicroRPG 7.0 (C++ port, work in progress)

Endless procedural dungeon action RPG. This is the C++20 + Raylib rewrite of MicroRPG (Godot), made to run on very old PCs (OpenGL 2.1) and to be easy to develop with AI help.

Not playable as a full game yet. See `PROGRESS.md`.

| You want | Command |
|---|---|
| Play (debug) | `./run.sh` |
| Play fast | `./run.sh release` |
| Run the tests | `./run.sh test` |
| Watch the bot play as text | `./run.sh sim --seed 1337 --every 600` |
| Take a screenshot | `./run.sh shot --floor 3 --auto` |
| Check everything | `./run.sh check` |

Needs `cmake`, `ninja` (optional), a C++20 compiler, X11/Wayland dev libraries for Raylib, and `xvfb-run` for screenshots.

Controls: WASD move, left mouse or Space attack, E door, Q potion, mouse wheel zoom, F1 bot plays, PgDn next floor, F12 screenshot.

Art: Dungeon Crawl Stone Soup tiles (CC0). Code: GPL 3.0.
