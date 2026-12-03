# Third-party notices

TortOS itself - everything under `src/`, `tools/`, `mk/`, `sd/`, and the
configs, scripts and art written for this project - is licensed under the
**GNU General Public License, version 3 or later**; see `LICENSE`. Releases up
to v1.6.0 were MIT.

A TortOS card also carries software and files that aren't TortOS's, which keep
their own licenses. This file lists them, with where each comes from, and goes
on the card as `Licenses/TortOS.md` (`mk/payload.sh`), beside the notices of
Diatom and of plastron, the system TortOS runs on.

---

## Diatom (the emulator games run in)

- **Origin:** its own project, built in its own repository and shipped as
  `TortOS/diatom`. https://github.com/ericreinsmidt/diatom
- **License:** **Mozilla Public License 2.0** (MIT up to 2026-10-25). Its
  vendored `libretro.h` is MIT under the RetroArch team's own scoped notice,
  and its vendored part of RetroAchievements' rcheevos is MIT.
- TortOS runs it as a separate process and talks to it over a Unix socket; it
  does not link against it.

---

## libretro cores (`vendor/cores/`, shipped as `TortOS/cores/`)

Each core is its authors' work, built by the libretro project's buildbot
(https://buildbot.libretro.com) unless noted, pinned by sha256 in
`mk/fetch-vendor.sh`, which fetches them from scutes
(https://github.com/ericreinsmidt/scutes), where the exact files are kept. The
commit is the one the binary names as its source, or, for Beetle PCE Fast, the
one it was rebuilt from identically.

| Core | Systems | License | Source |
|------|---------|---------|--------|
| `fceumm_libretro.so` | NES | GPL-2.0-or-later | https://github.com/libretro/libretro-fceumm at 236ccdf |
| `mednafen_pce_fast_libretro.so` | TurboGrafx-16 and CD | GPL-2.0 (Mednafen-derived) | https://github.com/libretro/beetle-pce-fast-libretro at bebe2b1 (the binary names no commit; rebuilt from it byte for byte, see `mk/fetch-vendor.sh`) |
| `mednafen_ngp_libretro.so` | Neo Geo Pocket and Color | GPL-2.0 (Mednafen-derived) | https://github.com/libretro/beetle-ngp-libretro at a50d5ac |
| `mgba_libretro.so` | Game Boy, Color and Advance | MPL-2.0 | https://github.com/libretro/mgba at e31759b, with mGBA's own fix 543a197 from https://github.com/mgba-emu/mgba, built by `mk/build-mgba-bridge.sh` |
| `snes9x2010_libretro.so` | SNES | **Non-commercial** | https://github.com/libretro/snes9x2010 at 7db129b |
| `genesis_plus_gx_libretro.so` | Genesis, Master System, Game Gear | **Non-commercial** | https://github.com/libretro/Genesis-Plus-GX at b7e79b3 |

**The last two carry a non-commercial restriction.** They are not open source
under either the OSI or FSF definition and they forbid commercial
redistribution outright: a card carrying them can't be sold, or shipped with a
device that is. Hobby redistribution is what every firmware shipping them
relies on. A card without SNES and the Sega systems carries no such
restriction.

---

## libretro cores on the Anbernic RG ARC-S (`vendor/cores-arcs/`, shipped as `TortOS/cores/`)

The RG ARC-S ships these in place of the table above. Each is its authors' work,
built by the libretro buildbot unless noted; sha256 and sources in `RIKUGAME.md`.

| Core | Systems | License | Source |
|------|---------|---------|--------|
| `nestopia_libretro.so` | NES, Famicom Disk System | GPL-2.0 | https://github.com/libretro/nestopia at f1e02d1, **modified**: built by RikuGame with `patches/nestopia`, by `mk/build-nestopia.sh` |
| `snes9x_libretro.so` | SNES | **Non-commercial** | https://github.com/libretro/snes9x at fae2fea |
| `gambatte_libretro.so` | Game Boy, Color | GPL-2.0 | https://github.com/libretro/gambatte-libretro at 77f2567 |
| `mgba_libretro.so` | Game Boy Advance | MPL-2.0 | https://github.com/libretro/mgba, as above |
| `genesis_plus_gx_libretro.so` | Genesis, Master System, Game Gear, Sega CD | **Non-commercial** | https://github.com/libretro/Genesis-Plus-GX at b7e79b3, **modified**: built by RikuGame with `patches/genesis_plus_gx`, by `mk/build-genesis_plus_gx.sh` |
| `picodrive_libretro.so` | 32X | **Non-commercial** | https://github.com/libretro/picodrive at 1890c29 |
| `mednafen_supergrafx_libretro.so` | TurboGrafx-16 and CD, SuperGrafx | GPL-2.0 (Mednafen-derived) | https://github.com/libretro/beetle-supergrafx-libretro at 9c11dcd, **modified**: built by RikuGame with `patches/mednafen_supergrafx`, by `mk/build-supergrafx.sh` |
| `mednafen_ngp_libretro.so` | Neo Geo Pocket and Color | GPL-2.0 (Mednafen-derived) | https://github.com/libretro/beetle-ngp-libretro, as above |
| `yabanjin_libretro.so` | Saturn | GPL-2.0-or-later | https://github.com/PitiBatou/yabanjin at v0.5.3 (e2dfc325), RikuGame's own core, built with PGO and LTO as its `YABANJIN.md` says (Building for the ARC-S), on the profile from its code's training run |
| `yabanjin_stv_libretro.so` | ST-V | GPL-2.0-or-later | https://github.com/PitiBatou/yabanjin at v0.5.3 (e2dfc325): the Saturn's file, whose ST-V port is modelled on Mednafen 1.32.1, GPL-2.0-or-later |
| `pcsx_rearmed_libretro.so` | PlayStation | GPL-2.0 | https://github.com/libretro/pcsx_rearmed at 7b0e8f8, **modified**: built by RikuGame with `patches/pcsx_rearmed`, by `mk/build-pcsx_rearmed.sh` |
| `fbneo_libretro.so` | Arcade | **Non-commercial** | https://github.com/libretro/FBNeo at 384609f |
| `armnes_libretro.so` | NES, Famicom Disk System | GPL-2.0 (its own files GPL-2.0-or-later) | https://github.com/MagnominusGit/armNES at v1.5 (12655bb), **modified**: built by RikuGame with `patches/armnes`, by `mk/build-armnes.sh`; the patch's RGB and Monochrome signals follow blargg's `nes_ntsc` setups (LGPL 2.1), with no code taken. Three of its palettes are Nestopia's (https://github.com/libretro/nestopia at f1e02d1, GPL-2.0-or-later). It carries FCEUmm's boards and palettes (GPL-2.0-or-later), TriCNES's PPU and APU timing (MIT), emu2413 (MIT), MAME's VS. System layouts (BSD-3-Clause) and its Supervision and Gamate drivers (GPL-2.0-or-later, BSD-3-Clause), and libretro-common and the LZMA SDK (MIT, public domain) |
| `armsnes_libretro.so` | SNES | GPL-2.0 | https://github.com/MagnominusGit/armSNES at v1.1 (eae880e), built by `mk/build-armsnes.sh`. A port of ares to C, under ares's ISC notice, with Gambatte-Speedrun's core (GPL-2.0) for the Super Game Boy |
| `armgba_libretro.so` | Game Boy, Color and Advance | GPL-2.0-or-later | https://github.com/MagnominusGit/armGBA at v2.1.1 (a70182a), **modified**: built by RikuGame with `patches/armgba`, by `mk/build-armgba.sh`. The patch adds Game Boy palettes from Gambatte's libretro port (https://github.com/libretro/gambatte-libretro at 77f2567, GPL-2.0), TheWolfBunny64's and PixelShift's among them; they state no terms of their own. Its Advance side follows mGBA (MPL-2.0); its Game Boy side carries parts of SameBoy (MIT) and Super Junior SameDuck (Expat); libretro-common and the LZMA SDK (MIT, public domain) |
| `armpsx_libretro.so` | PlayStation | GPL-2.0-or-later | https://github.com/MagnominusGit/armPSX at v1.1 (69a7b43), **modified**: built by RikuGame with `patches/armpsx`, by `mk/build-armpsx.sh`. It ports Mednafen 1.32.1's PS1 module (GPL-2.0-or-later) and Beetle PSX's PGXP (GPL-2.0-or-later); its open BIOS takes notes from PCSX-Redux's OpenBIOS (MIT) and carries the Shinonome font (public domain) and Chakra Petch (OFL-1.1); libchdr (BSD-3-Clause), miniz and the LZMA SDK (MIT, public domain), LZ4 (BSD-2-Clause), glslang (Khronos's licenses) and the Vulkan headers (Apache-2.0 OR MIT) |

`res/cards/logos-jp`, `-eu` and `-us`, the Console Logos card sets, carry Dan
Patrick's platform logos (v2.1, Light - Color). `res/cards/segata-white-jp`,
`-eu` and `-us`, the Segata White sets, carry the same pack's Dark - Color
versions. The pack:
https://forums.launchbox-app.com/files/file/3402-v2-platform-logos-professionally-redrawn-official-versions-new-bigbox-defaults/.
The pack states no license; they are shipped with credit to him. The logos are
the trademarks of their owners, shown to identify each platform. Each set's
`SOURCE.md` says how its cards were made. Their Favorites and Muse cards carry
Turan Kent's "Modern Web" icons (https://icon-icons.com/icon/star-favourite-bookmark/120554,
https://icon-icons.com/icon/music-note-musical/120542), Apache License 2.0, full
text in `res/cards/LICENSE-Apache-2.0.txt`; Muse's is recoloured.

`res/names/ARC.txt`, the Arcade shelf's game names, is generated by
the workspace's `workbench/names/arcade-names.py` from FinalBurn Neo's "FinalBurn Neo (ClrMame Pro XML,
Arcade only).dat" at the core's commit, 384609f, and comes under FinalBurn
Neo's license with the core (**non-commercial**).

`res/names/STV.txt`, the ST-V shelf's game names, is generated by the
workspace's `workbench/names/stv-names.py` from Mednafen 1.32.1's game table
(`ss/db.cpp`), as Yabanjin's ST-V port carries it, and comes under
Mednafen's license, the GNU General Public License 2.0 or later.

**Four of these cores forbid commercial use,** so a card carrying them can't
be sold or shipped with a device that is. Licenses as their repositories
state them.

---

## Runtime libraries

None are on the card. TortOS links against libraries plastron's system
carries: SDL2, SDL2_image and SDL2_ttf (with FreeType, libpng and
libjpeg-turbo beneath them), SQLite, libcurl with OpenSSL (RetroAchievements
and box art), FFmpeg (Muse plays music and audiobooks through it), ALSA and
glibc. Their versions and licenses are in plastron's package list,
`Licenses/plastron-packages.md` on the card.

---

## Files TortOS carries

- `res/fonts/menu.ttf` and `res/fonts/wordmark.ttf` - **Josefin Sans** (regular,
  and thin italic for the wordmark), by Santiago Orozco, SIL Open Font License
  1.1; full text in `res/fonts/OFL.txt`. TortOS's UI face, the in-game menu's,
  and the one the boot animation and the system cards are lettered in.
- `res/fonts/FiraSans-Regular.ttf` - **Fira Sans** 4.301 (regular), by the Mozilla
  Foundation, Telefonica S.A., Carrois Corporate GbR and bBox Type GmbH
  (https://github.com/bBoxType/FiraSans), SIL Open Font License 1.1 with the
  Reserved Font Name "Fira"; shipped unmodified, its license beside it
  (`res/fonts/FiraSans-OFL.txt`, on the card as `TortOS/FiraSans-OFL.txt`).
  The face of diatom's performance overlay on the RG ARC-S.
- `src/pixname.c`, `src/pixname.h`, `src/pixfont.c`, `src/pixfont.h` and
  `tools/pixfont-check.c` - **ChaOS** by SkyWalker541
  (https://github.com/SkyWalker541/ChaOS, at 69c8a3b), GPL-3.0-or-later, as
  TortOS. The ChaOS Pixel Cards theme and its pixel letters, built into
  `tortos.elf`. `pixname.c` is changed; its top says how.
- `res/ssl/cacert.pem`, shipped as `TortOS/cacert.pem` - **Mozilla's root
  certificate list**, as the curl project publishes it
  (https://curl.se/ca/cacert.pem), Mozilla Public License 2.0. It lets TortOS
  check the servers it talks to over HTTPS; `res/ssl/README.md` says when it
  was fetched.
- `res/controllers/gamecontrollerdb.txt` - **SDL_GameControllerDB**
  (https://github.com/mdqinc/SDL_GameControllerDB), its Linux lines at commit
  07af1d5 (2026-11-02), zlib license; full text in `res/controllers/LICENSE`.
  The button layouts of external controllers SDL doesn't know itself
  (RikuGame, `src/device/arcs_pads.h`).
- `res/multitap/SFC.txt` and `res/multitap/MD.txt` - the games that use a
  4-player adapter, by ROM CRC32, for the adapter's Auto setting (RikuGame,
  `src/device/arcs.c`). SFC.txt, CC BY-SA 4.0, from the **Nintendo Wiki**
  (https://nintendo.fandom.com/wiki/SNES_Multi-Player_Adapter, CC BY-SA) and
  **Z3RO SoE**'s list on GameFAQs (used with his credit, as the list asks);
  MD.txt, GNU FDL 1.2, from **Sega Retro** (https://segaretro.org, "Team
  Player" and "4 Way Play"). The CRCs and player counts in both are
  **libretro-database**'s (https://github.com/libretro/libretro-database,
  No-Intro and maxusers dats), CC BY-SA 4.0.
- `res/pad6/PCE.txt` and `res/pad6/PCECD.txt` - the PC Engine games that use
  a 6-button pad, HuCards by ROM CRC32 and CDs by name, for the 6-Button Pad's
  Auto setting (RikuGame, `src/device/arcs.c`), CC BY-SA 4.0: the list from
  **fickmichcommander**'s "6 button and 3 button games" on the Neo-Geo Forums
  (https://www.neo-geo.com/forums/index.php?threads/6-button-and-3-button-games.256946/),
  the CRCs and names **libretro-database**'s (No-Intro and Redump dats),
  CC BY-SA 4.0.

---

## Code built into the updater

- **XZ Embedded**, by Lasse Collin and the XZ Embedded authors and
  contributors (https://github.com/tukaani-project/xz-embedded), its own
  license: permission to use, copy, modify and distribute for any purpose,
  with or without fee, and no conditions. Compiled into `tortos-update`,
  the program that writes a new TortOS release onto the card, to unpack the
  release's card image. Taken at commit
  ae63ae3a36ed01724674e8f3d750dc47bf125410 (tag v2024-12-30); each file is
  pinned by its SHA-256 in `mk/fetch-vendor.sh`, which fetches them into
  `vendor/xz-embedded/` with the license, `COPYING`.
- **Josefin Sans**, as above, SIL Open Font License 1.1: the words the
  updater shows while it writes (Writing, Checking, and the screen it shows
  if writing stops partway) are drawn ahead of time in it, by TortOS's own
  menu code, and carried in `tortos-update` as pictures
  (`tools/tortos-update/art.h`), since it runs with no font library.

---

## Services TortOS talks to

Not software on the card, but TortOS wouldn't be what it is without them:

- **RetroAchievements** (https://retroachievements.org): the achievements, and
  the rcheevos library Diatom checks them with.
- **ScreenScraper** (https://www.screenscraper.fr): box art and game names.
