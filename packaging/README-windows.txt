MicroRPG for Windows 10 and 11
https://github.com/Kxinha/MicroRPG

1. Keep MicroRPG.exe in a folder you own (Desktop, Documents, Downloads...),
   because updates replace this file. Then open it.
   Windows SmartScreen may warn about an unknown app: click "More info" and
   "Run anyway".
2. The first start downloads the music and sounds once (about 58 MB).
3. When an update is out, the menu says so and "Update now" installs it.
   Small updates take a second, the game restarts by itself.
4. Multiplayer: everyone joins the same network (LAN, ZeroTier or Radmin VPN).
   The host picks "Host Game" (allow MicroRPG in the Windows Firewall when it
   asks), the others pick "Join Game" and type the host's IP. Port 7777 UDP.
   Up to 6 players, all on the same MicroRPG version.

Which download for which PC
  windows-x86_64.zip  Windows 10 or 11 on a PC from about 2010 or newer.
  windows-x86_32.zip  older processors (Core 2 Duo, Pentium Dual-Core,
                      Athlon II, Phenom II, AMD E-350, Atom) and 32 bit
                      Windows 10. If the 64 bit game says "A CPU with SSE4.2
                      instruction set support is required", take this one.
  Windows 7 and 8 can't run it: the Godot 4.7 engine needs Windows 10.
  No video driver or a very old video card works too (slower, through
  Direct3D 11 or Windows' software renderer).

Slow PC?
  On a weak PC the game turns low graphics on by itself. Options, Graphics
  LOW draws fewer pixels and holds 30 frames a second. F11 or Alt+Enter
  switches full screen. To measure your PC, open a command prompt in this
  folder and run:  MicroRPG.exe -- --bench
  The result is also saved in %APPDATA%\Godot\app_userdata\MicroRPG\bench.txt

Saves live in %APPDATA%\Godot\app_userdata\MicroRPG
