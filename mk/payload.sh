#!/bin/sh
# Assemble TortOS's card payload: under out/sd/ for the TrimUI Brick, or
# out/sd-pixel2/ with DEVICE=pixel2 for the GKD Pixel 2. plastron, the system
# on both, builds it into its card image and copies it onto the card on first
# boot, so its build sets where the binaries are and where the payload goes:
# RikuGame: and out/sd-arcs/ with DEVICE=arcs for the Anbernic RG ARC-S
#
#   DEVICE=brick TORTOS_ELF=... MUSE_ELF=... DIATOM_ELF=... VENDOR_DIR=... \
#       BTPLAYER_ELF=... OUT=... mk/payload.sh
#
# BTPLAYER_ELF only for a device with Bluetooth: tools/btplayer.c, which
# plastron's /etc/init.d/bluetooth runs from the card.
#
# TrimUI's own firmware is no longer supported, so there is one Brick payload,
# plastron's. NATIVE=1, which used to choose it, is accepted and ignored. And
# no release zip: it was the Brick's install for TrimUI's firmware, and both
# devices now install from plastron's card image. ZIP= is ignored too.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
DEVICE=${DEVICE:-brick}
case $DEVICE in
brick)  OUT=${OUT:-$ROOT/out/sd};        LAUNCH=$ROOT/sd/brick/launch.sh ;;
pixel2) OUT=${OUT:-$ROOT/out/sd-pixel2}; LAUNCH=$ROOT/sd/pixel2/launch.sh ;;
# RikuGame
arcs)   OUT=${OUT:-$ROOT/out/sd-arcs};   LAUNCH=$ROOT/sd/arcs/launch.sh ;;
*) echo "payload: unknown DEVICE $DEVICE (brick, pixel2 or arcs)" >&2; exit 1 ;;
esac
P=$OUT/TortOS
TORTOS_ELF=${TORTOS_ELF:-$ROOT/build/tortos.elf}
MUSE_ELF=${MUSE_ELF:-$ROOT/build/muse}
VENDOR_DIR=${VENDOR_DIR:-$ROOT/vendor}

[ -f "$TORTOS_ELF" ] || { echo "run make first"; exit 1; }
DIATOM_ELF=${DIATOM_ELF:-$ROOT/../diatom/build/$DEVICE/diatom}
[ -f "$DIATOM_ELF" ] || { echo "no diatom at $DIATOM_ELF (set DIATOM_ELF)"; exit 1; }
# RikuGame: the RG ARC-S has its own systems and cores (RIKUGAME.md), every other device
# upstream's
SYSTEMS=$ROOT/config/systems.cfg
CORES=$VENDOR_DIR/cores
if [ "$DEVICE" = arcs ]; then
	SYSTEMS=$ROOT/sd/arcs/systems.cfg
	CORES=$VENDOR_DIR/cores-arcs
fi
[ -n "$(ls "$CORES"/*.so 2>/dev/null)" ] || { echo "payload: no cores in $CORES; run mk/fetch-vendor.sh first"; exit 1; }

rm -rf "$OUT"
# Books with the rest, as the README says to put ebooks there; nothing makes
# it at boot, and only the transfer screens otherwise do
mkdir -p "$P/cards" "$P/cores" "$P/res/web" \
         "$OUT/Roms" "$OUT/Music" "$OUT/Audiobooks" "$OUT/Books" "$OUT/Bios" "$OUT/Saves"

cp "$TORTOS_ELF" "$P/tortos.elf"
cp "$MUSE_ELF" "$P/muse"                  # the audio player's engine; Muse cannot play without it
[ -n "$BTPLAYER_ELF" ] && cp "$BTPLAYER_ELF" "$P/btplayer"   # a headset's keys and volume
cp "$LAUNCH" "$P/launch.sh"
# Which TortOS this is, for plastron: the Pixel's image copies its TortOS/ over
# the card's only when it is newer than the card's (/etc/init.d/tortos), so a
# system-only update brings the new TortOS with it. Only when the build says:
# a payload built without a version has no file, and is never copied over one.
if [ -n "${VERSION:-}" ]; then
	echo "$VERSION" > "$P/VERSION"
fi
# Only systems.cfg is shipped now. tortos.cfg, turbo.cfg and coreopts.cfg are
# compiled into the launcher and seed the settings database on first run, so
# there is no file to ship and none to drift from the code that reads it.
#
# systems.cfg stays a file because it is BUILD input, not a setting: the check
# below reads it to refuse a card whose cores are missing, and the loop further
# down reads it to create the ROM folders. Both run on the host, before any
# database exists.
cp "$SYSTEMS" "$P/systems.cfg"   # RikuGame
cp -R "$ROOT/res/cards/." "$P/cards/"     # the classic/ and fancy/ sets
# RikuGame: the logo themes only, each with its own Favorites and Muse cards
rm -rf "$P/cards/classic" "$P/cards/fancy"
cp "$ROOT/res/fonts/menu.ttf" "$P/"       # the UI face, and the in-game menu's
# RikuGame: the face of diatom's performance overlay, whole, with its license
cp "$ROOT/res/fonts/FiraSans-Regular.ttf" "$ROOT/res/fonts/FiraSans-OFL.txt" "$P/"
# Lore's faces for a book to read (#110), regular and italic, opened when a
# book's page is (src/readstyle.h)
mkdir -p "$P/fonts"
cp "$ROOT/res/fonts/reading/"*.ttf "$P/fonts/"
cp "$ROOT/res/singles.png" "$P/"          # Muse's cover for Singles, the loose songs
# RikuGame: shipped game names by shelf tag, Arcade's from FinalBurn Neo's dat
# (src/rikugame_names.h)
mkdir -p "$P/res/names"
cp "$ROOT/res/names/"*.txt "$P/res/names/"
# RikuGame: the games that use a 4-player adapter, for its Auto setting
# (src/device/arcs.c, plat_game_starting)
mkdir -p "$P/res/multitap"
cp "$ROOT/res/multitap/"*.txt "$P/res/multitap/"
# RikuGame: the PC Engine games that use a 6-button pad, for its Auto
mkdir -p "$P/res/pad6"
cp "$ROOT/res/pad6/"*.txt "$P/res/pad6/"
# RikuGame: the Arcade shelf's boards and each set's board (src/rikugame_arcade.h)
mkdir -p "$P/res/arcade"
cp "$ROOT/res/arcade/boards.txt" "$ROOT/res/arcade/shelves.txt" "$P/res/arcade/"
# RikuGame: SDL's controller layouts for external pads, with their license
# (src/device/arcs_pads.h)
mkdir -p "$P/res/controllers"
cp "$ROOT/res/controllers/gamecontrollerdb.txt" "$ROOT/res/controllers/rikugame.txt" \
	"$ROOT/res/controllers/LICENSE" "$P/res/controllers/"
