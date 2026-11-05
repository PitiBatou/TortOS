#!/bin/sh
# Build the Beetle SuperGrafx core the RG ARC-S ships: libretro's tree at the
# commit below, plus patches/mednafen_supergrafx, with plastron's toolchain, into
# vendor/cores-arcs. The patch is why it isn't the buildbot's (see its header).
#
# Needs: docker, git, and plastron's builder image and its work volume with the
# arcs toolchain built (make arcs in plastron).
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
COMMIT=9c11dcd213
WANT=a92166fb6e1506fa2a36c4f38abd8c949324df0267b0c5735776bd657fb8379e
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
