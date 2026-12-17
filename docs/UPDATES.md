# Maintaining MicroRPG updates

## Startup and installation

1. Godot starts the Boot autoload before loading the main scene. Boot verifies the active ZIP against the digest recorded in user data and mounts it over the bundled resources. Development runs load scripts from the checkout.
2. The exported client fetches `update/manifest.json` from both main branches and selects the newest valid version. The manifest names the code pack, its SHA-256 digest, the minimum executable build and the platform assets for a full build update.
3. When the installed build meets the minimum, **Update now** downloads the script pack, checks its digest and records the installed version. Download failures leave the menu available for retry. A known pending version survives a restart without connectivity.
4. If the executable is too old, the updater selects the matching release asset. Native Linux packages use the system package manager and may request elevation. Portable installations need write access to their installation folder.
5. The client restarts. Boot falls back to the bundled code if the pack is damaged or repeatedly fails to start. The update menu remains responsible for enforcing the required version.

## Publish a code update

Use Godot 4.7.2 stable with matching templates. Work on main with GitHub configured as origin and GitLab as gitlab. Inspect the working tree before publishing because the script stages it for commit.

```sh
tools/publish-update.sh 4.1.2 "Describe the change"
```

The publisher runs the project checks, exports a versioned ZIP under update/, updates the manifest and changelog, and pushes main to both forges. A native build and release tag are unnecessary for routine script and game-resource changes. Each mirror must serve the ZIP and manifest from the same commit.

## Music and sounds

All audio lives in `update/audio-<N>.zip`, outside the script pack. `game_audio.gd` downloads it once from either forge, checks it against `PACK_SHA` and keeps it in user data, so code updates stay small. Source runs read it from the checkout. To change the audio, edit `tools/build_audio.py`, run it with the next number, set `PACK_N` and `PACK_SHA` in `game_audio.gd`, delete the old ZIP and list every new work in [AUDIO_CREDITS.md](../AUDIO_CREDITS.md). `tests/audio_live.gd` plays the game without speakers and checks the themes and effects.

## Publish a new executable

Use a Linux packaging environment with the matching Godot export templates, Python, Podman, makepkg, dpkg-deb, rpmbuild, rsvg-convert and authenticated gh and glab clients. The release script packages both platforms from Linux. Use a new build number when changing the engine, boot.gd, project.godot or export presets.

```sh
tools/release.sh build 4.2.0 "Describe the executable change" --new-build
(cd dist && sha256sum -c SHA256SUMS)
tools/release.sh publish
```

## Verify before publishing

Use a disposable headless environment with its own home, data directories, D-Bus session and loopback network. From a writable copy of the checkout, run the following commands with the matching export templates available inside the environment.

```sh
bash -c 'source tools/common.sh && run_tests'
bash tests/update_e2e.sh
python3 tools/manifest.py check
```

After `tools/release.sh build`, `tests/distros.sh` runs the Linux files of `dist/` in podman on 16 distributions, from Debian 10 and AlmaLinux 8 (glibc 2.28, the oldest Godot 4.7 supports) to the newest: the zip, the native package and the AppImage start, play the quick benchmark (`-- --bench --bench-quick --bench-quit`) in Xvfb with Mesa's software OpenGL and check for updates over HTTPS. `tests/launcher.sh` (part of `run_tests`) checks the Linux launcher's fallback to software OpenGL. The Linux executable comes from the SSE2 template of `tools/build-linux-template.sh`; `release.sh` refuses one with SSE4 instructions.

The end-to-end suite starts its own HTTP fixture, exports a real client, installs a code pack and restarts it. It also exercises offline checks, damaged downloads, failed startups and a portable executable replacement. Exported executables support `--headless -- --version` and `--headless -- --check-update`. The check returns 0 when current, 10 when an update is pending, 2 when offline with no known requirement, and 1 on update failure.