# Over The Hare's page. The launcher serves these off the card at P_WEB, so a
# payload without them is a card whose transfer screen starts a server and then
# answers its own page with a 404, which only shows on a built card - the
# reason to build one before calling it a release. The font goes in twice
# rather than being kept in the repo twice: the launcher reads $P/menu.ttf and
# a browser asks for /web/menu.ttf.
cp "$ROOT/res/web/"* "$P/res/web/"
cp "$ROOT/res/fonts/menu.ttf" "$P/res/web/menu.ttf"
# Over the USB cable the page carries the cable's name, Down To The Wire
# (src/sys_menu.h), as wire.html, which the launcher serves instead of
# index.html while a computer is on the cable (hare_set_page). Both devices
# go both ways, Wi-Fi or the cable. Only the page's own words: the browser
# code names nothing, and the server is the same.
sed 's/Over The Hare/Down To The Wire/g' "$ROOT/res/web/index.html" > "$P/res/web/wire.html"
# The device has curl and OpenSSL but nothing to trust - see res/ssl/README.md.
# Without this, every HTTPS request fails verification and achievements never
# arrive, with an error that reads like the network being down.
cp "$ROOT/res/ssl/cacert.pem" "$P/"
# The notices for what the card carries that isn't TortOS's, in a Licenses
# folder of its own, where plastron puts its notices and Diatom's beside it
mkdir -p "$OUT/Licenses"
cp "$ROOT/THIRD-PARTY-LICENSES.md" "$OUT/Licenses/TortOS.md"
# and beside them the license each font came with: Josefin Sans, the menus'
# face, and each of Lore's reading faces
cp "$ROOT/res/fonts/OFL.txt" "$OUT/Licenses/JosefinSans-OFL.txt"
for ofl in "$ROOT/res/fonts/reading/"*-OFL.txt; do
	cp "$ofl" "$OUT/Licenses/$(basename "$ofl")"
done
cp "$DIATOM_ELF" "$P/diatom"
cp "$CORES/"*.so "$P/cores/"   # RikuGame

# Every system on the shelf must have its core on the card.
#
# The copy above is a glob: it ships whatever vendor/cores happens to hold and
# says nothing about what is missing. That is how a card was nearly built with
# four of nine systems dead - systems.cfg gained SNES and the Sega machines,
# vendor/ still held the original three, and nothing failed. A shelf whose
# cards open onto nothing is a worse failure than a build that refuses.
missing=
# RikuGame: the device's own systems.cfg
for core in $(awk -F'|' '$1=="sys"{gsub(/^[ \t]+|[ \t]+$/,"",$4); print $4}' \
              "$SYSTEMS" | sort -u); do
	[ -f "$P/cores/${core}_libretro.so" ] || missing="$missing $core"
done
if [ -n "$missing" ]; then
	echo "payload: systems.cfg needs cores that vendor/ does not have:$missing" >&2
	echo "payload: run mk/fetch-vendor.sh" >&2
	exit 1
fi

chmod +x "$P/launch.sh" "$P/tortos.elf" "$P/diatom" "$P/muse"
[ -f "$P/btplayer" ] && chmod +x "$P/btplayer"

# The headsets' ALSA config: the Brick's launch.sh sources it at boot, and
# TortOS runs it after a pair or a forget.
case $DEVICE in brick|arcs) cp "$ROOT/sd/tortos/bt-alsa.sh" "$P/" ;; esac   # RikuGame: the ARC-S's too

# One ROM folder per system, with the .media folder box art goes in. Read from
# systems.cfg (awk, not sed: folder names contain spaces).
awk -F'|' '$1=="sys"{gsub(/^[ \t]+|[ \t]+$/,"",$3); print $3}' "$SYSTEMS" |
while IFS= read -r folder; do
	mkdir -p "$OUT/Roms/$folder/.media"
done
# Bios/ is created above and stays FLAT. It is handed to the core as its system
# directory and a core asks for a filename inside it - mgba wants gba_bios.bin,
# mednafen wants syscard3.pce - so a folder per system is a place a BIOS goes to
# be ignored. This line used to read `mkdir -p "$OUT/Bios/GBA"`, directly under a
# comment saying not to litter the card with empty Bios folders, and it shipped
# in v1.0: an empty GBA/ that contradicted the README two directories away.
# Nothing errors when a BIOS lands in it. mgba falls back to its built-in one and
# the only symptom is the boot animation you were trying to enable not appearing.

du -sh "$OUT"
echo "payload ready: $OUT"
