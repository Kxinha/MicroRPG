#!/usr/bin/env bash
# Builds the Linux x86_64 export template that tools/release.sh uses: Godot 4.7.2
# exactly like the official one (godot-build-scripts 4.7: Fedora 43, scons 4.10.1,
# Godot's buildroot SDK godot-2023.08.x-4 = glibc 2.28, accesskit-c 0.22.3,
# production=yes) with ONE change: no SSE4.2. The official x86_64 template is
# compiled with -msse4.2 -mpopcnt, so on CPUs without SSE4.2 (Core 2 Duo, Pentium
# Dual-Core, Athlon II, Phenom II, AMD E-350/C-60, Atom) it dies at start with
# "Illegal instruction". This one keeps the plain x86-64 baseline (SSE2), runs the
# same speed in tests/bench (bench.gd) and needs the same glibc 2.28.
#
#   tools/build-linux-template.sh WORKDIR     (about 10 min with 10 threads, 20 GB RAM peak)
#
# Result: WORKDIR/out/linux_release.x86_64 (+ SHA256SUMS). Put it where release.sh
# looks for it ($LINUX_TEMPLATE, default below) or point LINUX_TEMPLATE at it.
set -euo pipefail
WORK="$(realpath -m "${1:?usage: tools/build-linux-template.sh WORKDIR}")"
TAG=4.7.2-stable
COMMIT=ed1daf0bf001b61586d9930840f2f1394092c079
SDK_URL=https://github.com/godotengine/buildroot/releases/download/godot-2023.08.x-4/x86_64-godot-linux-gnu_sdk-buildroot.tar.bz2
SDK_SIZE=123315531 # GitHub publishes no digest for this old asset: size + bzip2 -t
AK_URL=https://github.com/godotengine/godot-accesskit-c-static/releases/download/0.22.3/accesskit-c-0.22.3.zip
AK_SHA=41b30b1382d03b225b6f7e8721269a32557a68065804f3797bdffc34a3273498
mkdir -p "$WORK/dl"
cd "$WORK"
[ -s dl/sdk.tar.bz2 ] || curl -fL -o dl/sdk.tar.bz2 "$SDK_URL"
[ "$(stat -c %s dl/sdk.tar.bz2)" = "$SDK_SIZE" ] && bzip2 -t dl/sdk.tar.bz2 || { echo "SDK download damaged"; exit 1; }
[ -s dl/accesskit.zip ] || curl -fL -o dl/accesskit.zip "$AK_URL"
echo "$AK_SHA  dl/accesskit.zip" | sha256sum -c --quiet
[ -d src/.git ] || git clone -q --depth 1 --branch "$TAG" https://github.com/godotengine/godot.git src
[ "$(git -C src rev-parse HEAD)" = "$COMMIT" ] || { echo "src is not $TAG ($COMMIT)"; exit 1; }
git -C src checkout -q -- . # a clean tree, then the one change
python3 - "$WORK/src" <<'PY'
import sys
root = sys.argv[1] + "/"
p = root + "SConstruct"; s = open(p).read()
old = '        env.Append(CCFLAGS=["-msse4.2", "-mpopcnt"])'
assert old in s; open(p, "w").write(s.replace(old, '        pass  # MicroRPG: plain x86-64 (SSE2), CPUs without SSE4.2 run it', 1))
p = root + "platform/linuxbsd/godot_linuxbsd.cpp"; s = open(p).read()
i = s.index("#if defined(__x86_64) || defined(__x86_64__)\n\tint cpuinfo[4];"); j = s.index("#endif", i) + 6
open(p, "w").write(s[:i] + "// MicroRPG: no SSE4.2 check, this build only needs SSE2." + s[j:])
PY
rm -rf sdk accesskit && mkdir -p accesskit
tar xf dl/sdk.tar.bz2 && mv x86_64-godot-linux-gnu_sdk-buildroot sdk
(cd accesskit && unzip -q ../dl/accesskit.zip && mv accesskit-c-* accesskit-c)
podman run --rm --cpus="${JOBS:-10}" --memory=20g --memory-swap=20g -v "$WORK:/b" docker.io/library/fedora:43 bash -c "
set -e
dnf -y -q install --setopt=install_weak_deps=False bzip2 findutils python3-pip wayland-devel which file patch pkgconfig make >/dev/null
pip install -q --root-user-action=ignore scons==4.10.1
cd /b/sdk && ./relocate-sdk.sh >/dev/null
ln -sf x86_64-godot-linux-gnu-objcopy bin/objcopy; ln -sf x86_64-godot-linux-gnu-strip bin/strip
export PATH=/b/sdk/bin:\$PATH
cd /b/src && nice -n 19 scons -j${JOBS:-10} warnings=no progress=no platform=linuxbsd arch=x86_64 production=yes accesskit_sdk_path=/b/accesskit/accesskit-c target=template_release"
mkdir -p out && cp src/bin/godot.linuxbsd.template_release.x86_64 out/linux_release.x86_64
n="$(objdump -d --no-show-raw-insn out/linux_release.x86_64 | awk '{print $2}' | grep -cE '^(popcnt|pcmpestri|pcmpistri|crc32[bwlq]?|pminsd|pmaxsd|pmulld|ptest|pblendvb|pextrd|pinsrd|roundss|roundsd|insertps|extractps)$' || true)"
[ "$n" = 0 ] || { echo "the template still has $n SSE4 instructions"; exit 1; }
(cd out && sha256sum linux_release.x86_64 > SHA256SUMS && cat SHA256SUMS)
