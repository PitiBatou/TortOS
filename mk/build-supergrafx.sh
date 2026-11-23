#!/bin/sh
# Builds pinned Beetle SuperGrafx plus patches/mednafen_supergrafx into
# vendor/cores-arcs. Needs Docker, Git and plastron's built ARC-S
# toolchain/image/volume.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
COMMIT=9c11dcd213
WANT=2c980415ccf66ba47526a1be5c9b6ba19786f1753532f2ecdc49198ecf0ca179
TMP=$(mktemp -d)
git clone -q https://github.com/libretro/beetle-supergrafx-libretro "$TMP/core"
git -C "$TMP/core" checkout -q "$COMMIT"
for p in "$ROOT"/patches/mednafen_supergrafx/*.patch; do
	git -C "$TMP/core" apply "$p"
done
docker run --rm -u "$(id -u):$(id -g)" -v plastron-work:/work:ro -v "$TMP/core":/src \
	plastron-builder sh -c 'cd /src && P=/work/output-arcs/host/bin/aarch64-buildroot-linux-gnu &&
		make -j"$(nproc)" platform=unix CC=$P-gcc CXX=$P-g++ AR=$P-ar > /dev/null 2>&1'
GOT=$(sha256sum "$TMP/core/mednafen_supergrafx_libretro.so" | cut -d' ' -f1)
[ "$GOT" = "$WANT" ] || echo "build-supergrafx: sha256 $GOT, was $WANT (a new toolchain changes it)" >&2
mkdir -p "$ROOT/vendor/cores-arcs"
cp "$TMP/core/mednafen_supergrafx_libretro.so" "$ROOT/vendor/cores-arcs/"
echo "$GOT  vendor/cores-arcs/mednafen_supergrafx_libretro.so"
