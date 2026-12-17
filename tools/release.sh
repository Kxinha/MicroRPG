#!/usr/bin/env bash
# FULL RELEASE: new executables for Linux and Windows, packages, GitHub and
# GitLab releases. Only needed for new players' downloads or when the
# executable itself must change; day to day work uses tools/publish-update.sh.
#
#   tools/release.sh build 4.2.0 "note" ["note" ...] [--new-build] [--no-tests]
#       sets the version in boot.gd, runs the tests, exports, builds dist/:
#         MicroRPG-V-x86_64.AppImage           any distro
#         microrpg-V-1-x86_64.pkg.tar.zst      Arch, Manjaro, EndeavourOS, CachyOS
#         microrpg_V-1_amd64.deb               Debian, Ubuntu, Mint, Pop!_OS
#         microrpg-V-1.x86_64.rpm              Fedora, openSUSE, Nobara
#         MicroRPG-V-windows-x86_64.zip        Windows 10 and 11 (CPU with SSE4.2)
#         MicroRPG-V-windows-x86_32.zip        older CPUs and 32 bit Windows 10
#         MicroRPG-V-linux-x86_64.zip          portable Linux copy
#         SHA256SUMS
#       and writes the code pack + update/manifest.json for the same version.
#       --new-build bumps BUILD and min_build: every older executable must then
#       install this release (needed when boot.gd, project.godot,
#       export_presets.cfg or the Godot version changed; the script tells you).
#
#   tools/release.sh publish
#       commits, tags vV, pushes the tag, creates the GitHub and GitLab
#       releases with every dist/ file, pushes main (that is when players see
#       it) and checks the downloads against SHA256SUMS.
source "$(dirname "$0")/common.sh"

APP_ID="io.github.kxinha.MicroRPG"
DIST="$ROOT/dist"
WORK="$ROOT/build/pkg"
CACHE="${XDG_CACHE_HOME:-$HOME/.cache}/microrpg-build"
GITHUB_REPO="Kxinha/MicroRPG"
GITLAB_REPO="kxinha/MicroRPG"
# AppImage type2 runtime (github.com/AppImage/type2-runtime, "continuous").
RUNTIME_URL="https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-x86_64"
RUNTIME_SHA="${RUNTIME_SHA:-}"
PODMAN_IMAGE="docker.io/library/debian:13"
# The Linux executable uses the template from tools/build-linux-template.sh: the official
# Godot one minus SSE4.2, so it starts on every x86-64 CPU (Core 2, Athlon II, Atom...).
LINUX_TEMPLATE="${LINUX_TEMPLATE:-$HOME/.local/share/godot/export_templates/$ENGINE_WANTED/linux_release_sse2.x86_64}"
SSE4_OPS='^(popcnt|pcmpestri|pcmpistri|crc32[bwlq]?|pminsd|pmaxsd|pmulld|ptest|pblendvb|pextrd|pinsrd|roundss|roundsd|insertps|extractps)$'

