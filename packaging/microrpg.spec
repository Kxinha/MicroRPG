# Built by tools/release.sh from the already exported game (no compiler here).
Name:           microrpg
Version:        %{mrpg_version}
Release:        1
Summary:        Endless procedural dungeon action RPG with co-op for up to 6 players
License:        GPL-3.0-or-later
URL:            https://github.com/Kxinha/MicroRPG
BuildArch:      x86_64
AutoReqProv:    no
# Godot loads these at run time; soname requires work on Fedora and openSUSE alike.
Requires:       libc.so.6()(64bit)
Requires:       libGL.so.1()(64bit)
Requires:       libX11.so.6()(64bit)
Requires:       libXcursor.so.1()(64bit)
Requires:       libXinerama.so.1()(64bit)
Requires:       libXext.so.6()(64bit)
Requires:       libXrandr.so.2()(64bit)
Requires:       libXrender.so.1()(64bit)
Requires:       libXi.so.6()(64bit)
Requires:       libfontconfig.so.1()(64bit)

# The game data is appended to the executable: no stripping, no debuginfo.
%global debug_package %{nil}
%global __os_install_post %{nil}
%global __strip /bin/true

%description
MicroRPG is a small real time dungeon crawler made in Godot. Every floor is
generated, the dungeon never ends and it gets harder the deeper you go. Play
alone or host a co-op run for up to six players. The game updates itself from
GitHub or GitLab.

%install
cp -a %{_sourcedir}/root/. %{buildroot}/

%files
%license /usr/share/licenses/microrpg/LICENSE
/usr/bin/microrpg
/usr/lib/microrpg
/usr/share/applications/io.github.kxinha.MicroRPG.desktop
/usr/share/icons/hicolor/scalable/apps/io.github.kxinha.MicroRPG.svg
/usr/share/icons/hicolor/256x256/apps/io.github.kxinha.MicroRPG.png
/usr/share/metainfo/io.github.kxinha.MicroRPG.metainfo.xml
