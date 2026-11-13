# RikuGame: TortOS on the Anbernic RG ARC-S

This is the `arc-s` branch of TortOS, part of RikuGame (陸亀, "tortoise"),
a port of TortOS, diatom and plastron to the Anbernic RG ARC-S. It adds the
device's file, `src/device/arcs.c` (its panel, buttons, sound, battery,
cable and per-system button maps), `sd/arcs/launch.sh`, the `arcs` payload
in `mk/payload.sh`, and a few small changes to shared code, listed below.
Based on upstream's v2.1.1, and its libretro cores are v2.1.1's own.

Why the ARC-S code is the way it is, with the measurements and sources behind
each choice, is in [DECISIONS.md](DECISIONS.md).

## Our own design, where it differs from upstream's

Eric has a clear vision for TortOS, and some of ours differ from it on
purpose. Where they do, we diverge, but in our own files behind small
marked hooks (comments starting `RikuGame:`), never by rewriting his screens
in place, so his changes keep merging. Upstream comes in by merge.

| What | Ours | Hooks in upstream's files |
|---|---|---|
| The TortOS menu (top shelf) | Grouped: Over The Hare (or Down To The Wire, as upstream), Wi-Fi, Bluetooth, then Sound, User Interface, Accounts, Library, Settings, About, each opening its rows in the same menu; a group with one row shows that row instead. Cheevos is labelled RetroAchievements, Controls Button Guide, UI Theme and UI Direction Theme and Direction; HDMI is under Settings. `src/rikugame_menu.c` | `sys_menu_tortos_rows` and `sys_menu_build` (`src/sys_menu.c`), `sysmenu_key` and `tortos_menu_for`'s return value (`src/main.c`), the menu-check link (`Makefile`) |
| The system menu (a console's shelf) | Sort By, Display > (the in-game Display screen over the shelf, saved for the next game, nothing sent), Controllers > (the 4-player adapter, below, over the shelf; on shelves that have one), Box Art, Rescan Folder, then Games and Core as one quiet line, "245 games · mGBA", the core by its usual name. Favorites' and Muse's menus stay upstream's. `src/rikugame_menu.c` | `sys_menu_system_rows` and `sys_menu_build` (`src/sys_menu.c`); `sysmenu_key`'s Display, `menu_shelf_width`'s Sort By row, and `display_screen`'s shelf mode (`g_ds_live`: no SETDISPLAY, SETOPT or rect wait; the shelf as backdrop) (`src/main.c`); `check-menus` (`tools/menu-check.c`) |
| Crops and the Game Boy's Palette | In Display, from each core's options at the shipped commit (and diatom's own Video Signal for the 32X and PC Engine, `rikugame_ntsc`, blargg's filters; HDMI starts on S-Video for the 32X, Composite for the PC Engine): SNES Crop Overscan (Off, 8 px, Auto), NES and FDS Crop Overscan (Off, Top & Bottom, All Sides: Nestopia's four Mask Overscan options as one row), Master System Hide Side Borders; the Game Boy's Palette (Off, Auto, GBC, SGB, DMG, Pocket, Light, Swampy Ogre, DMG-GOLD, BGB: Gambatte's colorization with its internal palettes and the TWB64 and PixelShift packs) | `src/rikugame_core_profiles.c` (the cores' option tables, `make check-profiles`), handed over by `src/device/arcs.c`'s `plat_options`; `plat_opt_value`'s `more`, other core options a value sets with it (`src/platform.h`), and `display_screen` writing and sending them (`src/main.c`) |
| Game names | Arcade games named from FinalBurn Neo's dat (`res/names/ARC.txt`, the workspace's `workbench/names/arcade-names.py`), brackets kept; NextUI's `map.txt` in any Roms folder, winning line by line, a leading dot hiding a file; a named game sorts by its name; the generated card sets a name's bracketed part smaller under the rule; box art is looked up by the listed name, in a Box Art run and on Down To The Wire's page (libretro files arcade covers by title, `:` as `_`), and a region inside a longer bracket ("Europe 940520", Euro as Europe) scores as a region. `src/rikugame_names.c` | `scan_all` (`src/main.c`), `lib_scan` both passes and `game_cmp` (`src/library.c`), `sort_by_name` (`src/sort.h`), `card_surface`, `draw_wrapped_n` and the card fonts (`src/ui.c`), `res/names` in `mk/payload.sh`, `check-names` (`Makefile`, `tools/names-check.c`); `want()`, `sysrow.tag`, the lists reloaded per shelf, `REGION_WORD` and the `euro` alias (`src/artscrape.c`), `want()` in the cable page's matching and the lists reloaded in `find_shelf` and the hidden sets left out of `read_roms` and `hareart_wanted`'s count (`src/artscrape.c`, `src/hareart.c`), the scraper checks' link lines and arcade cases (`Makefile`, `tools/artscrape-check.c`) |
| Console Logos card sets | The UI Themes: Console Logos (EU, the default), (JP) and (US), in place of upstream's Plain Jane and Fancy Pants (Bap, 2026-11-08; their files stay for merging, the payload ships neither but Plain Jane's Favorites and Muse cards in each set): Plain Jane's frame with Dan Patrick's logos (credited), `res/cards/logos-*`, the workspace's `shelf-art/cards/genlogocards.py`. `src/rikugame_cards.h` | `CARD_SETS` (`src/cards.h`); `CARDS_DEFAULT` and the upstream sets left out (`src/cards.h`), the payload's cards (`mk/payload.sh`), the card set checks (`tools/menu-check.c`) |
| Rewind's notice | "Rewind 2x" or "Rewind Off" as fast forward's, when Diatom says `REWIND x=N` (MENU+L1, or rewind turning itself off) | `plat_resident_on_rewind` (`src/resident.c`, `src/platform.h`), `on_rewind` and its registration (`src/main.c`) |
| The in-game menu | Continue, Save, Load, Display >, Controllers >, Achievements, Info >, Reset, Quit; Display opens Overlay, Scaling, Shader, the core's options, HDMI Resolution | `src/game_menu.c`, `src/game_menu.h`, `display_screen` and `info_screen` in `src/main.c` |
| External controllers | USB pads on the OTG port and Bluetooth pads, player 1 beside the built-in controls (players 2 to 4 by press-to-claim, below), read through SDL's game controller layer and turned into the built-in pad's keys by position (bottom B, right A); layouts from SDL_GameControllerDB's Linux lines (credited) and our corrections, `res/controllers/`; the Bluetooth scan classic only (no LE lamps and beacons; Xbox Series pads left out); the reconnect loop dials headsets only, never a pad; a pad switched off at the shelf (its Home let go as it goes, or after a hold over 1.5 s) opens no menu, and the shelf says whose went, in red, as the in-game page does | `src/device/arcs_pads.h` and its rules apart from SDL and the files, with the /tmp/arcs-pads* formats, `src/device/arcs_pads_rules.h` (the same files as diatom's in `port/`, where `make check-padrules` tests the rules; `make check-pads` compares them) from `src/device/arcs.c`; `SDL_GAMECONTROLLERCONFIG_FILE` and the reconnect loop's HID skip in `sd/arcs/launch.sh`; `res/controllers` in `mk/payload.sh`; `bt_scan`'s `bredr` (`src/bt.c`); `plat_pad_gone_note` (`src/platform.[ch]`, weak) and `pad_gone_panel` in the shelf's loop (`src/main.c`) |
| Local multiplayer | The in-game Controllers row and page: each player and what plays it, then the pads connected but not yet pressed in a game ("Not joined", as after a reboot), a pad gone shown "(off)" and on the row ("Player 2 off"); Reassign asks each player's controller for Start in turn and resumes with a 3-2-1 countdown; Ext. Cont. Joins As, Player 1 (beside the device's own, the default) or Player 2 (the device alone is player 1), kept on the device, and the pads claim afresh when it changes (2026-11-12; `plat_pads_first`, /tmp/arcs-pads-first); a player's controller going mid-game opens the page, "lost connection" in red, "is back" in green, Continue first, and the game resumes by itself when every one is back | `GM_PADS` and its row (`src/game_menu.[ch]`); the page's decisions and rows in `src/rikugame_controllers.[ch]` (`make check-controllers`, `tools/controllers-check.c`), drawn by `controllers_screen`, with `gm_frame` and the lost check in `game_menu` (`src/main.c`); `menu_style.on_frame` in the menu runner, and a value-less row's colour on its label in `menu_draw_ex` (`src/main.c`); `plat_players*`, `plat_pad_pressed`, `plat_pads_connected`, `plat_pads_unjoined` (`src/platform.[ch]`, weak), the ARC-S's in `src/device/arcs.c` from `arcs_pads.h`; the menu checks (`tools/menu-check.c`) |
| 4-player adapters | On the Controllers page and the shelf's Controllers >, the core's multitap as one row, saved per shelf like Display's options (2026-11-08). SNES and Mega Drive start on Auto (2026-11-10): a game listed in `res/multitap/` by its ROM's CRC32 gets its adapter (the Mega Drive's, Team Player or EA), any other plain pads; the NES's Auto is Nestopia's own database. Sega CD stays manual. Lists made outside the repo from the Nintendo Wiki, Z3RO SoE's GameFAQs list, Sega Retro and libretro-database (credited): NES and FDS 4-Player Adapter (Auto, Four Score, Famicom; Nestopia's own option), SNES Multitap on port 2 (Off, On), Mega Drive and Sega CD 4-Player Adapter (Off, Team Player, EA 4-Way Play), PC Engine Multitap (Off, On; Beetle's), PlayStation Multitap on port 1 (Off, On). Snes9x's and Genesis Plus GX's are libretro port devices, sent as made-up options `rikugame_port<N>=<device>` that diatom turns into `set_controller_port_device` (diatom RIKUGAME.md, Multitaps). No 32X: 40 games (Bap) | the adapter table in `src/rikugame_core_profiles.c`, handed over by `plat_pad_options` (`src/device/arcs.c`; weak in `src/platform.[ch]`); `opt_current` and `opt_step`, shared with the Display screen, and `controllers_screen`'s shelf mode (`src/main.c`); `RG_SM_PADS` (`src/rikugame_menu.[ch]`), `sys_ui.rg_pads` and the rows past `SM_ROWS` (`src/sys_menu.[ch]`); `check-menus` (`tools/menu-check.c`); Auto: `plat_game_starting` (`src/platform.[ch]`, weak), called in `launch()` (`src/main.c`), and `res/multitap` in `mk/payload.sh` |
| 6-button pad | The PC Engine's Avenue Pad 6, a second row under the 4-Player Adapter on the Controllers page (TurboGrafx-16 and -CD): Auto, 2 Buttons, 6 Buttons (2026-11-14). Auto gives a game listed in `res/pad6/` (HuCards by CRC32, CDs by name up to the first " (") the 6-button pad for every player, any other the 2-button one; with it on, the ARC's A B C are III II I and X Y Z IV V VI, as the pad has them. Beetle SuperGrafx patched so a loaded state keeps the chosen pad (`patches/mednafen_supergrafx/0002`), and so a changed multitap or soft-reset option between games no longer writes through a NULL pointer (`0003`). | the row, its Auto and the map in `src/rikugame_core_profiles.c`; `plat_game_starting`, `plat_output_coreopts` and `plat_input_map` (`src/device/arcs.c`); `res/pad6` in `mk/payload.sh`; `check-profiles` (`tools/profiles-check.c`) |
| Display settings per output | Scaling, Shader, Overlay and the Display screen's core options have one value on the panel and another on HDMI (2026-11-10). The panel keeps its own; the TV starts from its defaults: no overlay, Aspect with Scanlines on consoles and arcade, Integer with LCD Grid on handhelds, and each system's core options (NES and FDS Royaltea, Composite, Top & Bottom; Master System Composite, Left border; SNES S-Video, Crop Auto; Mega Drive and Sega CD S-Video; Game Boy BGB; GBC and GBA color correction and blending as listed in `src/device/arcs.c`). A change made on the TV is saved for the TV, under `hdmi.<key>`. The switch happens at the shelf when the cable moves, at a game's start, under a paused game when the in-game menu opens, and when the cable moves during play: Diatom's port pauses the game, this side sends the new screen's settings and resumes it without the menu (2026-11-11; `plat_output_paused`, `/tmp/arcs-settings-output` written by `plat_overlay_apply`, `output_resume`). Controllers and 4-player adapters stay shared. `src/rikugame_output.[ch]`; the keys and HDMI's presets in `src/rikugame_core_profiles.c`, read by `src/device/arcs.c` | `plat_output_key`, `plat_output_default`, `plat_output_coreopts` (`src/platform.[ch]`, weak: none); `display_load`, `display_save`, `gm_cycle_look`, `opt_current`, `opt_step`, `screen_moved`, `output_resend` and a second `display_load` after video init (`src/main.c`); the launch list's skip and `coreopt_add` (`src/platform.c`) |

A row upstream adds to the TortOS menu that `src/rikugame_menu.c` doesn't
place shows at the end of Settings, and `make check-menus` fails until it is
placed. Upstream's own menu checks run on the flat menu (`rg_menu_on`
off), ours on the grouped one.

