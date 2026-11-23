#!/bin/sh
# Builds pinned Genesis Plus GX plus patches/genesis_plus_gx into vendor/cores-arcs. Needs
# Docker, Git and plastron's built ARC-S toolchain/image/volume.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
COMMIT=b7e79b3
WANT=db024c2b09f4aad67b107e2a8e80e11a0585f68c85b362b4728b362810e2a460
TMP=$(mktemp -d)
git clone -q https://github.com/libretro/Genesis-Plus-GX "$TMP/core"
git -C "$TMP/core" checkout -q "$COMMIT"
for p in "$ROOT"/patches/genesis_plus_gx/*.patch; do
	git -C "$TMP/core" apply "$p"
done
docker run --rm -u "$(id -u):$(id -g)" -v plastron-work:/work:ro -v "$TMP/core":/src \
	plastron-builder sh -c 'cd /src && P=/work/output-arcs/host/bin/aarch64-buildroot-linux-gnu &&
		make -j"$(nproc)" -f Makefile.libretro platform=unix CC=$P-gcc CXX=$P-g++ AR=$P-ar > /dev/null 2>&1'
GOT=$(sha256sum "$TMP/core/genesis_plus_gx_libretro.so" | cut -d' ' -f1)
[ "$GOT" = "$WANT" ] || echo "build-genesis_plus_gx: sha256 $GOT, was $WANT (a new toolchain changes it)" >&2
mkdir -p "$ROOT/vendor/cores-arcs"
cp "$TMP/core/genesis_plus_gx_libretro.so" "$ROOT/vendor/cores-arcs/"
echo "$GOT  vendor/cores-arcs/genesis_plus_gx_libretro.so"
