# RikuGame: TortOS on the Anbernic RG ARC-S

This is the `arc-s` branch of TortOS, part of RikuGame (陸亀, "tortoise"), a
port of TortOS, diatom and plastron to the Anbernic RG ARC-S. It is based on
upstream's v2.2.1.

This file maps where the branch differs from upstream, for merging.
[DECISIONS.md](DECISIONS.md) holds the reasons and measurements behind each
choice.

## How the branch is laid out

- **The device:** `src/device/arcs.c` (panel, buttons, sound, battery, cable,
  button maps), with `arcs_pads.h`, `arcs_pads_rules.h`, `arcs_dac.h` and
  `arcs_shared.h` beside it; `sd/arcs/launch.sh` and `sd/arcs/systems.cfg`.
- **Our own design:** `src/rikugame_*.c`, wholly ours, each reached from
  upstream's code through a small hook.
- **Upstream's files:** every change carries a `RikuGame` marker. Optional
  hooks have weak defaults, most in `src/platform.c`, that leave the Brick
  and the Pixel 2 as they are.

Upstream comes in by merge. Where our design differs from Eric's, it lives in
our own files; his screens are never rewritten in place.

Each feature below says what it does, then its files: **Ours** (wholly ours),
**Hooks** (where upstream's files are touched) and **Checks**.

## Our own design

### The TortOS menu

The top shelf's menu is grouped: Over The Hare (or Down To The Wire), Wi-Fi,
Bluetooth, then Sound, User Interface, Accounts, Library, Settings and About,
each opening its rows in the same menu. A group with one row shows that row.
Renames: Cheevos is RetroAchievements, Controls is Button Guide, UI Theme and
UI Direction are Theme and Direction. HDMI sits under Settings. System Update
and its background check are hidden: the ARC-S image has no updater.
ScreenScraper shows only in a build with its developer pair (`ss_have`);
without it Accounts is RetroAchievements alone.

- **Ours:** `src/rikugame_menu.c`.
- **Hooks:** `sys_menu_tortos_rows` and `sys_menu_build` (`src/sys_menu.c`);
  `sysmenu_key` and `tortos_menu_for` (`src/main.c`); `plat_system_update`
  (`src/platform.h`).
- **Checks:** `make check-menus`. A row upstream adds that
  `rikugame_menu.c` doesn't place shows at the end of Settings, and the check
  fails until it is placed. Upstream's menu checks run on the flat menu,
  ours on the grouped one.

### The system menu

A console's shelf menu: Sort By, Display >, Controllers > (on shelves with a
4-player adapter), Box Art, Rescan Folder, then games and core as one quiet
line ("245 games · mGBA"). Display opens the in-game Display screen over the
shelf; its choices are saved for the next game and nothing is sent.
Favorites' and Muse's menus are upstream's.

- **Ours:** `src/rikugame_menu.c`.
- **Hooks:** `sys_menu_system_rows` and `sys_menu_build` (`src/sys_menu.c`);
  in `src/main.c`, `sysmenu_key`, `menu_shelf_width`, and `display_screen`'s
  shelf mode (`g_ds_live`: no SETDISPLAY, SETOPT or rect wait).
- **Checks:** `make check-menus` (the rows).

### The in-game menu

Continue, Save State, Load State, Quick Save, Disc (a game on several
discs), Display >, Controllers >, Achievements, Info >, Reset Game, Quit
Game. Display opens Overlay, Scaling, Shader, the core's options and HDMI
Resolution. Info shows the core, TortOS's version, the build date, memory
and battery, with the Performance and Record rows. The menu draws the game's
screen behind itself, overlay and shader included.

- **Ours:** none.
- **Hooks:** `src/game_menu.[ch]`; `display_screen`, `info_screen`,
  `gm_build`, `gm_cycle_look` and `draw_paused_frame` (`src/main.c`);
  `plat_pause_screen`, `plat_pause_sides`, `plat_core_named`, `plat_looks`,
  `plat_look_default`, `plat_dmode_hidden`, `plat_overlay_*`,
  `plat_hdmi_mode_*` (`src/platform.h`).
- **Checks:** `make check-menus` (the rows and their order).

### Overlays