## Changes to shared code

Kept small, so upstream merges stay easy. Each optional hook has a weak
default that leaves the Brick and the GKD Pixel 2 as they were. Everything
else on this branch is the ARC-S's own: `src/device/arcs.c`,
`sd/arcs/launch.sh` and this file.

The shared files touched, against upstream, and why (`git diff
v2.1.1 --stat` lists these, with the three above):

| File | What changed |
|---|---|
| `src/platform.h`, `src/platform.c`, `src/main.c` (more) | `plat_pause_screen` and `plat_pause_sides`, weak, default none: the in-game menu draws that screen behind itself (its 4:3 middle when wider), and the device the sides around it; else the core's frame in the game's rect |
| `src/game_menu.h`, `src/game_menu.c`, `src/main.c`, `src/platform.h`, `src/platform.c` (more) | the in-game Info row and screen (core, TortOS version, build date, memory, battery); `plat_core_named`, weak, default the system's core name |
| `src/game_menu.h`, `src/game_menu.c`, `src/main.c`, `src/platform.h`, `src/platform.c`, `tools/menu-check.c` (more) | the in-game Display screen (above) and, in it, a device's few core options (`plat_options`, weak, default none: no row), saved as `coreopt.<tag>.<key>` and sent to the paused game; `plat_coreopts_changed` |
| `src/db.c` | default core option for Nestopia on NES and FDS: no composite filter |
| `src/config.h` | `CFG_MAX_SYSTEMS` 20: the ARC-S has more shelves |
| `mk/payload.sh` (more) | the `arcs` payload takes `sd/arcs/systems.cfg` and `vendor/cores-arcs` |
| `src/artscrape.c` | box art catalogs for the ARC-S's extra shelves |
| `mk/payload.sh` | the `arcs` payload, and `bt-alsa.sh` in it, as for the Brick |
| `mk/build-mgba-bridge.sh` | builds on an x86-64 host: GCC's own `gcc-ar` and `gcc-ranlib` for the LTO objects |
| `src/platform.h`, `src/platform.c` | three optional hooks with weak defaults: `plat_input_map`, `plat_hdmi_audio_present`, `plat_display_changed` |
| `src/platform.h`, `src/platform.c` (more) | the optional hooks `plat_looks`, weak default none: the Looks this device draws; `plat_dmode_hidden`, weak default false: display modes it doesn't offer; `plat_look_default`, weak default 0: the Look a system starts on, by tag |
| `src/game_menu.h`, `src/game_menu.c`, `src/main.c`, `tools/menu-check.c` | on the Display screen: `Overlay`, `Scaling` (was `Display`), `Shader` (the Look), in that order; `Shader` left out when the device has no Looks; `Scaling` left out when an overlay sets the rect |
| `src/sys_menu.c`, `src/sys_menu.h`, `src/main.c`, `tools/menu-check.c` | the shelf's `Display Mode` row is `Scaling` too; an `HDMI` row in the TortOS menu under `Audio Channels`, there only when `plat_hdmi_mode_label` offers a choice |
| `src/main.c` (more) | `look.<tag>` in library.db, `send_display`, `gm_cycle_look`, the row's width, the in-game `Overlay` and `HDMI` rows (`plat_overlay_*`, `plat_hdmi_mode_*`), `plat_overlay_apply` in `send_display`, `dmode_step`, `Set by overlay` in `gm_build` and the width |
| `src/resident.c` | sends `plat_input_map(tag, core)` to Diatom in place of `turbo.<TAG>` |
| `src/platform.c` | the core option cache grows with library.db instead of stopping at 48 entries for every system together (an option past them never reached the core while the menu showed it set); `make check-coreopts` |
| `src/bt_menu.h`, `src/bt_menu.c` | the optional hook `plat_bt_on_needs_reboot` (the "at the next boot" wording; likely wrong on the Brick too, and if upstream changes the string the hook goes) |
| `src/audioout.h`, `src/audioout.c`, `tools/audioout-check.c` | the `AOUT_HDMI` destination, below Bluetooth and above the speaker, and its checks |
| `src/keyboard.c` | one block: when the device's screen changes, cancel (MENU), as B deletes here |
| `src/main.c` | HDMI's sound in `aout_now`, `aout_actual` and `aout_apply`, and following the HDMI cable (below) |