# Godot reads export templates from XDG_DATA_HOME: a throwaway folder holds the official
# ones with the SSE2 Linux template in place of linux_release.x86_64.
template_home() {
    local off="$HOME/.local/share/godot/export_templates/$ENGINE_WANTED" d="$WORK/templates"
    [ -s "$LINUX_TEMPLATE" ] || die "Linux template missing ($LINUX_TEMPLATE): build it with tools/build-linux-template.sh"
    rm -rf "$d"; mkdir -p "$d/godot/export_templates/$ENGINE_WANTED"
    for f in "$off"/*; do ln -s "$(readlink -f "$f")" "$d/godot/export_templates/$ENGINE_WANTED/$(basename "$f")"; done
    ln -sfn "$(readlink -f "$LINUX_TEMPLATE")" "$d/godot/export_templates/$ENGINE_WANTED/linux_release.x86_64"
    printf '%s\n' "$d"
}

stage_tree() { # stage_tree DIR KIND: the installed file tree of the Linux packages
    local d="$1" kind="$2"
    rm -rf "$d"
    install -Dm755 build/linux/MicroRPG.x86_64 "$d/usr/lib/microrpg/MicroRPG.x86_64"
    # Tells the in-game updater which package manager installs the next build.
    printf '%s\n' "$kind" > "$d/usr/lib/microrpg/install-kind"
    chmod 644 "$d/usr/lib/microrpg/install-kind"
    # The launcher starts the game again with software OpenGL on GPUs without OpenGL 3.3 / ES 3.0.
    install -Dm755 packaging/microrpg-launcher.sh "$d/usr/bin/microrpg"
    install -Dm644 "packaging/$APP_ID.desktop" "$d/usr/share/applications/$APP_ID.desktop"
    install -Dm644 icon.svg "$d/usr/share/icons/hicolor/scalable/apps/$APP_ID.svg"
    install -Dm644 "$WORK/icon-256.png" "$d/usr/share/icons/hicolor/256x256/apps/$APP_ID.png"
    install -Dm644 "packaging/$APP_ID.metainfo.xml" "$d/usr/share/metainfo/$APP_ID.metainfo.xml"
    install -Dm644 LICENSE "$d/usr/share/licenses/microrpg/LICENSE"
}

get_runtime() {
    mkdir -p "$CACHE"
    local rt="$CACHE/runtime-x86_64"
    if [ ! -s "$rt" ]; then
        msg "downloading the AppImage runtime" >&2
        curl -fsSL -o "$rt.part" "$RUNTIME_URL"
        mv "$rt.part" "$rt"
    fi
    # GitHub publishes a sha256 digest for every release asset: compare with it.
    local want="$RUNTIME_SHA"
    if [ -z "$want" ]; then
        want="$(gh api repos/AppImage/type2-runtime/releases/tags/continuous \
            --jq '.assets[] | select(.name=="runtime-x86_64") | .digest' | sed 's/^sha256://')"
    fi
    if ! echo "$want  $rt" | sha256sum -c --quiet - 2>/dev/null; then
        rm -f "$rt"
        die "AppImage runtime checksum differs from GitHub's digest (run again to download it fresh)"
    fi
    printf '%s\n' "$rt"
}

cmd_build() {
    local version="" new_build=0 tests=1 notes=()
    for a in "$@"; do
        case "$a" in
            --new-build) new_build=1 ;;
            --no-tests) tests=0 ;;
            *) if [ -z "$version" ]; then version="${a#v}"; else notes+=("$a"); fi ;;
        esac
    done
    [[ "$version" =~ ^[0-9]+(\.[0-9]+)*$ ]] || die "usage: tools/release.sh build VERSION \"note\" ... [--new-build]"
    [ "${#notes[@]}" -ge 1 ] || die "give at least one release note"
    check_engine

    local last build min_build
    last="$(manifest_get release.version)"
    build="$(build_number)"
    min_build="$(manifest_get min_build)"; min_build="${min_build:-1}"
    if [ -n "$last" ]; then
        version_gt "$version" "$(manifest_get version)" || die "$version is not newer than the published $(manifest_get version)"
        local changed engine
        changed="$(frozen_changes "v$last")"
        engine="$(manifest_get release.engine)"
        if [ "$new_build" = 0 ] && { [ -n "$changed" ] || [ "$engine" != "$ENGINE_WANTED" ]; }; then
            die "changed since v$last: $(echo $changed) ${engine:+(engine $engine -> $ENGINE_WANTED)}; run again with --new-build"
        fi
        if [ "$new_build" = 1 ]; then build=$((build + 1)); min_build="$build"; fi
    fi
    sed -i "s/^const BASE_VERSION := \".*\"$/const BASE_VERSION := \"$version\"/; s/^const BUILD := [0-9]*$/const BUILD := $build/" boot.gd
    [ "$(base_version)" = "$version" ] && [ "$(build_number)" = "$build" ] || die "could not set the version in boot.gd"
    msg "MicroRPG $version, build $build (min_build $min_build)"

    [ "$tests" = 1 ] && run_tests

    msg "exporting Linux and Windows (64 and 32 bit)"
    rm -rf build/linux build/windows build/windows32 "$DIST" "$WORK"
    mkdir -p build/linux build/windows build/windows32 "$DIST" "$WORK"
    local th; th="$(template_home)"
    XDG_DATA_HOME="$th" "$GODOT" --headless --path . --export-release Linux build/linux/MicroRPG.x86_64 >/dev/null 2>&1 || true
    XDG_DATA_HOME="$th" "$GODOT" --headless --path . --export-release Windows build/windows/MicroRPG.exe >/dev/null 2>&1 || true
    XDG_DATA_HOME="$th" "$GODOT" --headless --path . --export-release "Windows 32" build/windows32/MicroRPG.exe >/dev/null 2>&1 || true
    [ -s build/linux/MicroRPG.x86_64 ] && [ -s build/windows/MicroRPG.exe ] && [ -s build/windows32/MicroRPG.exe ] || die "export failed (are the $ENGINE_WANTED export templates installed?)"
    local sse4; sse4="$(objdump -d --no-show-raw-insn build/linux/MicroRPG.x86_64 | awk '{print $2}' | grep -cE "$SSE4_OPS" || true)"
    [ "$sse4" = 0 ] || die "build/linux/MicroRPG.x86_64 has $sse4 SSE4 instructions: it was not built on the SSE2 template"
    local got
    got="$(XDG_DATA_HOME="$WORK/data" build/linux/MicroRPG.x86_64 --headless -- --version 2>/dev/null | tail -n1)"
    [ "$got" = "MicroRPG $version (build $build)" ] || die "exported executable says: $got"
    rsvg-convert -w 256 -h 256 icon.svg -o "$WORK/icon-256.png"

    msg "zips"
    mkdir -p "$WORK/winzip" "$WORK/linzip"
    cp build/windows/MicroRPG.exe "$WORK/winzip/"
    sed 's/$/\r/' packaging/README-windows.txt > "$WORK/winzip/README.txt"
    sed 's/$/\r/' LICENSE > "$WORK/winzip/LICENSE.txt"
    cp build/linux/MicroRPG.x86_64 "$WORK/linzip/"
    install -m755 packaging/microrpg-launcher.sh "$WORK/linzip/MicroRPG.sh"
    cp packaging/README-linux.txt "$WORK/linzip/README.txt"
    cp LICENSE "$WORK/linzip/LICENSE"
    (cd "$WORK/winzip" && make_zip "$DIST/MicroRPG-$version-windows-x86_64.zip" MicroRPG.exe README.txt LICENSE.txt)
    cp build/windows32/MicroRPG.exe "$WORK/winzip/"
    (cd "$WORK/winzip" && make_zip "$DIST/MicroRPG-$version-windows-x86_32.zip" MicroRPG.exe README.txt LICENSE.txt)
    (cd "$WORK/linzip" && make_zip "$DIST/MicroRPG-$version-linux-x86_64.zip" MicroRPG.x86_64 MicroRPG.sh README.txt LICENSE)

    msg "deb"
    stage_tree "$WORK/deb" deb
    mkdir -p "$WORK/deb/DEBIAN"
    sed "s/@VERSION@/$version/; s/@SIZE@/$(du -sk "$WORK/deb/usr" | cut -f1)/" packaging/deb-control > "$WORK/deb/DEBIAN/control"
    dpkg-deb --root-owner-group -Zxz --build "$WORK/deb" "$DIST/microrpg_${version}-1_amd64.deb" >/dev/null

    msg "rpm"
    stage_tree "$WORK/rpmsrc/root" rpm
    rpmbuild -bb --quiet --define "_topdir $WORK/rpm" --define "_sourcedir $WORK/rpmsrc" \
        --define "mrpg_version $version" --define "_build_id_links none" packaging/microrpg.spec >/dev/null
    cp "$WORK/rpm/RPMS/x86_64/microrpg-$version-1.x86_64.rpm" "$DIST/"

    msg "pacman"
    mkdir -p "$WORK/arch"
    stage_tree "$WORK/arch/root" arch
    sed "s/@VERSION@/$version/" packaging/PKGBUILD > "$WORK/arch/PKGBUILD"
    (cd "$WORK/arch" && PKGDEST="$DIST" SRCDEST="$WORK/arch" BUILDDIR="$WORK/arch/b" PKGEXT=.pkg.tar.zst \
        PACKAGER="Kxinha <110578985+Kxinha@users.noreply.github.com>" makepkg -f --nodeps --noconfirm >/dev/null 2>&1) \
        || die "makepkg failed (run it in $WORK/arch to see why)"

    msg "AppImage"
    local rt ad="$WORK/AppDir"
    rt="$(get_runtime)"
    mkdir -p "$ad/usr/bin"
    cp build/linux/MicroRPG.x86_64 "$ad/usr/bin/"
    install -m755 packaging/microrpg-launcher.sh "$ad/AppRun"
    cp "packaging/$APP_ID.desktop" "$ad/$APP_ID.desktop"
    cp "$WORK/icon-256.png" "$ad/$APP_ID.png"
    cp "$WORK/icon-256.png" "$ad/.DirIcon"
    install -Dm644 "packaging/$APP_ID.metainfo.xml" "$ad/usr/share/metainfo/$APP_ID.appdata.xml"
    podman run --rm -v "$WORK:/w:Z" "$PODMAN_IMAGE" sh -c \
        'export DEBIAN_FRONTEND=noninteractive; apt-get update -qq >/dev/null && apt-get install -y -qq --no-install-recommends squashfs-tools >/dev/null &&
         mksquashfs /w/AppDir /w/AppDir.squashfs -root-owned -noappend -comp zstd -Xcompression-level 19 -quiet -no-progress >/dev/null' \
        || die "mksquashfs in podman failed"
    cat "$rt" "$WORK/AppDir.squashfs" > "$DIST/MicroRPG-$version-x86_64.AppImage"
    chmod 755 "$DIST/MicroRPG-$version-x86_64.AppImage"

    msg "code pack + manifest"
    local pack
    pack="$(export_pack "$version")"
    python3 tools/manifest.py pack "$version" "$pack" "${notes[@]}"
    python3 tools/manifest.py release "$version" "$build" "$min_build" "$DIST" "$ENGINE_WANTED"
    python3 tools/manifest.py check || die "manifest check failed"
    (cd "$DIST" && sha256sum -- * > SHA256SUMS)
    changelog_add "$version" "${notes[@]}"
    printf '%s\n' "${notes[@]}" > "$WORK/notes.txt"
    ls -la "$DIST"
    msg "dist/ is ready. Test it, then: tools/release.sh publish"
}

cmd_publish() {
    local version notes tag
    version="$(base_version)"; tag="v$version"
    [ -s "$DIST/SHA256SUMS" ] || die "run tools/release.sh build first"
    [ "$(manifest_get release.version)" = "$version" ] || die "dist/ and the manifest are not for $version"
    (cd "$DIST" && sha256sum -c --quiet SHA256SUMS) || die "dist/ changed after the build"
    [ "$(git branch --show-current)" = main ] || die "publish from the main branch"
    notes="$WORK/notes-$version.md"
    {
        echo "## MicroRPG $version"
        echo
        sed 's/^/- /' "$WORK/notes.txt"
        echo
        echo "### Install"
        echo
        echo "| You want | File |"
        echo "| --- | --- |"
        echo "| Any Linux, one line | \`curl -fsSL https://raw.githubusercontent.com/Kxinha/MicroRPG/main/install.sh \\| bash\` |"
        echo "| Windows 10 / 11 (PC from 2010 or newer) | \`MicroRPG-$version-windows-x86_64.zip\` (unzip, run MicroRPG.exe) |"
        echo "| Windows 10 on an older PC (Core 2 Duo, Pentium Dual-Core, Athlon II, Phenom II, AMD E-350, Atom) or 32 bit Windows | \`MicroRPG-$version-windows-x86_32.zip\` (unzip, run MicroRPG.exe) |"
        echo "| Arch, Manjaro, CachyOS | \`microrpg-$version-1-x86_64.pkg.tar.zst\` |"
        echo "| Debian, Ubuntu, Mint | \`microrpg_${version}-1_amd64.deb\` |"
        echo "| Fedora, openSUSE | \`microrpg-$version-1.x86_64.rpm\` |"
        echo "| Any distro, no install | \`MicroRPG-$version-x86_64.AppImage\` |"
        echo "| Portable Linux folder | \`MicroRPG-$version-linux-x86_64.zip\` (run MicroRPG.sh) |"
        echo
        echo "The Linux files run on any x86-64 processor and fall back to software OpenGL on video cards without OpenGL 3.3. Windows needs Windows 10 or 11 (Godot 4.7 does not run on Windows 7 or 8). Run \`MicroRPG -- --bench\` to measure your PC."
        echo
        echo "After this, the game updates itself from the main menu. Checksums: \`SHA256SUMS\`."
    } > "$notes"

    git add -A
    git diff --cached --quiet || git commit -q -m "MicroRPG $version: $(head -n1 "$WORK/notes.txt")" \
        -m "Release with new executables.$(commit_trailer)"
    git rev-parse -q --verify "refs/tags/$tag" >/dev/null || git tag -a "$tag" -m "MicroRPG $version"
    msg "pushing the tag (main is pushed last, after the releases exist)"
    git push -q origin "$tag"
    git push -q gitlab "$tag"

    msg "GitHub release"
    gh release view "$tag" -R "$GITHUB_REPO" >/dev/null 2>&1 || \
        gh release create "$tag" -R "$GITHUB_REPO" --verify-tag --title "MicroRPG $version" --notes-file "$notes" "$DIST"/*
    msg "GitLab release"
    glab release view "$tag" -R "$GITLAB_REPO" >/dev/null 2>&1 || \
        glab release create "$tag" -R "$GITLAB_REPO" --name "MicroRPG $version" --notes-file "$notes" --use-package-registry "$DIST"/*

    msg "pushing main to GitHub and GitLab"
    git push -q origin main
    git push -q gitlab main

    msg "checking the public downloads"
    local tmp
    tmp="$(mktemp -d)"
    for base in "https://github.com/$GITHUB_REPO/releases/download/$tag" \
                "https://gitlab.com/$GITLAB_REPO/-/releases/$tag/downloads"; do
        rm -f "$tmp"/*
        (cd "$tmp" && curl -fsSL -O "$base/SHA256SUMS" && while read -r _ f; do curl -fsSL -O "$base/$f"; done < SHA256SUMS \
            && sha256sum -c --quiet SHA256SUMS) && msg "  ok: $base" || warn "  FAILED: $base"
    done
    rm -rf "$tmp"
    msg "MicroRPG $version released"
}

case "${1:-}" in
    build) shift; cmd_build "$@" ;;
    publish) shift; cmd_publish "$@" ;;
    *) sed -n '2,29p' "$0"; exit 1 ;;
esac