The Display screen's Overlay row lists the PNGs in `Overlays/<TAG>` on the
panel and in `Overlays/HDMI/<TAG>` on HDMI, a choice kept for each. A shelf
without a folder of its own takes its console's: the Famicom Disk System the
NES's, the TurboGrafx-CD the TurboGrafx-16's, the Sega CD, 32X,
PlayStation, Saturn and Arcade the Mega Drive's, and the ST-V the Arcade's.
On the panel an overlay is on until chosen otherwise (the first by name that
is not Int., Glow or Dark Grey); on HDMI, none until chosen. diatom is told
the game's rect in `/tmp/arcs-bezel` and `/tmp/arcs-bezel-hdmi`.

- **Ours:** `overlays_folder` and the overlay lists (`src/device/arcs.c`);
  `BEZEL_FILE` and `BEZEL_HDMI_FILE` (`src/device/arcs_shared.h`).
- **Hooks:** `plat_overlay_label`, `plat_overlay_widest`,
  `plat_overlay_step` and `plat_overlay_apply` (`src/platform.h`), and the
  Overlay row in `display_screen` (`src/main.c`).
- **Checks:** none.

### Core options in Display

Crops, the Game Boy's palette and the NTSC look, from each core's options at
the shipped commit:

- SNES Crop Overscan (Off, 8 px, Auto);
- NES and FDS Crop Overscan (Off, Top & Bottom, All Sides: Nestopia's four
  Mask Overscan options as one row);