Following the cable in `src/main.c`:

- The shelf's loop and `menu_run_body()` ask `plat_display_changed()`
  *before* they poll, and build the screen again (`screen_moved()`). Every
  other screen gets B from the device's `plat_input_poll` while the screen
  has changed, and leaves on it, down to one that can rebuild; that is in
  `src/device/arcs.c`, not here.
- A menu over Muse closes instead (`g_own_textures`, raised around
  `muse_open()`'s screens), as Muse holds its covers as textures. Under the
  in-game menu the menus close back to `game_menu()` (`g_in_game_menu`,
  `g_screen_moved`), which drops the paused frame's texture, rebuilds, and
  opens again, still paused; its preview load moved into that loop.
  `launch()` also rebuilds before the in-game menu when the cable moved
  during the game.
- `screen_moved()` also forgets Muse's cached Now Playing cover
  (`np_forget()`), as no teardown frees it.
- **A pure move, for merges:** the screen teardown and rebuild that
  `launch()` runs around a game without a resident were moved, unchanged,
  into `video_down()` and `video_up()` just above `launch()`. The only edits
  are the indent and `return` becoming `return false` in `video_up()`. An
  upstream change to either block belongs in those functions now.

## Rebuilding the screen

An HDMI cable in or out, or a game run without the resident diatom, tears the
renderer down and builds it again (`video_down` and `video_up` in `src/main.c`).
Anything kept from one screen to the next must be freed in `video_down`, or it
points into a renderer that is gone (the rule, beside `video_down`, is the
reference):

| Kept across screens | Freed by |
|---|---|
| Shelf covers, system cards, the cube's faces; covers being decoded | `free_all_textures`, `texload_bump` |
| Muse's Now Playing cover | `np_forget`, in `video_down` (it was only in the cable's path, so a game without the resident left it pointing at the old renderer) |
| Text cache, glyphs, digits, glow, fonts | `ui_quit` |
| The device's screen texture and the HDMI border around the in-game menu | `plat_video_quit` (`src/device/arcs.c`; the border wasn't freed there before 2026-11-11) |

