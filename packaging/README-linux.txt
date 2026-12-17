MicroRPG for Linux (portable copy)
https://github.com/Kxinha/MicroRPG

Run ./MicroRPG.sh from this folder (./MicroRPG.x86_64 works too). Keep the
folder somewhere you own, because updates replace MicroRPG.x86_64. Packages
(pacman, deb, rpm) and the AppImage are on the releases page and the one line
installer picks the right one for you:

  curl -fsSL https://raw.githubusercontent.com/Kxinha/MicroRPG/main/install.sh | bash

It runs on any 64 bit PC (old processors without SSE4.2 too) with a distro
from 2019 or newer (glibc 2.28). On a video card without OpenGL 3.3 (from
before about 2010) MicroRPG.sh starts the game again with software OpenGL;
MICRORPG_SOFTWARE_GL=1 ./MicroRPG.sh forces it.

The first start downloads the music and sounds once (about 58 MB). When an
update is out, the menu says so and "Update now" installs it.
Multiplayer: LAN, ZeroTier or Radmin VPN, port 7777 UDP, up to 6 players.
On a weak PC the game turns low graphics on by itself; F11 or Alt+Enter
switches full screen. ./MicroRPG.x86_64 -- --bench measures your PC.
Saves live in ~/.local/share/godot/app_userdata/MicroRPG
