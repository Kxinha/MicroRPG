# Changelog

Full releases include platform downloads. Subsequent code updates can ship through the in-game menu.

## 4.1.1 (2026-12-10) — first public release
- Install gameplay updates directly from the main menu on Linux and Windows.
- Keep a known mandatory update pending across restarts and offline checks.

## 4.1.0 (2026-12-10) — development build
- Prepared packages for Linux (AppImage, pacman, deb, rpm, portable zip) and Windows 10/11.
- The game updates itself from GitHub or GitLab. Small code updates install from the main menu in a second, no new download from the releases page.
- No run can start while an update is pending: the menu shows what changed and an Update now button.
- Multiplayer checks that host and players run the same version before anyone joins, and explains what to do when they don't.
- When the host leaves or can't be reached, players go back to the Join screen with the reason.
- New game icon.