Only the shelf's loop and the menu runner rebuild; other screens leave on the B
the device sends while the screen has changed, the Controllers page's 3-2-1
resume countdown too (it resumes at once). Not under a screen holding textures: Muse (`g_own_textures`) closes
the menus over it, and the in-game menu (`g_in_game_menu`, `g_screen_moved`)
drops its paused frame, rebuilds and opens again.

## About this project

RikuGame was built with AI assistance throughout: the code, kernel and build
changes were written by AI coding agents (Anthropic's Claude, via Claude
Code), working under my direction. I chose the approach, made the design
decisions, and tested every change on real hardware, but I did not write the
code by hand, and it has not been reviewed line by line by an experienced
developer.

RikuGame is an unofficial personal port. It is not affiliated with or
endorsed by Eric Reinsmidt (TortOS, diatom, plastron), the ROCKNIX team, or
Anbernic. Please don't report RikuGame problems to them; their projects
aren't responsible for changes made here.

## Credits

TortOS is Eric Reinsmidt's (https://github.com/ericreinsmidt/TortOS). The
cores, their authors and licenses are in `THIRD-PARTY-LICENSES.md`; the
RikuGame workspace's `CREDITS.md` credits everything else RikuGame is built
on.

## Cores

`sd/arcs/systems.cfg` and `vendor/cores-arcs` replace upstream's for the ARC-S.
`vendor/` is not in git, as upstream's isn't, and the buildbot keeps only a short
archive, so these hashes record what was shipped; a copy is on the build machine.
The picks are from benchmarks on the device, 2026-11-05 and 06.

