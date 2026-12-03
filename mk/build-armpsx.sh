#!/bin/sh
# Builds pinned armPSX (v1.1) plus patches/armpsx into vendor/cores-arcs, or
# into $OUT. CMake and its toolchain file are plastron's Buildroot host's.
# The release flags are -O3, as in the core's own release build. The Vulkan
# renderer is built in, as in the release; libvulkan is opened only when the
# Renderer option asks for it, and the default is Software. Needs Docker,
# Git and plastron's built ARC-S toolchain/image/volume.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${OUT:-$ROOT/vendor/cores-arcs}
COMMIT=69a7b43
WANT=bcccd5799290b95fdfa6f9320a58b9652f9456f288dc42cfef64602bae0ca4b4
TMP=$(mktemp -d)
git clone -q https://github.com/MagnominusGit/armPSX "$TMP/core"
git -C "$TMP/core" checkout -q "$COMMIT"
for p in "$ROOT"/patches/armpsx/*.patch; do
	git -C "$TMP/core" apply "$p"
done
docker run --rm -u "$(id -u):$(id -g)" -v plastron-work:/work:ro -v "$TMP/core":/src \
	plastron-builder sh -c 'H=/work/output-arcs/host &&
		$H/bin/cmake -S /src -B /src/build -DCMAKE_TOOLCHAIN_FILE=$H/share/buildroot/toolchainfile.cmake \
			-DCMAKE_BUILD_TYPE=Release "-DCMAKE_C_FLAGS_RELEASE=-O3 -DNDEBUG" \
			"-DCMAKE_CXX_FLAGS_RELEASE=-O3 -DNDEBUG" > /src/build.log 2>&1 &&
		$H/bin/cmake --build /src/build -j"$(nproc)" --target armpsx_libretro >> /src/build.log 2>&1 ||
		{ tail -n 20 /src/build.log; exit 1; }'
GOT=$(sha256sum "$TMP/core/build/armpsx_libretro.so" | cut -d' ' -f1)
[ "$GOT" = "$WANT" ] || echo "build-armpsx: sha256 $GOT, was $WANT (a new toolchain changes it)" >&2
mkdir -p "$OUT"
cp "$TMP/core/build/armpsx_libretro.so" "$OUT/"
echo "$GOT  $OUT/armpsx_libretro.so"
