# RikuGame credits

RikuGame ("ree-koo-gah-meh", リクガメ, Japanese for "tortoise") is a port of
TortOS, diatom and plastron to the Anbernic RG ARC-S. Almost everything in it
is other people's work. This file says whose.

The licenses themselves are in each repository's third-party file:
`plastron/THIRD-PARTY.md`, `TortOS/THIRD-PARTY-LICENSES.md` and
`diatom/THIRD-PARTY.md`. On a card, they are in its `Licenses` folder.

## About this project

RikuGame was built with AI assistance throughout: the code, kernel and build
changes were written by AI coding agents (Anthropic's Claude Opus and Claude
Fable, via Claude Code), working under my direction. I chose the approach, made the design
decisions, and tested every change on real hardware, but I did not write the
code by hand, and it has not been reviewed line by line by an experienced
developer.

RikuGame is an unofficial personal port. It is not affiliated with or
endorsed by Eric Reinsmidt (TortOS, diatom, plastron), the ROCKNIX team, or
Anbernic. Please don't report RikuGame problems to them. Their projects
aren't responsible for changes made here.

## The projects RikuGame is built on

- **Eric Reinsmidt**: TortOS (https://github.com/ericreinsmidt/TortOS),
  diatom (https://github.com/ericreinsmidt/diatom) and plastron
  (https://github.com/ericreinsmidt/plastron). RikuGame is their arc-s
  branches. From them come the launcher, the emulator frontend and the
  system. From them also come the GKD Pixel 2 and TrimUI Brick ports that
  RikuGame is modelled on. RikuGame Installer is the arc-s branch of his
  TortOS Installer (https://github.com/ericreinsmidt/TortOS-Installer).
- **The ROCKNIX team and contributors** (https://rocknix.org,
  https://github.com/ROCKNIX/distribution), **and JELOS before them**
  (https://github.com/JustEnoughLinuxOS):
  - the RK3566 kernel config and patches;
  - the U-Boot patches and the bootloader build that RikuGame follows
    (ROCKNIX 20260901's);
  - the joypad driver, rocknix-joypad
    (https://github.com/ROCKNIX/rocknix-joypad);
  - the ARC's button and joypad work: its controls patch, joypad config and
    quirks.

## Patch authors

Every patch that RikuGame carries keeps its author's headers. The tables
below list the authors those headers name, in `From:`, `Co-authored-by:` and
`Signed-off-by:`. The names are taken from the patches themselves.

The kernel patches are in `plastron/buildroot/board/arcs/patches/linux`.
They come from ROCKNIX 20260901's tree, and 9998 comes from 10f56a0b's.

| Author | Patches |
|---|---|
| Chris Morgan | RGxx3 idle states, the speaker amplifier regulator, the avdd supplies, the boot-enabled regulators, DMA for uart1, the Wi-Fi host-wake interrupt (1001, 1002, 1004, 1006, 1008, 1009) |
| sydarn | the 1992 MHz CPU operating point, the Anbernic controls, the RG Arc panel timings, the PMIC's system-power-controller attribute (0001, 0005, 0014, 0019) |
| spycat88 | the adc-keys redirect to the joypad (mainline 0004, with Paul Reioux), linear backlight levels, missing DMA names (0015, 0021) |
| Paul Reioux | co-author of the adc-keys redirect (mainline 0004) |
| brooksytech | the input-polldev driver (mainline 0002) |
| ab0tj | the RK817 battery and charger names (0002) |
| Sparticuz | the Wi-Fi SDIO error fix (0004) |
| Danil Zagoskin | the Mali Bifrost device-tree properties (0008) |
| ROCKNIX | the rocknix-joypad driver; and three patches with no author in ROCKNIX's tree (0024 card-detect delay, 0666 CMA region, 7.3's 9998 initramfs warning) |

Seven of these are changed in RikuGame, and their headers say how:

- Six are rebased to apply without fuzz. The patched source is identical.
- One has a smaller memory reserve.

Two patches are RikuGame's own: the MODE key's phantom button, and the CPU's
cooling in stages.

The U-Boot patches are in `plastron/buildroot/board/arcs/u-boot/patches`.
RikuGame builds the bootloader from source, as ROCKNIX does for the RK3566.
The patches are ROCKNIX's, unchanged, and the Brick's LZ4 decoder patch from
plastron.

| Author | Patches |
|---|---|
| Chris Morgan | the panel detection logic for mainline (0003) |
| ROCKNIX | two patches with no author in ROCKNIX's tree (003-fix-dtb-and-vs, 004-rgb20pro) |
| Eric Reinsmidt | the LZ4 decoder at speed (0010, from plastron's Brick) |

The ARC-S device tree itself is mainline Linux's. Its files are
`rk3566-anbernic-rg-arc-s.dts`, `rk3566-anbernic-rg-arc.dtsi` and
`rk3566-anbernic-rgxx3.dtsi`. They are by Chris Morgan and the kernel's
other contributors. Chris Morgan also wrote the RK817 charger fixes in
mainline. RikuGame's battery reporting relies on them.

## Upstream projects

- **Linux** (https://kernel.org), its RK3566, Panfrost, rtw88 and input
  drivers among much else.
- **U-Boot** (https://u-boot.org).
- **Overlays** in plastron's `buildroot/board/arcs/overlays`:
  - ourigen's Perfect Overlays (https://github.com/ourigen/perfect_overlays),
    after 1playerinsertcoin's grids, with bezels by mugwomp93 and drkhrse;
  - drkhrse's bezels (https://github.com/drkhrse/drkhrse_miyoo_bezels, "Not
    for commercial use");
  - mugwomp93's NGPC grid (https://github.com/mugwomp93/muOS_Customization);
  - 1playerinsertcoin's Perfect GG LCD mask
    (https://www.reddit.com/r/MiyooMini/comments/199wwsw/i_made_a_sega_game_gear_overlay/).

  None states a license. They are shipped with credit.
- **HDMI borders** in plastron's `buildroot/board/arcs/overlays/HDMI`:
  - Watomsk's Overlays (https://github.com/Watomsk/Overlays), 1080p.
  - The Neo Geo Pockets' borders are mugwomp93's frames
    (https://github.com/mugwomp93/1024x768_overlays), scaled up.
  - The Game Gear's borders are ours. They use:
    - Wikimedia Commons' Game Gear and SEGA logos
      (https://commons.wikimedia.org/wiki/File:Game_gear_us-jp_logo.svg,
      https://commons.wikimedia.org/wiki/File:SEGA_logo_(no_R_mark).svg);
    - Poppins (https://github.com/google/fonts/tree/main/ofl/poppins, SIL
      OFL 1.1);
    - Watomsk's power LED from his GBC overlay.

  Watomsk and mugwomp93 state no license. Their work is shipped with credit.
- **Fira Sans** by the Mozilla Foundation, Telefonica S.A., Carrois Corporate
  GbR and bBox Type GmbH (https://github.com/bBoxType/FiraSans), SIL OFL
  1.1. It is the performance overlay's face, unmodified.
- **Sharp-Shimmerless-Shader** by zadpos (Woohyun-Kang), public domain / CC0
  (https://github.com/Woohyun-Kang/Sharp-Shimmerless-Shader). It is the
  Sharp filter, in plastron's `buildroot/board/arcs/looks/Sharp.glsl`.
- **zfast_crt** and **zfast_lcd** by Greg Hogan (SoltanGris42),
  GPL-2.0-or-later (https://github.com/libretro/glsl-shaders). They are the
  Scanlines and LCD Grid shaders, in plastron's
  `buildroot/board/arcs/looks/`.
- **ddt** (Diagonal Detection Technique) by Hyllian, MIT
  (https://github.com/libretro/glsl-shaders). It is the Modern shader,
  beside them.
- **stb_image** by Sean Barrett and contributors, public domain or MIT
  (https://github.com/nothings/stb). It decodes overlay PNGs in diatom's
  port/arcs.c.
- **Trusted Firmware-A** (https://www.trustedfirmware.org), and
  **Rockchip's rkbin** (https://github.com/rockchip-linux/rkbin), whose BL31
  and DDR init start the RK3566.
- **Buildroot** (https://buildroot.org), which builds the whole system.
- **Mesa** and its **Panfrost** driver (https://mesa3d.org), for the
  Mali-G52.
- **SDL** (https://libsdl.org), with SDL_image and SDL_ttf.
- **ALSA** (https://alsa-project.org).
- **wpa_supplicant** (https://w1.fi) for Wi-Fi, and **BlueZ**
  (https://www.bluez.org) for Bluetooth, as plastron uses it on the Brick.
- **linux-firmware**, and **Realtek**, for the RTL8821CS's Wi-Fi and
  Bluetooth firmware.
- **bluez-alsa** (https://github.com/arkq/bluez-alsa), Bluetooth audio
  for ALSA.
- **wireless-regdb**, the regulatory database.
- **BusyBox**, glibc, FFmpeg, curl, OpenSSL, SQLite, zlib, libpng,
  exfatprogs, dosfstools, util-linux and the rest of the image's packages.
  plastron's `scripts/third-party.py` lists them with their licenses.

The list below names the libretro cores the ARC-S ships. It names their
authors as their projects credit them. Seven cores are built here with
RikuGame's patches (`patches/`): Nestopia, Genesis Plus GX, Beetle
SuperGrafx, PCSX ReARMed, armNES, armGBA and armPSX. Each patch says what it changes.

- **Nestopia** (https://github.com/libretro/nestopia): Martin Freij's
  Nestopia, by way of the Nestopia JG fork (https://gitlab.com/jgemu/nestopia).
- **Snes9x** (https://github.com/libretro/snes9x): the Snes9x team (Gary
  Henderson, Jerremy Koot and many others).
- **Gambatte** (https://github.com/libretro/gambatte-libretro): Sindre Aamås.
- **mGBA** (https://mgba.io): Vicki Pfau and its contributors.
- **Genesis Plus GX** (https://github.com/libretro/Genesis-Plus-GX):
  Eke-Eke, from Charles MacDonald's Genesis Plus.
- **PicoDrive** (https://github.com/libretro/picodrive): notaz and irixxxx,
  from fDave's original.
- **Beetle SuperGrafx** (https://github.com/libretro/beetle-supergrafx-libretro)
  and **Beetle NeoPop** (https://github.com/libretro/beetle-ngp-libretro):
  the Mednafen team, and neopop_uk's NeoPop for the Neo Geo Pocket.
- **PCSX ReARMed** (https://github.com/libretro/pcsx_rearmed): notaz and
  Exophase, from PCSX-Reloaded and the PCSX and PCSX-df teams before it.
- **Yabanjin** (https://github.com/PitiBatou/yabanjin), RikuGame's Saturn
  core. It is built on:
  - Yabause, by Guillaume Duhamel, Theo Berkau and the Yabause team, by way
    of its libretro port and ProRapSuperstarOriginalMaster's Yabadabadoo;
  - elderica's ARM64 SH-2 recompiler backend, from Ari64's recompiler;
  - devMiyax's YabaSanshiro work merged into Yabause;
  - d356's per-sample SCSP model, as YabaSanshiro 1.20.55 brought it;
  - Bart Trzynadlowski's sh2d disassembler (public domain).

  Its README lists each one's part. The ST-V shelf runs its ST-V port. That
  port is modelled on Mednafen 1.32.1's (the Mednafen Team). The cartridge
  list's product codes come from Mednafen's and Ymir's databases.
- **FinalBurn Neo** (https://github.com/libretro/FBNeo): the FBNeo team, from
  FinalBurn and FinalBurn Alpha.
- **armNES** (https://github.com/MagnominusGit/armNES), **armSNES**
  (https://github.com/MagnominusGit/armSNES), **armGBA**
  (https://github.com/MagnominusGit/armGBA) and **armPSX**
  (https://github.com/MagnominusGit/armPSX): Magnominus. RikuGame builds
  armNES, armGBA and armPSX with patches of its own (`patches/armnes`,
  `patches/armgba`, `patches/armpsx`). armNES's RGB and Monochrome follow
  the setups of blargg's `nes_ntsc` (Shay Green, LGPL 2.1), as Nestopia
  carries it; no code comes from it. Its CXA2025AS (US and JP) and
  Digital Prime palettes are Nestopia's: Martin Freij's palette generator, and
  FirebrandX's palette as Nestopia's libretro port carries it. Each core credits what it is built
  on:
  - armNES: TriCNES (Chris Siebert), FCEUmm (Xodnizel, CaH4e3, NewRisingSun,
    the libretro team and others), emu2413 (Mitsutaka Okazaki), MAME, and
    MAME's Supervision and Gamate drivers (Peter Trauner; David Haywood, Peter
    Wilhelmsen, Kevin Horton);
  - armSNES: ares (the ares team, Near et al), and Gambatte-Speedrun (sinamas
    and its contributors) for the Super Game Boy;
  - armGBA: mGBA (Jeffrey Pfau and contributors), SameBoy (Lior Halphon) and
    Super Junior SameDuck (bbbbbr). Our patch adds Game Boy palettes as
    Gambatte's libretro port carries them (Sindre Aamås and the libretro
    team): TheWolfBunny64's TWB64 palettes
    (https://www.deviantart.com/thewolfbunny64/gallery/69987002/game-boy-palettes)
    and PixelShift's (https://github.com/libretro/gambatte-libretro/issues/219);
  - armPSX: Mednafen 1.32.1's PS1 module (the Mednafen Team), Beetle PSX's
    PGXP (iCatButler and the Beetle PSX team), and PCSX-Redux's OpenBIOS for
    its open BIOS's notes;
  - all four: libretro-common and the LZMA SDK, as RetroArch carries them.
- **Game names:**
  - The Arcade shelf's names, `res/names/ARC.txt`, come from FinalBurn Neo's
    arcade dat file at the shipped commit.
  - The ST-V shelf's names, `res/names/STV.txt`, are from Mednafen 1.32.1's
    game table, as Yabanjin's ST-V port carries them.
- **Dan Patrick**, platform logos (Professionally Redrawn + Official Versions,
  v2.1, https://forums.launchbox-app.com/files/file/3402-v2-platform-logos-professionally-redrawn-official-versions-new-bigbox-defaults/).
  They are every logo on the Console Logos card sets (JP, EU, US),
  `res/cards/logos-*`, from the pack's Light - Color folder, and on the
  Segata White sets, `res/cards/segata-white-*`, from its Dark - Color
  folder. The workspace's `shelf-art/cards/genlogocards.py`
  makes the cards. The logos are their owners' trademarks. The ST-V card's
  mark comes from the same pack.
- **Turan Kent**, "Modern Web" icons (Apache 2.0). They are the star and the
  music note on every set's Favorites and Muse cards. Muse's is
  recoloured.
- **SkyWalker541**, ChaOS (https://github.com/SkyWalker541/ChaOS,
  GPL-3.0-or-later): the ChaOS Pixel Cards theme. Its code is his
  (`src/pixname.[ch]`, `src/pixfont.[ch]`, `tools/pixfont-check.c`), and so
  are the pixel letters, after the ChaOS logo. The light version is ours.
- **NextUI** (https://github.com/LoveRetro/NextUI): the `map.txt` form for a
  game's display name. A line is a file, a tab and the name. A leading dot
  hides the file. It is read the same way here. Only its format is used, no
  code.
- **SDL_GameControllerDB** (https://github.com/mdqinc/SDL_GameControllerDB),
  its many contributors: the button layouts for external controllers that
  SDL doesn't know itself. They are in
  `res/controllers/gamecontrollerdb.txt`, which holds its Linux lines (zlib
  license).
- **blargg's NTSC filters** by Shay Green (http://www.slack.net/~ant/), LGPL
  2.1: `md_ntsc`, `sms_ntsc` and `snes_ntsc`, in diatom's `vendor/blargg`.
  They come from Genesis Plus GX, with EkeEke's changes, and from Snes9x.
  They are the Video Signal of the Sega consoles, the 32X, the SNES, the PC
  Engine, the PlayStation and the Saturn.
- **Interframe Blending** follows the methods of mGBA's and Gambatte's libretro
  ports (jdgleaver and the libretro team). Its LCD Ghosting is after Harlequin's
  Game Boy Classic Shader. diatom's `src/rikugame_lcd.c` draws it.
- **Super-Bit-Shader** by Digiflower5 (AshleyPikachu), on base code by
  hunterk (https://github.com/AshleyPikachu/Super-Bit-Shader), public domain.
  Its Frost, Jade, Sunset and Avocado palettes are the Game Boy's and the Neo
  Geo Pocket's, drawn by diatom's `src/rikugame_lcd.c`.
- **gbc-color, gba-color and vba-color** by Pokefan531 and hunterk, public
  domain, as Super-Bit-Shader ships them. They are the Color Correction of
  the Game Boy Color, the Advance, the Neo Geo Pocket Color and the Game
  Gear.
- **Mesen2** (https://github.com/SourMesen/Mesen2): the idea of using
  `snes_ntsc` on every PC Engine mode. No code comes from it.
- **The 4-player adapter lists**, `res/multitap/`:
  - for the SNES: the Nintendo Wiki's "SNES Multi-Player Adapter" page
    (https://nintendo.fandom.com, CC BY-SA) and Z3RO SoE's SNES multitap
    list on GameFAQs;
  - for the Mega Drive: Sega Retro's "Team Player" and "4 Way Play" pages
    (https://segaretro.org, GNU FDL 1.2);
  - for each game's No-Intro CRCs and player counts: libretro-database
    (https://github.com/libretro/libretro-database, CC BY-SA 4.0).
- **The 6-button pad list**, `res/pad6/`:
  - fickmichcommander's "6 button and 3 button games" on the Neo-Geo Forums
    (https://www.neo-geo.com/forums/index.php?threads/6-button-and-3-button-games.256946/);
  - libretro-database, for the HuCards' No-Intro CRCs and the CDs' Redump
    names.
- **libretro** (https://www.libretro.com), whose API and buildbot the cores
  come through.

## Keeping this current

Anything borrowed keeps its attribution. This file and the repository's
third-party file are updated in the same commit that adds it. Later
additions, such as more cores, are credited when they land.
