#!/bin/sh
# Builds pinned armSNES (v1.1) into vendor/cores-arcs, or into $OUT. CMake and
# its toolchain file are plastron's Buildroot host's. The release flags are
# -O3, as in the core's own release build. Needs Docker, Git and
# plastron's built ARC-S toolchain/image/volume.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${OUT:-$ROOT/vendor/cores-arcs}
COMMIT=eae880e
WANT=61c00d1675b099637568d0a2ba642996a06e3edf27fe097bdf23796bff5f2da2
TMP=$(mktemp -d)
git clone -q https://github.com/MagnominusGit/armSNES "$TMP/core"
git -C "$TMP/core" checkout -q "$COMMIT"
docker run --rm -u "$(id -u):$(id -g)" -v plastron-work:/work:ro -v "$TMP/core":/src \
	plastron-builder sh -c 'H=/work/output-arcs/host &&
		$H/bin/cmake -S /src -B /src/build -DCMAKE_TOOLCHAIN_FILE=$H/share/buildroot/toolchainfile.cmake \
			-DCMAKE_BUILD_TYPE=Release "-DCMAKE_C_FLAGS_RELEASE=-O3 -DNDEBUG" \
			"-DCMAKE_CXX_FLAGS_RELEASE=-O3 -DNDEBUG" > /src/build.log 2>&1 &&
		$H/bin/cmake --build /src/build -j"$(nproc)" --target armsnes_libretro >> /src/build.log 2>&1 ||
		{ tail -n 20 /src/build.log; exit 1; }'
GOT=$(sha256sum "$TMP/core/build/armsnes_libretro.so" | cut -d' ' -f1)
[ "$GOT" = "$WANT" ] || echo "build-armsnes: sha256 $GOT, was $WANT (a new toolchain changes it)" >&2
mkdir -p "$OUT"
cp "$TMP/core/build/armsnes_libretro.so" "$OUT/"
echo "$GOT  $OUT/armsnes_libretro.so"
