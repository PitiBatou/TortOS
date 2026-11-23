#!/bin/sh
# Builds pinned PCSX ReARMed plus patches/pcsx_rearmed into vendor/cores-arcs.
# platform=unix on aarch64 is the buildbot's choice too: the ari64 dynarec and
# the NEON GPU. Needs Docker, Git and plastron's built ARC-S
# toolchain/image/volume.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
COMMIT=7b0e8f8
WANT=09fdb82dcf633a67618e79cbab6f8734ca94ea9ad32a9f5eedf72a282273d286
TMP=$(mktemp -d)
git clone -q https://github.com/libretro/pcsx_rearmed "$TMP/core"
git -C "$TMP/core" checkout -q "$COMMIT"
git -C "$TMP/core" submodule -q update --init --recursive
for p in "$ROOT"/patches/pcsx_rearmed/*.patch; do
	git -C "$TMP/core" apply "$p"
done
docker run --rm -u "$(id -u):$(id -g)" -v plastron-work:/work:ro -v "$TMP/core":/src \
	plastron-builder sh -c 'cd /src && P=/work/output-arcs/host/bin/aarch64-buildroot-linux-gnu &&
		make -j"$(nproc)" -f Makefile.libretro platform=unix CC=$P-gcc CXX=$P-g++ AR=$P-ar > /dev/null 2>&1'
GOT=$(sha256sum "$TMP/core/pcsx_rearmed_libretro.so" | cut -d' ' -f1)
[ "$GOT" = "$WANT" ] || echo "build-pcsx_rearmed: sha256 $GOT, was $WANT (a new toolchain changes it)" >&2
mkdir -p "$ROOT/vendor/cores-arcs"
cp "$TMP/core/pcsx_rearmed_libretro.so" "$ROOT/vendor/cores-arcs/"
echo "$GOT  vendor/cores-arcs/pcsx_rearmed_libretro.so"
