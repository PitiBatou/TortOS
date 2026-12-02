#!/bin/sh
# Builds pinned armGBA (v2.1.1) into vendor/cores-arcs, or into $OUT. CMake and
# its toolchain file are plastron's Buildroot host's. The release flags are
# -O3, as in the core's own release build. Needs Docker, Git and
# plastron's built ARC-S toolchain/image/volume.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${OUT:-$ROOT/vendor/cores-arcs}
COMMIT=a70182a
WANT=72d930468b639a1e965242b641352f8daef96e4a9f446005fa15191e41981925
TMP=$(mktemp -d)
git clone -q https://github.com/MagnominusGit/armGBA "$TMP/core"
git -C "$TMP/core" checkout -q "$COMMIT"
docker run --rm -u "$(id -u):$(id -g)" -v plastron-work:/work:ro -v "$TMP/core":/src \
	plastron-builder sh -c 'H=/work/output-arcs/host &&
		$H/bin/cmake -S /src -B /src/build -DCMAKE_TOOLCHAIN_FILE=$H/share/buildroot/toolchainfile.cmake \
			-DCMAKE_BUILD_TYPE=Release "-DCMAKE_C_FLAGS_RELEASE=-O3 -DNDEBUG" \
			"-DCMAKE_CXX_FLAGS_RELEASE=-O3 -DNDEBUG" > /src/build.log 2>&1 &&
		$H/bin/cmake --build /src/build -j"$(nproc)" --target armgba_libretro >> /src/build.log 2>&1 ||
		{ tail -n 20 /src/build.log; exit 1; }'
GOT=$(sha256sum "$TMP/core/build/armgba_libretro.so" | cut -d' ' -f1)
[ "$GOT" = "$WANT" ] || echo "build-armgba: sha256 $GOT, was $WANT (a new toolchain changes it)" >&2
mkdir -p "$OUT"
cp "$TMP/core/build/armgba_libretro.so" "$OUT/"
echo "$GOT  $OUT/armgba_libretro.so"
