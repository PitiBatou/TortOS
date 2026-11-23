#!/bin/sh
# Builds pinned Nestopia plus patches/nestopia into vendor/cores-arcs. Needs
# Docker, Git and plastron's built ARC-S toolchain/image/volume.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
COMMIT=f1e02d1
WANT=1aca26d544248a27b2e524eccdf480e97a5e4a800a1ed5e9a3e9878f7b17c59b
TMP=$(mktemp -d)
git clone -q https://github.com/libretro/nestopia "$TMP/core"
git -C "$TMP/core" checkout -q "$COMMIT"
for p in "$ROOT"/patches/nestopia/*.patch; do
	git -C "$TMP/core" apply "$p"
done
docker run --rm -u "$(id -u):$(id -g)" -v plastron-work:/work:ro -v "$TMP/core":/src \
	plastron-builder sh -c 'cd /src/libretro && P=/work/output-arcs/host/bin/aarch64-buildroot-linux-gnu &&
		make -j"$(nproc)" platform=unix CC=$P-gcc CXX=$P-g++ AR=$P-ar > /dev/null 2>&1'
GOT=$(sha256sum "$TMP/core/libretro/nestopia_libretro.so" | cut -d' ' -f1)
[ "$GOT" = "$WANT" ] || echo "build-nestopia: sha256 $GOT, was $WANT (a new toolchain changes it)" >&2
mkdir -p "$ROOT/vendor/cores-arcs"
cp "$TMP/core/libretro/nestopia_libretro.so" "$ROOT/vendor/cores-arcs/"
echo "$GOT  vendor/cores-arcs/nestopia_libretro.so"