- Master System Hide Side Borders;
- Game Boy Palette (Off, Auto, GBC, SGB, DMG, Pocket, Light, Swampy Ogre,
  DMG-GOLD, BGB: Gambatte's colorization and its palette packs);
- Video Signal for the 32X, PC Engine, PlayStation and Saturn, drawn by
  diatom (`rikugame_ntsc`);
- Saturn Deinterlacing (Weave, Bob: Yabanjin's `yabanjin_deinterlace`).

A value can set other options with it (`plat_opt_value`'s `more`).

- **Ours:** `src/rikugame_core_profiles.c` (every core's option tables).
- **Hooks:** `plat_options` and `plat_opt_value` (`src/platform.h`), handed
  over by `src/device/arcs.c`; `display_screen`, `opt_current` and
  `opt_step` (`src/main.c`).
- **Checks:** `make check-profiles`, against `sd/arcs/systems.cfg`.

### Display settings per output

Scaling, Shader, Overlay and the Display screen's core options have one value
on the panel and another on HDMI, saved under `hdmi.<key>`. The TV starts
from its own defaults: no overlay; Aspect with Scanlines on consoles and
arcade; Integer with LCD Grid on handhelds; each system's core options as
listed in `src/rikugame_core_profiles.c`. Controllers and 4-player adapters
are shared by both.

The switch happens at the shelf when the cable moves, at a game's start, when
the in-game menu opens, and when the cable moves during play: diatom's port
pauses the game, the launcher sends the new screen's settings and resumes it
without the menu (`/tmp/arcs-settings-output`).

- **Ours:** `src/rikugame_output.[ch]`; the HDMI defaults in
  `src/rikugame_core_profiles.c`.
- **Hooks:** `plat_output_key`, `plat_output_default`, `plat_output_coreopts`,
  `plat_output_paused` (`src/platform.h`); in `src/main.c`, `display_load`,
  `display_save`, `gm_cycle_look`, `opt_current`, `opt_step`,
  `screen_moved`, `output_resend` and `output_resume`; the launch list's
  per-output options in `coreopt_add` (`src/platform.c`).
- **Checks:** `make check-profiles` (the HDMI defaults' rows).

### Game names

Arcade games are named from FinalBurn Neo's dat (`res/names/ARC.txt`, made by
the workspace's `workbench/names/arcade-names.py`), and ST-V games from
Mednafen 1.32.1's game table, as Yabanjin's ST-V port carries it
(`res/names/STV.txt`, made by `workbench/names/stv-names.py`); brackets are
kept. A NextUI `map.txt` in any Roms folder wins line by line, and a leading
dot hides a file. A named game sorts by its name. The generated card sets a
name's bracketed part smaller, under the rule. Box art is looked up by the
listed name, in a Box Art run and on Down To The Wire's page.

- **Ours:** `src/rikugame_names.[ch]`; `res/names/`.
- **Hooks:** `scan_all` (`src/main.c`); `lib_scan` and `game_cmp`
  (`src/library.c`); `sort_by_name` (`src/sort.h`); the card's fonts and
  `draw_wrapped_n` (`src/ui.c`); `want()`, the per-shelf lists, `REGION_WORD`
  and the `euro` alias (`src/artscrape.c`); the hidden sets and matching in
  `src/hareart.c`; `res/names` in `mk/payload.sh`.
- **Checks:** `make check-names`; arcade cases in `tools/artscrape-check.c`.

### Card sets

The UI themes are Console Logos (EU, the default), (JP) and (US), with Dan
Patrick's logos on Plain Jane's frame. Upstream's Plain Jane and Fancy Pants
stay in the tree for merging, but the payload ships neither. Each set has
Favorites and Muse cards from Turan Kent's icons.

- **Ours:** `src/rikugame_cards.h`; `res/cards/logos-*`, made by the
  workspace's `shelf-art/cards/genlogocards.py`.
- **Hooks:** `CARD_SETS` and the default (`src/cards.h`); the payload's cards
  (`mk/payload.sh`).
- **Checks:** the card-set checks in `tools/menu-check.c` (`make
  check-menus`).

### External controllers

USB pads on the OTG port and Bluetooth pads play as player 1 beside the
built-in controls, read through SDL's game controller layer and turned into
the built-in pad's keys by position (bottom B, right A). Layouts come from
SDL_GameControllerDB's Linux lines and our corrections (`res/controllers/`).
The Bluetooth scan is classic only, so LE lamps and beacons stay out of the
list. The reconnect loop dials headsets, never a pad. A pad switched off at
the shelf opens no menu, and the shelf says whose went, in red.

- **Ours:** `src/device/arcs_pads.h` and `arcs_pads_rules.h`, the same files
  as diatom's `port/` copies; `res/controllers/`.
- **Hooks:** `SDL_GAMECONTROLLERCONFIG_FILE` and the reconnect loop's HID
  skip (`sd/arcs/launch.sh`); `res/controllers` in `mk/payload.sh`;
  `bt_scan`'s `bredr` (`src/bt.c`); `plat_pad_gone_note` (`src/platform.h`).
- **Checks:** `make check-pads` (the copies match); `make check-padrules`
  in diatom.

### Local multiplayer

The in-game Controllers page lists each player and what plays it, then the
pads connected but not yet pressed in a game ("Not joined"). A pad gone shows
"(off)". Reassign asks each player's controller for Start in turn and resumes
after a 3-2-1 countdown. Ext. Cont. Joins As picks whether the first external
pad is player 1 (beside the device's own, the default) or player 2 (the
device alone is player 1). A player's controller going mid-game opens the
page ("lost connection" in red, "is back" in green), and the game resumes by
itself when every one is back.

With no external pad, Controllers opens on the built-in controls alone
("Built-in >"), with the shelf's adapter rows.

- **Ours:** `src/rikugame_controllers.[ch]` (the page's decisions and rows).
- **Hooks:** `GM_PADS` and its row (`src/game_menu.[ch]`);
  `controllers_screen`, `game_menu`'s lost check, `menu_style`'s `on_frame` and
  `menu_draw_ex` (`src/main.c`); `plat_players*`, `plat_pad_pressed`,
  `plat_pads_connected`, `plat_pads_unjoined`, `plat_pads_first`
  (`src/platform.h`).
- **Checks:** `make check-controllers`; `make check-menus`.

### 4-player adapters

The core's multitap is one row, 4-Player Adapter, on the Controllers page and
on the shelf's Controllers >, saved per shelf:

- NES and FDS: Auto, Four Score, Famicom (Nestopia's own option).
- SNES: Auto, Off, Multitap (on port 2).
- Mega Drive: Auto, Off, Team Player, EA 4-Way Play.
- Sega CD: the same, without Auto.
- PC Engine: On, Off.
- PlayStation: Off, On (on port 1).
- Saturn: Auto, Off, 6Player (on port 1). Yabanjin decides Auto from the
  disc's boot header, which lists the 6Player for the games that take it.

On SNES and Mega Drive, Auto gives a game listed in `res/multitap/` (by its
ROM's CRC32) its adapter, and any other plain pads. Snes9x's and Genesis Plus
GX's adapters are libretro port devices; they are sent as made-up options,
`rikugame_port<N>=<device>`, which diatom turns into
`set_controller_port_device`.

- **Ours:** the adapter table in `src/rikugame_core_profiles.c`; the lists
  in `res/multitap/`, made by the workspace's `workbench/multitap`, and read
  in `src/device/arcs.c`; the shelf's row, `RG_SM_PADS`
  (`src/rikugame_menu.[ch]`).
- **Hooks:** `plat_pad_options` and `plat_game_starting` (`src/platform.h`);
  `opt_current`, `opt_step`, `controllers_screen`'s shelf mode and `launch`
  (`src/main.c`); `sys_ui`'s `rg_pads` (`src/sys_menu.h`) and our rows past
  upstream's in `sys_menu_build` (`src/sys_menu.c`); `res/multitap` in
  `mk/payload.sh`.
- **Checks:** `make check-profiles` (the adapter table);
  `make check-controllers` (the rows).

### 6-button pad

The PC Engine's Avenue Pad 6, a second row under the 4-Player Adapter on the
TurboGrafx-16 and -CD shelves: Auto, 2 Buttons, 6 Buttons. Auto gives a game
listed in `res/pad6/` (HuCards by CRC32, CDs by name) the 6-button pad.
With it on, the ARC's A B C are III II I and X Y Z are IV V VI.

Beetle SuperGrafx carries two patches for it (`patches/mednafen_supergrafx/`):
a loaded state keeps the chosen pad (`0002`), and a multitap or soft-reset
option changed between games doesn't write through a NULL pointer (`0003`).

- **Ours:** the row, its Auto and the map in `src/rikugame_core_profiles.c`;
  `res/pad6/`, read in `src/device/arcs.c`; the patches.
- **Hooks:** `plat_game_starting`, `plat_output_coreopts` and
  `plat_input_map` (`src/platform.h`, given by `src/device/arcs.c`);
  `res/pad6` in `mk/payload.sh`.
- **Checks:** `make check-profiles`.

### CPU governor for the Saturn and the ST-V

performance while a Saturn or ST-V game runs (both on Yabanjin); ondemand, as
plastron's S01governor sets it, once the game ends (after a crash too) and for
every other system; and when the launcher starts again later than the boot,
in case it went during such a game.

- **Ours:** `governor_set`, called in `plat_game_starting`;
  `plat_game_ended`; `governor_restore`, called in `plat_settings_init`
  (`src/device/arcs.c`).
- **Hooks:** `plat_game_ended` (`src/platform.[ch]`, called in `src/main.c`
  after `playing_clear`).
- **Checks:** none.

### Hotkeys and quick saves

Fast forward and rewind run while Select+R1 or Select+L1 is held (diatom's
Hotkeys), so their notice ("Fast forward 3x", "Rewind 2x") stays up while
they run and goes when they stop. Select+R2 saves to the current numbered
slot and Select+L2 loads it; MENU+Left and MENU+Right move the slot, with
its number and when it was saved, or Empty. The current slot is the newest
state's when a game starts, slot 1 when there is none, and follows a save
or load from the menu. The in-game menu's Quick Save row, under Load State,
is Same Slot (save over the current one) or Next Slot (the slot after it
when it holds a state, wrapping after the last). A quick save writes its
frame beside its state, as the menu's do. The Button Guide's "In a game"
page (About > Button Guide) names Select's hotkeys and MENU with the d-pad on
the ARC-S.

- **Ours:** `src/rikugame_quicksave.[ch]`, `src/rikugame_controls.[ch]`,
  `tools/rikugame-quick-check.c`.
- **Hooks:** `plat_resident_on_rewind` and `plat_resident_on_quick`
  (`src/resident.c`, `src/platform.h`: HOTKEY, SAVED, LOADED and ERROR lines);
  in `src/main.c`, `held_notice` under `on_speed` and `on_rewind`,
  `rg_quick_begin_slots` at a game's launch (from `slot_state_path` for
  slots 1 and 2), `rg_quick_used` after the menu's save
  or load, the Quick Save row in `gm_key` and `gm_build`; `GM_QUICK` and
  `gm_ui.quick` (`src/game_menu.[ch]`); `ctl_set_game_page`
  (`src/controls.[ch]`), set in `plat_settings_init` (`src/device/arcs.c`).
- **Checks:** `make check-quick` (a quick save writes the menu's own slot
  file, and none when the slots are named another way), `make check-menus`
  (the row), `make check-controls` (`tools/controls-check.c`: the ARC-S's
  page).

### The performance overlay's choices

Diatom's ARC-S port draws the overlay; TortOS keeps its level (Off, FPS,
Graph, Full) and whether games are recorded, on the device, and passes them
with the game's name in `/tmp/arcs-perf` (`PERF_FILE`) before each game and
on every change. The in-game Info page has Performance and Record rows;
MENU+Up and MENU+Down step the level during a game, with a notice.

- **Ours:** `src/rikugame_perf.[ch]`; the overlay's face,
  `res/fonts/FiraSans-Regular.ttf` with `res/fonts/FiraSans-OFL.txt`, copied
  beside `menu.ttf` by `mk/payload.sh`; `PERF_FILE` in
  `src/device/arcs_shared.h`; MENU+d-pad on the ARC-S's Controls page
  (`src/rikugame_controls.c`).
- **Hooks:** `plat_perf` and `plat_perf_changed` (`src/platform.[ch]`, weak;
  `src/device/arcs.c`, which writes the file in `plat_game_starting` too);
  `on_hotkey_line` and the Info page's two rows in `src/main.c`.
- **Checks:** `make check-controls` (the page), `check-pads` (the shared file).

### Replays

Diatom records a game's input beside each performance recording (Record on
the in-game Info page) and plays it again when `RUN` carries
`replay=<recording>`. A replay is requested from outside: a benchmark writes
the recording's path, without an extension, to `/tmp/arcs-replay-request`
(`REPLAY_REQUEST_FILE`). At the shelf TortOS takes the request (looked for
twice a second), removes the file, reads the recording's head for its core,
game and shelf, and starts that game as a replay: no state to resume or
leave, no picture, no achievements, no quick saves, no disc kept as the one
last in, no Play Activity session, no Auto Off, and no in-game menu, so MENU
ends it. The shelf comes back when diatom ends the game at the recording's
end. Over The Hare's Performance page marks a replay's recording and says
how its pictures compared with the recording's.

- **Ours:** `src/rikugame_replay.[ch]` (the request, the head's fields);
  `REPLAY_REQUEST_FILE` in `src/device/arcs_shared.h`;
  `tools/rikugame-replay-check.c`.
- **Hooks:** `plat_replay_request` (`src/platform.[ch]`, weak;
  `src/device/arcs.c`); `replay_launch` and the request taken in the shelf's
  loop (`src/main.c`), with `rg_discs_forget` (`src/rikugame_discs.h`);
  `plat_resident_replay` and `replay=` on `RUN` (`src/resident.c`,
  `src/platform.h`); `replay_of` in `summary_json`
  (`src/rikugame_web.c`) and the page's script (`res/web/rikugame.js`).
- **Checks:** `make check-replay` (a request taken once, the head read, a
  missing, foreign or short recording and a core that is a path refused);
  `make check-web` (a replay's summary); `check-pads` (the shared file).

### The disc mark

Diatom's ARC-S port shows a small turning disc in the bottom-right corner
while a CD game reads, and on the Famicom Disk System a flickering yellow
card with the side in the drive, so a load doesn't look like a stopped game.
Where the shelf's core reports its drive (libretro's LED 1), the Display
page has a Disc Access row (On by default), one setting for all those
shelves; TortOS passes the mark to show, or none, in `/tmp/arcs-disc`
(`DISC_FILE`) before each game and on a change. Each core reports data reads
by our patch, built by its script: Beetle SuperGrafx
(`patches/mednafen_supergrafx/0004-report-cd-reads-on-led-1.patch`, the
TurboGrafx-16 and -CD shelves), Nestopia (`patches/nestopia`, with the disk
and side on LED 2), Genesis Plus GX (`patches/genesis_plus_gx`, the Sega
CD) and PCSX ReARMed (`patches/pcsx_rearmed`, the PlayStation); Yabanjin
reports its own (the Saturn).

- **Ours:** the cores that report it, `rg_core_disc_mark` in
  `src/rikugame_core_profiles.c`; `DISC_FILE` in
  `src/device/arcs_shared.h`; the patches.
- **Hooks:** `plat_disc_mark`, `plat_disc_access` and `plat_disc_access_set`
  (`src/platform.[ch]`, weak; `src/device/arcs.c`, which writes the file in
  `plat_game_starting`, given the core); the Display page's `DS_DISC` row in
  `src/main.c`.
- **Checks:** `make check-profiles` (the shelves that have it, none on the
  NES or Genesis shelves whose cores are the same).

### RetroAchievements for FDS and Arcade

Hashed by rcheevos' rules: an FDS image without its 16-byte fwNES header, an
arcade set by the MD5 of its file name.

- **Ours:** none.
- **Hooks:** the FDS and ARC rules in `src/rahash.c` and, for the host
  tools, `tools/ra-check.py`.
- **Checks:** `make check-rahash` (`tools/rahash-check.py`: an FDS header
  skipped, an arcade set hashed by its name).

### Games on several discs

A shelf that takes `.m3u` gets a playlist for every game whose discs sit
loose as "<name> (Disc N)", two discs or more, at its top level or in a
game's own folder: "<name>.m3u", the best image a disc (a .chd before a
.cue), written once, never over one there and never for discs a playlist
already lists. A disc that comes later joins its game's playlist while the
playlist holds nothing but that game's discs, one a line, as it was written;
any other is the player's and stays. The first time, the lowest disc's
battery save (`Saves/<disc>.srm`) and cover are copied to the playlist's
name, as the core names a save after the file it loads. A disc a playlist
lists, and every "(Disc N)" of a game with "<name>.m3u", is not a game of
its own, on the shelf and in box art runs. In a game the in-game menu's
Disc row (under Quick Save, only for a game on several discs) shows "2 of
4": Left and Right choose, A puts the chosen disc in, A on the disc in
chooses the next. The disc last in is kept a game
(`rgdisc.<tag><TAB><file>` in library.db) and the game starts on it next
time. The TurboGrafx-CD and Sega CD shelves take `.m3u` as the
PlayStation's and the Saturn's do.

- **Ours:** `src/rikugame_discs.[ch]`; `sd/arcs/systems.cfg`'s extensions.
- **Hooks:** `rg_discs_prepare` before a shelf is read and `rg_discs_listed`
  in its first pass, in `src/library.c` (both weak); `rg_discs_listed` in
  `src/artscrape.c`'s `read_roms` (weak); `DISCS` to `plat_resident_on_quick`
  in `src/resident.c`; `rg_discs_line` in `on_hotkey_line`, `rg_discs_label`
  in `gm_build` and the Disc row's keys in `gm_key` (`src/main.c`);
  `GM_DISC` and the rows' order (`gm_bufs.row`) in `src/game_menu.[ch]`;
  `rg_discs_starting` in `plat_game_starting` (`src/device/arcs.c`).
- **Checks:** `make check-discs` (`tools/rikugame-discs-check.c`: names, the
  playlists written and not, a later disc joining one, saves and covers, the
  shelf, the disc kept and sent and not a replay's, the Disc row);
  `make check-menus` (the row under Quick Save, and every position its row).

### Play Activity and Performance

Over The Hare (and Down To The Wire, the same page) has two tabs beside
Files. Play Activity: the play sessions in library.db by day, game and shelf,
Today first and the games first, each with its box art, a MobyGames search,
its RetroAchievements set (earned, waiting to sync, the day each was earned,
the badges) and the time charts; then a RetroAchievements summary and notes.
Performance: the overlay's recordings in `.userdata/arcs/perf` by day, a
verdict each, charts and notes for one, and its CSVs to download. The page
draws everything; the device answers `/api/rg/` with rows, behind the PIN.
Games are named as the shelf names them (`res/names/<TAG>.txt`, then the
folder's `map.txt`); a session of a shelf that `systems.cfg` doesn't list
still counts.

- **Ours:** `src/rikugame_web.[ch]` (the routes, the unlock times as
  `rgchv.<game>.<id>` rows in library.db), `res/web/rikugame.js`,
  `res/web/rikugame.css`.
- **Hooks:** `rg_web_route` in `src/hare.c`'s `on_request` after the session
  check (weak, so hare-check links without it); `rg_web_unlocked` in
  `src/main.c`'s `on_cheevo_unlocked`; the stylesheet and script in
  `res/web/index.html` (carried into `wire.html` by `mk/payload.sh`); badge
  lines `#b<TAB>id<TAB>badge` in `src/rafetch.c` and `tools/ra-sets.py`,
  which TortOS's and diatom's readers skip as any other `#` line.
- **Checks:** `make check-web` (`tools/rikugame-web-check.c`: every route
  behind the PIN, the JSON, the names, art and recordings served from their
  own folders only).

### USB DAC

A USB sound card is the DAC when it is the first from card 2 up with a
playback device that isn't a connected pad's (a pad's vendor and product
from SDL's GUID): a DualShock 4 by cable is a sound card too. A card counts
2 s after it appears, once the pads have been looked for, and only card 2 is
routed (plastron's `pcm.usb`). The DAC is a fourth output, `usb`, with its
own level and software volume.

- **Ours:** `src/device/arcs_dac.h` (`arcs_dac_pick`), used by
  `dac_card` in `src/device/arcs.c`.
- **Hooks:** none.
- **Checks:** `make check-dac` (`tools/dac-check.c`: the pick on made-up
  cards and pads).

### Shared with diatom

`src/device/arcs_shared.h` holds what TortOS and diatom's ARC-S port must
agree on: the volume windows, the backlight's rungs, the `/tmp` files
between them and their formats, the levels file, the HDMI cable's debounce
and the HDMI mode picked. Text files in `/tmp` are written whole
(`arcs_write_whole`).

- **Ours:** `src/device/arcs_shared.h`, the same file as diatom's
  `port/arcs_shared.h`.
- **Hooks:** none.
- **Checks:** `make check-pads` (the copies match); `make check-shared` in
  diatom.

## Other changes to upstream's files

| File | Change |
|---|---|
| `src/config.h` | `CFG_MAX_SYSTEMS` 24: nineteen shelves, plus Favorites and Muse |
| `src/db.c` | Nestopia without its composite filter; PicoDrive's and PCSX ReARMed's frameskip on auto |
| `src/resident.c` | sends `plat_input_map(tag, core)` to diatom in place of `turbo.<TAG>` |
| `src/platform.c` | the core option cache grows with library.db; `make check-coreopts` |
| `src/audioout.[ch]` | `AOUT_HDMI`, between Bluetooth and the speaker in both policies; `tools/audioout-check.c` |
| `src/main.c` | HDMI's sound in `aout_now`, `aout_actual` and `aout_apply` |
| `src/bt_menu.[ch]` | `plat_bt_on_needs_reboot`: the "at the next boot" wording is the device's to choose |
| `src/keyboard.c` | a screen change cancels the keyboard, as MENU does |
| `src/artscrape.c` | box art catalogs for the extra shelves |
| `mk/payload.sh` | the `arcs` payload: its `systems.cfg`, `vendor/cores-arcs`, `bt-alsa.sh` |
| `mk/build-mgba-bridge.sh` | builds on an x86-64 host: GCC's `gcc-ar` and `gcc-ranlib` for the LTO objects |
| `mk/cross.mk`, `Makefile` | the `arcs` target and our checks |
| `README.md` | RikuGame's banner at the top and its "RikuGame: plans and known issues" section at the end |
| `THIRD-PARTY-LICENSES.md` | the ARC-S's cores, card sets and name lists in a section of their own; Fira Sans, the controller layouts and the adapter and pad lists under Files TortOS carries |

## Following the HDMI cable

An HDMI cable in or out rebuilds the screen. In `src/main.c`:

- The shelf's loop and `menu_run_body()` ask `plat_display_changed()` before
  they poll, and rebuild (`screen_moved()`). Every other screen gets B from
  the device while the screen has changed, and backs out to one that can
  rebuild.
- A menu over Muse closes instead (`g_own_textures`), as Muse holds its
  covers as textures.
- Under the in-game menu, the menus close back to `game_menu()`
  (`g_in_game_menu`, `g_screen_moved`), which drops the paused frame's
  texture, rebuilds and opens again, still paused.
- `launch()` rebuilds before the in-game menu when the cable moved during
  the game.

The teardown and rebuild that `launch()` runs around a game without the
resident diatom live in `video_down()` and `video_up()`, upstream's blocks
as they were; an upstream change to those blocks belongs in those functions.

Anything kept from one screen to the next is freed in `video_down`, or it
points into a renderer that is gone:

| Kept across screens | Freed by |
|---|---|
| Shelf covers, system cards, the cube's faces; covers being decoded | `free_all_textures`, `texload_bump` |
| Muse's Now Playing cover | `np_forget` |
| Text cache, glyphs, digits, glow, fonts | `ui_quit` |
| The device's screen texture; the HDMI border around the in-game menu | `plat_video_quit` (`src/device/arcs.c`) |

- **Ours:** `plat_display_changed` and `plat_video_quit` in
  `src/device/arcs.c`.
- **Hooks:** `plat_display_changed` (`src/platform.h`, its weak default in
  `src/platform.c`); in `src/main.c`, `screen_moved`, `video_down`,
  `video_up`, `g_own_textures`, `g_in_game_menu`, `g_screen_moved` and the
  checks above.
- **Checks:** none.

## Cores

`sd/arcs/systems.cfg` and `vendor/cores-arcs` replace upstream's for the
ARC-S. `vendor/` is not in git, as upstream's isn't, and the buildbot keeps
only a short archive, so these hashes record what ships.

| sha256 | Core | Origin |
|--------|------|--------|
| `1aca26d544248a27b2e524eccdf480e97a5e4a800a1ed5e9a3e9878f7b17c59b` | nestopia | built here, `mk/build-nestopia.sh`, with `patches/nestopia/` |
| `c8ce1ec5d5c15f238e4cc0e4bf154b6e2937b8b8fd1f498c4376cd81929630c6` | snes9x | buildbot, built from fae2fea |
| `2d01de2610d4f8c3245371758cd3781058066182439f9ae893b28088dc6d2680` | gambatte | buildbot, built from 77f2567 |
| `810f5afe5b91d486ae6129772eb6474f016dde0b486a25c21e98e5d7d45c8a22` | mgba | TortOS v2.1.1 |
| `db024c2b09f4aad67b107e2a8e80e11a0585f68c85b362b4728b362810e2a460` | genesis_plus_gx | built here, `mk/build-genesis_plus_gx.sh`, with `patches/genesis_plus_gx/` |
| `b8fb0ae8ce8ae7677c6898d7e5adb484de6d1ebe014ea34e6183db552420327b` | mednafen_ngp | TortOS v2.1.1 |
| `d0956ac7138ba4f8e5e849d4bd8c544f27108c17a03ea4944e56cc04a9c8028e` | picodrive | buildbot, built from 1890c29 |
| `2c980415ccf66ba47526a1be5c9b6ba19786f1753532f2ecdc49198ecf0ca179` | mednafen_supergrafx | built here, `mk/build-supergrafx.sh`, with `patches/mednafen_supergrafx/` |
| `09fdb82dcf633a67618e79cbab6f8734ca94ea9ad32a9f5eedf72a282273d286` | pcsx_rearmed | built here, `mk/build-pcsx_rearmed.sh`, with `patches/pcsx_rearmed/` |
| `8e4c50b5e723ff5d429584e0a3a77578b85f3a08aefcf888a5094a7f867ccbf7` | fbneo | buildbot, built from 384609f |
| `22f8bfbb352df7ad0ac78059f302501655497841dad28784a23d23d6d8391576` | yabanjin | RikuGame's own, v0.5.3 (e2dfc325) of github.com/PitiBatou/yabanjin, PGO+LTO on the profile from 95379c01's training run (the two commits differ only in the version string) |
| `22f8bfbb352df7ad0ac78059f302501655497841dad28784a23d23d6d8391576` | yabanjin_stv | The same file as `yabanjin` (v0.5.3, e2dfc325), which carries the ST-V port |

Beetle SuperGrafx's
`patches/mednafen_supergrafx/0001-reset-sound-rate-on-unload.patch` resets
its sound rate when a game is unloaded, so a CD game after a HuCard in the
resident core doesn't read through a null pointer.

- **Ours:** `sd/arcs/systems.cfg`; `mk/build-nestopia.sh`,
  `mk/build-genesis_plus_gx.sh`, `mk/build-supergrafx.sh`,
  `mk/build-pcsx_rearmed.sh`; `patches/`.
- **Hooks:** `vendor/cores-arcs` in `mk/payload.sh`.
- **Checks:** `make check-profiles` (a profile for every row of
  `sd/arcs/systems.cfg`).

## Markers

Every change to one of upstream's code files carries a `RikuGame` marker: a
`RikuGame:` comment over a block, a trailing `RikuGame` on a changed line, or
a marker line just above lines that can't carry a comment. Files wholly ours
carry none.

- **Ours:** `tools/rikugame-marks.py`.
- **Hooks:** none.
- **Checks:** `make check-marks` (part of `make check`) runs it against the
  merge base with `origin/main`.

## About this project

RikuGame is built with AI assistance throughout: the code, kernel and build
changes are written by AI coding agents under the maintainer's direction.
The maintainer chooses the approach, makes the design decisions and tests
every change on real hardware, but does not write the code by hand, and no
experienced developer has read it line by line.

RikuGame is an unofficial personal port. It is not affiliated with or
endorsed by Eric Reinsmidt (TortOS, diatom, plastron), the ROCKNIX team, or
Anbernic. Please don't report RikuGame problems to them; their projects
aren't responsible for changes made here.

## Credits

TortOS is Eric Reinsmidt's (https://github.com/ericreinsmidt/TortOS). The
cores, their licenses and sources are in `THIRD-PARTY-LICENSES.md`;
`CREDITS.md` credits their authors and everything else RikuGame is built on.
