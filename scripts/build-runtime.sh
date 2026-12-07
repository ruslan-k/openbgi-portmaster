#!/bin/bash
# Build the OpenBGI Runtime for PortMaster (aarch64) and pack it.
#
#   scripts/build-runtime.sh [version]
#
# Output in dist/:
#   openbgi_<version>.squashfs   the runtime PortMaster installs into libs/
#   openbgi_<version>.squashfs.sha256
#   runtimes/openbgi_<version>/   the folder PortMaster sources from launchers
#   openbgi_<version>_runtimes.tar.gz   that folder, as a release asset
#   SHA256SUMS
#
# The build runs in a container so the result does not depend on the host:
#   - Image is pinned (debian:12 = glibc 2.36, the oldest common PortMaster
#     baseline); the check below refuses a binary that needs a newer glibc.
#   - Movies are off (MOVIES=none): the bundled ffmpeg would add tens of MB
#     for a feature these games rarely need, and PortMaster devices carry
#     their own decoders.
#
# The engine is built from engine/openbgi — the handheld fork of upstream
# OpenBGI; see engine-port/README.md for its provenance.
set -euo pipefail

version="${1:-1.0.0}"
root="$(cd "$(dirname "$0")/.." && pwd)"
image="${OPENBGI_BUILD_IMAGE:-debian:12}"
engine="$root/engine/openbgi"
dist="$root/dist"
stage="$root/build/runtime"

[ -d "$engine" ] || { echo "no engine tree at $engine" >&2; exit 1; }

cd "$root"

echo "== building openbgi $version (aarch64, $image)"
podman run --rm --arch arm64 \
  -v "$root:/src:Z" -w /src/engine/openbgi "$image" bash -ec '
    apt-get update -qq
    DEBIAN_FRONTEND=noninteractive apt-get install -y -qq \
      gcc make python3 pkg-config file binutils squashfs-tools \
      libx11-dev libxext-dev libfreetype-dev libasound2-dev \
      libfontconfig1-dev libvorbis-dev >/dev/null
    make -j"$(nproc)"
  '

bin="$engine/bin/bgi"
[ -f "$bin" ] || { echo "no binary at $bin" >&2; exit 1; }

echo "== checking the binary"
file "$bin" | grep -q 'ARM aarch64' || { echo "not an aarch64 binary" >&2; exit 1; }
max_glibc="$(objdump -T "$bin" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)"
echo "   needs at most $max_glibc"
newer="$(printf '%s\n%s\n' "$max_glibc" GLIBC_2.36 | sort -V | tail -1)"
[ "$newer" = GLIBC_2.36 ] || { echo "binary needs $max_glibc > GLIBC_2.36" >&2; exit 1; }
if strings -a "$bin" | grep -q "$root"; then
  echo "binary carries a build path from $root" >&2; exit 1
fi

echo "== staging"
rm -rf "$stage" "$dist"
mkdir -p "$stage" "$dist"
install -m 0755 "$bin" "$stage/openbgi"
install -m 0644 "$engine/LICENSE" "$stage/LICENSE"
install -m 0644 "$root/NOTICES" "$stage/NOTICES"
mkdir -p "$stage/fonts"
cp -f "$root"/fonts/*.ttf "$stage/fonts/" 2>/dev/null || true
cp -f "$root"/fonts/*.txt "$stage/fonts/" 2>/dev/null || true
install -m 0644 "$root/portmaster/launcher-template.sh" "$stage/launcher-template.sh"
install -m 0644 "$root/portmaster/openbgi.gptk" "$stage/openbgi.gptk"
install -m 0644 "$root/portmaster/game.env.example" "$stage/game.env.example"
install -m 0644 "$root/portmaster/README.md" "$stage/README.md"
mkdir -p "$stage/example-game"
cp -f "$root/portmaster/example-game/"* "$stage/example-game/"

echo "== staging the PortMaster runtime folder"
rt="$dist/runtimes/openbgi_${version}"
mkdir -p "$rt/libs.aarch64"
install -m 0755 "$bin" "$rt/openbgi.aarch64"
sed "s/@VERSION@/${version}/g" "$root/portmaster/openbgi.txt" > "$rt/openbgi.txt"
chmod 0644 "$rt/openbgi.txt"
cat > "$rt/libs.aarch64/README" <<'EOF'
Shared libraries this runtime needs but the device may not have go here.
The engine links against the host's libX11, libfreetype, libfontconfig,
libasound and libvorbisfile; a device that ships all of them needs nothing
in this directory.
EOF

echo "== packing squashfs"
mksquashfs "$stage" "$dist/openbgi_${version}.squashfs" \
  -noappend -comp zstd -b 262144 -no-progress >/dev/null
( cd "$dist" && sha256sum "openbgi_${version}.squashfs" > "openbgi_${version}.squashfs.sha256" )
tar -czf "$dist/openbgi_${version}_runtimes.tar.gz" -C "$dist/runtimes" "openbgi_${version}"
# only the files that ship as release assets: the folder is inside the tarball
( cd "$dist" && sha256sum ./*.squashfs ./*_runtimes.tar.gz > SHA256SUMS )

echo "== done"
ls -l "$dist"
cat "$dist/SHA256SUMS"