| sha256 | Core | Origin |
|--------|------|--------|
| `81dc337b0d55d62e6d20d1a592336cad1be5db5f74133de98af05e0f5473fa14` | nestopia | buildbot, 2026-11, built from f1e02d1 |
| `c8ce1ec5d5c15f238e4cc0e4bf154b6e2937b8b8fd1f498c4376cd81929630c6` | snes9x | buildbot, 2026-11, built from fae2fea |
| `2d01de2610d4f8c3245371758cd3781058066182439f9ae893b28088dc6d2680` | gambatte | buildbot, 2026-11, built from 77f2567 |
| `810f5afe5b91d486ae6129772eb6474f016dde0b486a25c21e98e5d7d45c8a22` | mgba | TortOS v2.1.1 |
| `33b694f2240068565057f0f96fd1b7aaba05f5a5252e5d2e4f9804fb9f3cf73d` | genesis_plus_gx | TortOS v2.1.1 |
| `b8fb0ae8ce8ae7677c6898d7e5adb484de6d1ebe014ea34e6183db552420327b` | mednafen_ngp | TortOS v2.1.1 (RACE dropped: its save states leave the sound CPU off) |
| `d0956ac7138ba4f8e5e849d4bd8c544f27108c17a03ea4944e56cc04a9c8028e` | picodrive | buildbot, 2026-11, built from 1890c29 |
| `410c80496d83f9fa22b2f4544af25f20e4e9e975ba13d1d8adb4b9c480a4493c` | mednafen_supergrafx | built here, `mk/build-supergrafx.sh` |
| `089165ed48fc0c210fd103d51d12b6927e8fcd87ce458fa87960fa7a93e44a24` | pcsx_rearmed | buildbot, 2026-11, built from 7b0e8f8 |
| `8e4c50b5e723ff5d429584e0a3a77578b85f3a08aefcf888a5094a7f867ccbf7` | fbneo | buildbot, 2026-11, built from 384609f |

## Markers

Every change to one of upstream's files carries a `RikuGame` marker: a
`RikuGame:` comment over a block, a trailing `RikuGame` on a changed line, or a
marker line just above lines that can't carry a comment. Files that are wholly
ours carry none. `make check-marks` (part of `make check`) checks this against `origin/main` (`tools/rikugame-marks.py`).
