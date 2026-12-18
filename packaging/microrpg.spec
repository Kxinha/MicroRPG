Name:           microrpg
Version:        %{mrpg_version}
Release:        1
Summary:        Endless procedural dungeon action RPG with co-op for up to 6 players
License:        GPL-3.0-or-later
URL:            https://github.com/Kxinha/MicroRPG
BuildArch:      x86_64
AutoReqProv:    no
Requires:       libc.so.6()(64bit)
Requires:       libGL.so.1()(64bit)
Requires:       libX11.so.6()(64bit)
Requires:       libXcursor.so.1()(64bit)
Requires:       libXinerama.so.1()(64bit)
Requires:       libXext.so.6()(64bit)
Requires:       libXrandr.so.2()(64bit)
Requires:       libXrender.so.1()(64bit)
Requires:       libXi.so.6()(64bit)
Recommends:     curl

%global debug_package %{nil}
%global __os_install_post %{nil}
%global __strip /bin/true

%description
MicroRPG 7.0 is a lightweight real-time dungeon crawler written in C++20 and
Raylib 6.2 (OpenGL 2.1). Every floor is procedurally generated, the dungeon
never ends, and it gets harder the deeper you go. Play solo or host a LAN
co-op run for up to six players.

%install
cp -a %{_sourcedir}/root/. %{buildroot}/

%files
%license /usr/share/licenses/microrpg/LICENSE
/usr/share/doc/microrpg/AUDIO_CREDITS.md
/usr/bin/microrpg
/usr/lib/microrpg
/usr/share/applications/io.github.kxinha.MicroRPG.desktop
/usr/share/icons/hicolor/scalable/apps/io.github.kxinha.MicroRPG.svg
/usr/share/icons/hicolor/256x256/apps/io.github.kxinha.MicroRPG.png
/usr/share/metainfo/io.github.kxinha.MicroRPG.metainfo.xml
