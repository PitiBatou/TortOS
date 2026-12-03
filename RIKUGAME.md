# RikuGame: TortOS on the Anbernic RG ARC-S

This is the `arc-s` branch of TortOS. It is part of RikuGame
("ree-koo-gah-meh", リクガメ, Japanese for "tortoise"), a port of TortOS, diatom
and plastron to the Anbernic RG ARC-S. The branch is based on upstream's
v2.2.1.

This file maps where the branch differs from upstream. It is a guide for
merging. [DECISIONS.md](DECISIONS.md) holds the reasons and measurements
behind each choice.

## How the branch is laid out

- **The device:** `src/device/arcs.c` covers the panel, buttons, sound,
  battery, cable and button maps. Beside it are `arcs_pads.h`,
  `arcs_pads_rules.h`, `arcs_dac.h` and `arcs_shared.h`. The card's files
  are `sd/arcs/launch.sh` and `sd/arcs/systems.cfg`.
- **Our own design:** `src/rikugame_*.c`. These files are wholly ours.
  Upstream's code reaches each one through a small hook.
- **Upstream's files:** every change carries a `RikuGame` marker. Optional
  hooks have weak defaults, most of them in `src/platform.c`. The defaults
  leave the Brick and the Pixel 2 as they are.

Upstream comes in by merge. Where our design differs from Eric's, it lives in
our own files. His screens are never rewritten in place.

Each feature below says what it does, then lists its files:

- **Ours:** files that are wholly ours.
- **Hooks:** where upstream's files are touched.
- **Checks:** the checks that cover it.

## Our own design

### The TortOS menu

The top shelf's menu is grouped. Its rows, in order:

- Over The Hare (or Down To The Wire), Wi-Fi and Bluetooth;
- then the groups: Sound, User Interface, Accounts, Library, Settings and
  About.

A group opens its rows in the same menu. A group with one row shows that row
instead.

Some rows have other names than upstream's:

- Cheevos is RetroAchievements.
- Controls is Button Guide.
- UI Theme and UI Direction are Theme and Direction.

HDMI sits under Settings. System Update and its background check are hidden,
because the ARC-S image has no updater. ScreenScraper shows only in a build
with its developer pair (`ss_have`). Without it, Accounts is
RetroAchievements alone.

- **Ours:** `src/rikugame_menu.c`.
- **Hooks:**
  - `src/sys_menu.c`: `sys_menu_tortos_rows` and `sys_menu_build`.
  - `src/main.c`: `sysmenu_key` and `tortos_menu_for`.
  - `src/platform.h`: `plat_system_update`.
- **Checks:** `make check-menus`. A row that upstream adds and
  `rikugame_menu.c` doesn't place shows at the end of Settings. The check
  fails until the row is placed. Upstream's menu checks run on the flat
  menu, and ours run on the grouped one.

### The system menu

This is a console's shelf menu. Its rows, in order:

- Sort By;
- Display >;
- Controllers >, on shelves with a 4-player adapter;
- Box Art;
- Rescan Folder;
- the number of games and the core, as one quiet line ("245 games · mGBA").

Display opens the in-game Display screen over the shelf. Its choices are
saved for the next game, and nothing is sent. The menus of Favorites and
Muse are upstream's.

- **Ours:** `src/rikugame_menu.c`.
- **Hooks:**
  - `src/sys_menu.c`: `sys_menu_system_rows` and `sys_menu_build`.
  - `src/main.c`: `sysmenu_key`, `menu_shelf_width`, and the shelf mode of
    `display_screen`. In that mode (`g_ds_live`) there is no SETDISPLAY, no
    SETOPT and no rect wait.
- **Checks:** `make check-menus` checks the rows.

### The in-game menu

Its rows, in order:

- Continue;
- Save State;
- Load State;
- Quick Save;
- Disc, for a game on several discs;
- Display >;
- Controllers >;
- Achievements;
- Info >;
- Reset Game;
- Quit Game.

Display opens Overlay, Scaling, Shader, the core's options and HDMI
Resolution. Info shows the core, TortOS's version, the build date, memory
and battery. It also has the Performance and Record rows. The menu draws the
game's screen behind itself, with its overlay and shader.

- **Ours:** none.
- **Hooks:**
  - `src/game_menu.[ch]`.
  - `src/main.c`: `display_screen`, `info_screen`, `gm_build`,
    `gm_cycle_look` and `draw_paused_frame`.
  - `src/platform.h`: `plat_pause_screen`, `plat_pause_sides`,
    `plat_core_named`, `plat_looks`, `plat_look_default`,
    `plat_dmode_hidden`, `plat_overlay_*` and `plat_hdmi_mode_*`.
- **Checks:** `make check-menus` checks the rows and their order.

### Overlays

The Display screen's Overlay row lists PNG files. On the panel they come
from `Overlays/<TAG>`. On HDMI they come from `Overlays/HDMI/<TAG>`. Each
output keeps its own choice.

A shelf without a folder of its own takes its console's folder:

- The Famicom Disk System takes the NES's.
- The TurboGrafx-CD takes the TurboGrafx-16's.
- The Sega CD, 32X, PlayStation, Saturn and Arcade take the Mega Drive's.
- The ST-V takes the Arcade's.

On the panel, an overlay is on until the player chooses otherwise. It is the
first one by name that is not Int., Glow or Dark Grey. On HDMI there is no
overlay until the player chooses one.

TortOS tells diatom the game's rect in `/tmp/arcs-bezel` and
`/tmp/arcs-bezel-hdmi`.

- **Ours:**
  - `src/device/arcs.c`: `overlays_folder` and the overlay lists.
  - `src/device/arcs_shared.h`: `BEZEL_FILE` and `BEZEL_HDMI_FILE`.
- **Hooks:**
  - `src/platform.h`: `plat_overlay_label`, `plat_overlay_widest`,
    `plat_overlay_step` and `plat_overlay_apply`.
  - `src/main.c`: the Overlay row in `display_screen`.
- **Checks:** none.

### Core options in Display

The Display screen shows the same rows in both editions. What diatom can draw
is diatom's, and the cores' own looks are held off (`rg_core_held`), sent
after every stored option on both outputs. What only a core can do is one row
of ours that sets each edition's core option with it:

- **Video Signal:** Off, RF, Composite, S-Video, RGB, Monochrome. It is
  diatom's NTSC look (`rikugame_ntsc`) on every console shelf but the NES's:
  the Master System, Genesis, Sega CD, 32X, SNES, PC Engine, PlayStation and
  Saturn.
- **NES and FDS Video Signal:** Off, Composite, S-Video, RGB, Monochrome, the
  core's own filter (`rikugame_nes_signal`). It needs each pixel's palette
  entry and emphasis bits, which only the core has. armNES's RGB and
  Monochrome come with `patches/armnes`, after blargg's `nes_ntsc` setups.
- **NES and FDS Palette:** Royaltea, CXA2025AS (US), CXA2025AS (JP), Digital
  Prime (`rikugame_nes_palette`), the same colours on both cores. All but
  Royaltea come to armNES with `patches/armnes`, from Nestopia.
- **NES and FDS Crop Overscan:** Off, Top & Bottom, All Sides
  (`rikugame_nes_crop`).
- **SNES Crop Overscan:** Off, On (`rikugame_snes_crop`). Off shows the
  239 lines of a game that draws them, On the usual 224 always.
- **Master System Hide Side Borders.**
- **Game Boy Palette:** Off, Auto, GBC, DMG, Pocket, Light, Swampy Ogre,
  DMG-GOLD, BGB, Frost, Jade, Sunset, Avocado. Auto and GBC colour the game as
  a Game Boy Color does, which is the core's. The others are diatom's
  (`rikugame_palette`), on Gambatte's or armGBA's greys.
- **GBC Color Correction**, on the Game Boy and Game Boy Color shelves, and
  the Advance's **Color Correction**. diatom draws them
  (`rikugame_color_correction`).
- **Interframe Blending** on every handheld: Off, Simple, Smart, LCD Ghosting,
  LCD Ghosting (Fast). diatom draws it (`rikugame_blend`), as mGBA's libretro
  port does.
- **Neo Geo Pocket Palette:** Off, Frost, Jade, Sunset, for its grey games.
  These are Super-Bit-Shader's, drawn by diatom (`rikugame_palette`).
- **Color Correction** for the Neo Geo Pocket Color and the Game Gear: Off,
  On. diatom draws it (`rikugame_color_correction`).
- **Saturn Deinterlacing:** Weave, Bob. This is Yabanjin's
  `yabanjin_deinterlace`.

A value can set other options with it, through the `more` field of
`plat_opt_value`. At start, every saved value sets its `more` options again
where they differ. Once, a choice an earlier release saved under a core's own
key moves to the row that now holds it.

- **Ours:**
  - `src/rikugame_core_profiles.c` holds the option tables, the held options
    and the moved choices (`rg_core_choice_from`).
  - `src/device/arcs.c`: `choices_move` and `preset_sync`, from
    `plat_settings_init`, and `held_coreopts` in `plat_output_coreopts`.
- **Hooks:**
  - `src/platform.h`: `plat_options` and `plat_opt_value`.
    `src/device/arcs.c` hands them over.
  - `src/main.c`: `display_screen`, `opt_current` and `opt_step`.
- **Checks:** `make check-profiles` checks the tables against
  `sd/arcs/systems.cfg` in both editions, the held looks and the moved
  choices. It fails when an edition's rows, adapters or disc mark differ.

### Display settings per output

Four settings have one value on the panel and another on HDMI: Scaling,
Shader, Overlay and the Display screen's core options. The HDMI values are
saved under `hdmi.<key>`.

The TV starts from its own defaults:

- no overlay;
- Aspect with Scanlines on consoles and arcade;
- Integer with LCD Grid on handhelds;
- each system's core options as listed in `src/rikugame_core_profiles.c`.

Controllers and 4-player adapters are shared by both outputs.

The settings switch at four moments:

- at the shelf, when the cable moves;
- at a game's start;
- when the in-game menu opens;
- during play, when the cable moves.

In the last case diatom's port pauses the game. The launcher sends the new
screen's settings and resumes the game without the menu. It uses
`/tmp/arcs-settings-output` for this.

- **Ours:** `src/rikugame_output.[ch]`, and the HDMI defaults in
  `src/rikugame_core_profiles.c`.
- **Hooks:**
  - `src/platform.h`: `plat_output_key`, `plat_output_default`,
    `plat_output_coreopts` and `plat_output_paused`.
  - `src/main.c`: `display_load`, `display_save`, `gm_cycle_look`,
    `opt_current`, `opt_step`, `screen_moved`, `output_resend` and
    `output_resume`.
  - `src/platform.c`: the launch list's per-output options in
    `coreopt_add`.
- **Checks:** `make check-profiles` checks the rows of the HDMI defaults.

### Game names

Two shelves take their game names from a list:

- **Arcade:** the names come from FinalBurn Neo's dat. The list is
  `res/names/ARC.txt`, made by the workspace's
  `workbench/names/arcade-names.py`.
- **ST-V:** the names come from Mednafen 1.32.1's game table, as Yabanjin's
  ST-V port carries it. The list is `res/names/STV.txt`, made by
  `workbench/names/stv-names.py`.

Brackets in a name are kept.

A NextUI `map.txt` in any Roms folder wins over the list, line by line. A
leading dot in it hides a file.

A named game sorts by its name. On the generated card, the bracketed part of
a name is set smaller, under the rule. Box art is looked up by the listed
name. This holds in a Box Art run and on Down To The Wire's page.

- **Ours:** `src/rikugame_names.[ch]` and `res/names/`.
- **Hooks:**
  - `src/main.c`: `scan_all`.
  - `src/library.c`: `lib_scan` and `game_cmp`.
  - `src/sort.h`: `sort_by_name`.
  - `src/ui.c`: the card's fonts and `draw_wrapped_n`.
  - `src/artscrape.c`: `want()`, the per-shelf lists, `REGION_WORD` and the
    `euro` alias.
  - `src/hareart.c`: the hidden sets and the matching.
  - `mk/payload.sh`: `res/names`.
- **Checks:** `make check-names`. The arcade cases are in
  `tools/artscrape-check.c`.

### Themes

A UI theme is a card set with a palette. The User Interface page's UI Theme
row picks both. There are eight:

- **Black Belt (EU), (JP) and (US).** Dan Patrick's Light - Color logos on
  Plain Jane's dark frame, in TortOS's colours. EU is the default.
- **Segata White (JP), (EU) and (US).** The white Sega Saturn's look: Dan
  Patrick's Dark - Color logos on light cards, a light grey ground and dark
  text.
  - The menus' frame runs left to right through the white Japanese pad's A,
    B and C colours: green, yellow and blue.
  - Start's magenta marks the selected row, its value, any value that is on,
    the heading's rule and the list's arrows.
  - The pad's grey is the rest.
  - On the shelf, side cards are shaded toward grey instead of faded, and
    every card casts a soft shadow.
- **ChaOS Pixel Cards, and its Light version.** SkyWalker541's theme from
  ChaOS. Each system's card is drawn, not loaded: its name in the ChaOS
  logo's pixel letters, the last word in the system's colour. The name flies
  together on the card under the cursor and scatters on the others, in 0.95 s.
  - The dark version keeps ChaOS's ground and cream letters, and its orange
    menus.
  - The light version takes the logo's cream as its ground and its dark
    outline colour for the letters and the text. Its side cards are shaded,
    with a shadow, as Segata White's.
  - Its shelves run Horizontal or Vertical. Cubic is skipped, as in ChaOS.

Upstream's Plain Jane and Fancy Pants stay in the tree for merging. The
payload ships neither.

Each set has Favorites and Muse cards, made from Turan Kent's icons.

The palette is read through ui.h's colour names, so every screen follows the
theme. A set without a palette draws in TortOS's colours.

- **Ours:**
  - `src/rikugame_cards.h`: the sets.
  - `src/rikugame_themes.[ch]`: the palettes, the frame's gradient, the
    shelf's shade and shadow. The frame and the shadow are drawn once into
    textures, freed with the renderer.
  - `src/pixname.[ch]`, `src/pixfont.[ch]` and `tools/pixfont-check.c`:
    ChaOS's files, at ChaOS 69c8a3b. `pixname.c` lists its changes at its
    top: the ground's and the letters' colours are set by `pn_ground`, and
    `pn_release` frees the ground.
  - `res/cards/logos-*` and `res/cards/segata-white-*`. The cards are made
    by the workspace's `shelf-art/cards/genlogocards.py`.
- **Hooks:**
  - `src/cards.h`: `CARD_SETS` and the default.
  - `src/ui.h`: `UI_BG_*`, `UI_TEXT*` and `UI_CYAN_*` read the palette.
  - `src/ui.c`: the menu panel's fill and frame (`ui_panel`), the generated
    card's gradient, `rg_theme_release` in `ui_quit`.
  - `src/main.c`: `MENU_ACCENT`, the selection plate, the heading's rule,
    the list's arrows, a value that is on, the slider's track, the scroll
    fade, and `rg_theme_apply` where the set is read and where it changes.
    For the pixel cards: `sys_get_tex` draws them, the loader and the boot's
    wait skip them, the shelf redraws while a name moves, and Cubic is
    stepped over.
  - `src/coverflow.c`: a card's colour and shadow (`draw_card`).
  - `mk/payload.sh`: the payload's cards.
- **Checks:** the card-set checks in `tools/menu-check.c`, run by
  `make check-menus`. ChaOS's `make check-pixfont`: every system's name fits
  in the pixel letters.

### Cores: the edition

Settings' Cores row chooses Legacy Cores, the default, or Armulator,
MagnominusGit's arm cores. `sd/arcs/systems.cfg` names both cores of a shelf
that has two, Legacy's first (`nestopia,armnes`), and the reader keeps the
edition's. TortOS names the edition's cores to diatom (`PREMAP cores=`), which
opens no others. A change starts TortOS and diatom again, on the same shelf,
so nothing of the other edition stays in memory. diatom keeps each core's save
states apart (its RIKUGAME.md), and sends `STATES` when they
moved, so the quick-save slot is read again.

- **Ours:** `src/rikugame_edition.[ch]`.
- **Hooks:**
  - `src/config.c`: `rg_edition_core`, as each system's core is read.
  - `src/main.c`: `rg_edition_load` before `systems.cfg` is read;
    `rg_edition_premap` in `PREMAP`; `rg_edition_step` and
    `rg_edition_restart` in `sysmenu_key`.
  - `sd/arcs/launch.sh`: `/tmp/tortos_restart` starts both again, and
    `DIATOM_CORES_NAMED`.
  - `src/rikugame_menu.c`: the row, on the Settings page (`RG_EDITION`).
  - `src/resident.c`: `STATES` goes to the quick saves.
  - `mk/payload.sh`: both cores of a shelf must be on the card.
- **Checks:** `make check-profiles` runs each edition; `make check-menus` has
  the row; `make check-quick` has `STATES`.

### Shelf Order

User Interface's Shelf Order row sets the order of the shelves on the
systems row: Release Date (systems.cfg's own order, the default), A to Z,
By Maker, Most Played or Recently Played.

- By Maker runs NEC, Nintendo, Sega, SNK and Sony, then Arcade. Each maker's
  systems stay in release order. The ST-V is Sega's.
- Most Played and Recently Played read Play Activity's sessions: all-time
  play time, and the last session's start. Systems never played follow in
  release order.
- Favorites stays first and Muse last.
- A change reads the shelves again in the new order, as a rescan does. The
  cursor stays on its system. The order is kept in the device database
  (`shelf_order`).

- **Ours:** `src/rikugame_shelves.[ch]`: the orders, the makers, the sort.
  `src/rikugame_menu.[ch]`: the row, a setting of ours on the User Interface
  page (`RG_SHELVES`).
- **Hooks:**
  - `src/main.c`: the row's handler beside the grouped pages', and the sort
    where systems.cfg is read: at boot, after the sessions are recovered,
    and in `rescan_all`.
  - `tools/menu-check.c`: the User Interface page holds Shelf Order.
- **Checks:** `make check-shelves` (`tools/rikugame-shelves-check.c`): every
  order on known sessions, the step round, and the saved setting.

### External controllers

USB pads on the OTG port and Bluetooth pads play as player 1, beside the
built-in controls. They are read through SDL's game controller layer. Their
buttons become the built-in pad's keys by position: bottom is B, right is A.

Layouts come from SDL_GameControllerDB's Linux lines and from our
corrections. Both are in `res/controllers/`.

The Bluetooth scan is classic only, so LE lamps and beacons stay out of the
list. The reconnect loop dials headsets and never a pad.

A pad switched off at the shelf opens no menu. The shelf says whose pad
went, in red.

- **Ours:** `src/device/arcs_pads.h` and `arcs_pads_rules.h`, which are the
  same files as diatom's `port/` copies; `res/controllers/`.
- **Hooks:**
  - `sd/arcs/launch.sh`: `SDL_GAMECONTROLLERCONFIG_FILE`, and the reconnect
    loop's HID skip.
  - `mk/payload.sh`: `res/controllers`.
  - `src/bt.c`: the `bredr` in `bt_scan`.
  - `src/platform.h`: `plat_pad_gone_note`.
- **Checks:** `make check-pads` checks that the copies match. diatom has
  `make check-padrules`.

### Local multiplayer

The in-game Controllers page lists each player and what plays it. Under them
it lists the connected pads that no one has pressed in a game ("Not
joined"). A pad that is gone shows "(off)".

Reassign asks each player's controller for Start, one after the other. The
game resumes after a 3-2-1 countdown.

Ext. Cont. Joins As picks the first external pad's player:

- player 1, beside the device's own controls. This is the default.
- player 2. The device alone is then player 1.

When a player's controller goes during a game, the page opens. It says "lost
connection" in red and "is back" in green. The game resumes by itself when
every controller is back.

With no external pad, Controllers opens on the built-in controls alone
("Built-in >"), with the shelf's adapter rows.

- **Ours:** `src/rikugame_controllers.[ch]` holds the page's decisions and
  rows.
- **Hooks:**
  - `src/game_menu.[ch]`: `GM_PADS` and its row.
  - `src/main.c`: `controllers_screen`, the lost check in `game_menu`, the
    `on_frame` of `menu_style`, and `menu_draw_ex`.
  - `src/platform.h`: `plat_players*`, `plat_pad_pressed`,
    `plat_pads_connected`, `plat_pads_unjoined` and `plat_pads_first`.
- **Checks:** `make check-controllers` and `make check-menus`.

### 4-player adapters

The core's multitap is one row, 4-Player Adapter. The row is on the
Controllers page and on the shelf's Controllers >. It is saved per shelf.
Its values:

- **NES and FDS:** Auto, Four Score, Famicom. This is the core's own option
  (`rikugame_nes_tap`). Nestopia's Auto follows its database, armNES's the
  game's NES 2.0 header.
- **SNES:** Auto, Off, Multitap. The multitap is on port 2.
- **Mega Drive:** Auto, Off, Team Player, EA 4-Way Play.
- **Sega CD:** the same as the Mega Drive, without Auto.
- **PC Engine:** On, Off.
- **PlayStation:** Off, On. The adapter is on port 1
  (`rikugame_ps_tap`).
- **Saturn:** Auto, Off, 6Player. The 6Player is on port 1. Yabanjin decides
  Auto from the disc's boot header. The header lists the 6Player for the
  games that take it.

On SNES and Mega Drive, Auto looks the game up in `res/multitap/` by its
ROM's CRC32. A listed game gets its adapter. Any other game gets plain pads.

The adapters of Snes9x, armSNES and Genesis Plus GX are libretro port devices. They
are sent as made-up options, `rikugame_port<N>=<device>`. diatom turns each
one into `set_controller_port_device`.

- **Ours:**
  - `src/rikugame_core_profiles.c`: the adapter table.
  - `res/multitap/`: the lists, made by the workspace's
    `workbench/multitap` and read in `src/device/arcs.c`.
  - `src/rikugame_menu.[ch]`: the shelf's row, `RG_SM_PADS`.
- **Hooks:**
  - `src/platform.h`: `plat_pad_options` and `plat_game_starting`.
  - `src/main.c`: `opt_current`, `opt_step`, the shelf mode of
    `controllers_screen`, and `launch`.
  - `src/sys_menu.h`: the `rg_pads` of `sys_ui`.
  - `src/sys_menu.c`: our rows past upstream's in `sys_menu_build`.
  - `mk/payload.sh`: `res/multitap`.
- **Checks:** `make check-profiles` checks the adapter table.
  `make check-controllers` checks the rows.

### 6-button pad

This is the PC Engine's Avenue Pad 6. It is a second row under the 4-Player
Adapter, on the TurboGrafx-16 and TurboGrafx-CD shelves. Its values are
Auto, 2 Buttons and 6 Buttons.

Auto gives the 6-button pad to a game listed in `res/pad6/`. HuCards are
listed by CRC32 and CDs by name.

With the 6-button pad on, the ARC's A B C are III II I, and X Y Z are IV V
VI.

Beetle SuperGrafx carries two patches for it, in
`patches/mednafen_supergrafx/`. With `0002`, a loaded state keeps the chosen
pad. With `0003`, a multitap or soft-reset option changed between games
doesn't write through a NULL pointer.

- **Ours:**
  - `src/rikugame_core_profiles.c`: the row, its Auto and the map.
  - `res/pad6/`, read in `src/device/arcs.c`.
  - The patches.
- **Hooks:**
  - `src/platform.h`: `plat_game_starting`, `plat_output_coreopts` and
    `plat_input_map`. `src/device/arcs.c` gives them.
  - `mk/payload.sh`: `res/pad6`.
- **Checks:** `make check-profiles`.

### CPU governor for the Saturn and the ST-V

The governor is performance while a Saturn or ST-V game runs. Both systems
run on Yabanjin.

The governor goes back to ondemand when the game ends, after a crash too.
Every other system runs on ondemand, as plastron's S01governor sets it.

The launcher also sets ondemand when it starts again later than the boot.
This covers a launcher that stopped during a Saturn or ST-V game.

- **Ours:** in `src/device/arcs.c`:
  - `governor_set`, called in `plat_game_starting`.
  - `plat_game_ended`.
  - `governor_restore`, called in `plat_settings_init`.
- **Hooks:** `plat_game_ended` in `src/platform.[ch]`. `src/main.c` calls it
  after `playing_clear`.
- **Checks:** none.

### Hotkeys and quick saves

The keys during a game:

- **Select+R1**, held: fast forward.
- **Select+L1**, held: rewind.
- **Select+R2:** saves to the current numbered slot.
- **Select+L2:** loads the current slot.
- **MENU+Left and MENU+Right:** move the slot. The slot shows with its
  number and when it was saved, or Empty.

Fast forward and rewind are diatom's Hotkeys. They run while their keys are
held. So their notice ("Fast forward 3x", "Rewind 2x") stays up while they
run and goes when they stop.

The current slot:

- When a game starts, it is the newest state's slot.
- With no state, it is slot 1.
- It follows a save or a load from the menu.

The in-game menu has a Quick Save row under Load State. It has two values:

- **Same Slot:** a quick save goes over the current slot.
- **Next Slot:** when the current slot holds a state, a quick save goes to
  the slot after it. After the last slot it wraps.

A quick save writes its frame beside its state, as the menu's saves do.

The Button Guide's "In a game" page (About > Button Guide) names Select's
hotkeys and MENU with the d-pad on the ARC-S.

- **Ours:** `src/rikugame_quicksave.[ch]`, `src/rikugame_controls.[ch]` and
  `tools/rikugame-quick-check.c`.
- **Hooks:**
  - `src/resident.c` and `src/platform.h`: `plat_resident_on_rewind` and
    `plat_resident_on_quick`. They take the HOTKEY, SAVED, LOADED and ERROR
    lines.
  - `src/main.c`:
    - `held_notice`, under `on_speed` and `on_rewind`;
    - `rg_quick_begin_slots` at a game's launch, from `slot_state_path` for
      slots 1 and 2;
    - `rg_quick_used` after the menu's save or load;
    - the Quick Save row in `gm_key` and `gm_build`.
  - `src/game_menu.[ch]`: `GM_QUICK` and `gm_ui.quick`.
  - `src/controls.[ch]`: `ctl_set_game_page`. It is set in
    `plat_settings_init` (`src/device/arcs.c`).
- **Checks:**
  - `make check-quick`: a quick save writes the menu's own slot file. It
    writes none when the slots are named another way.
  - `make check-menus`: the row.
  - `make check-controls` (`tools/controls-check.c`): the ARC-S's page.

### The performance overlay's choices

Diatom's ARC-S port draws the overlay. TortOS keeps two choices on the
device:

- the overlay's level: Off, FPS, Graph or Full;
- whether games are recorded.

TortOS passes both, with the game's name, in `/tmp/arcs-perf`
(`PERF_FILE`). It writes the file before each game and on every change.

The in-game Info page has Performance and Record rows. During a game,
MENU+Up and MENU+Down step the level, with a notice.

- **Ours:**
  - `src/rikugame_perf.[ch]`.
  - The overlay's face: `res/fonts/FiraSans-Regular.ttf`, with
    `res/fonts/FiraSans-OFL.txt`. `mk/payload.sh` copies it beside
    `menu.ttf`.
  - `src/device/arcs_shared.h`: `PERF_FILE`.
  - `src/rikugame_controls.c`: MENU+d-pad on the ARC-S's Controls page.
- **Hooks:**
  - `src/platform.[ch]`: `plat_perf` and `plat_perf_changed`, both weak.
    `src/device/arcs.c` gives them. It writes the file in
    `plat_game_starting` too.
  - `src/main.c`: `on_hotkey_line` and the Info page's two rows.
- **Checks:** `make check-controls` checks the page. `check-pads` checks the
  shared file.

### Replays

Diatom records a game's input beside each performance recording. Record, on
the in-game Info page, turns this on. Diatom plays a recording again when
`RUN` carries `replay=<recording>`.

A replay is requested from outside. A benchmark writes the recording's
path, without an extension, to `/tmp/arcs-replay-request`
(`REPLAY_REQUEST_FILE`).

TortOS looks for the request at the shelf, twice a second. When it finds
one:

1. It takes the request and removes the file.
2. It reads the recording's head for its core, game and shelf.
3. It starts that game as a replay.

A replay has none of these:

- a state to resume or leave;
- a picture;
- achievements;
- quick saves;
- a disc kept as the one last in;
- a Play Activity session;
- Auto Off;
- an in-game menu, so MENU ends the replay.

The shelf comes back when diatom ends the game at the recording's end.

Over The Hare's Performance page marks a replay's recording. It says how the
replay's pictures compared with the recording's.

- **Ours:**
  - `src/rikugame_replay.[ch]`: the request and the head's fields.
  - `src/device/arcs_shared.h`: `REPLAY_REQUEST_FILE`.
  - `tools/rikugame-replay-check.c`.
- **Hooks:**
  - `src/platform.[ch]`: `plat_replay_request`, weak. `src/device/arcs.c`
    gives it.
  - `src/main.c`: `replay_launch`, and the request taken in the shelf's
    loop, with `rg_discs_forget` (`src/rikugame_discs.h`).
  - `src/resident.c` and `src/platform.h`: `plat_resident_replay`, and
    `replay=` on `RUN`.
  - `src/rikugame_web.c`: `replay_of` in `summary_json`.
  - `res/web/rikugame.js`: the page's script.
- **Checks:**
  - `make check-replay`: a request is taken once, and the head is read. A
    missing, foreign or short recording is refused. A core that is a path
    is refused.
  - `make check-web`: a replay's summary.
  - `check-pads`: the shared file.

### The disc mark

Diatom's ARC-S port shows a mark in the bottom-right corner while a game
reads its disc, so a load doesn't look like a stopped game:

- For a CD game, the mark is a small turning disc.
- On the Famicom Disk System, it is a flickering yellow card with the side
  that is in the drive.

Some shelves' cores report their drive, on libretro's LED 1. On those
shelves the Display page has a Disc Access row. It is On by default, and it
is one setting for all those shelves.

TortOS passes the mark to show, or none, in `/tmp/arcs-disc` (`DISC_FILE`).
It writes the file before each game and on a change.

Four cores report data reads through our patch. Each is built by its
script:

- **Beetle SuperGrafx:**
  `patches/mednafen_supergrafx/0004-report-cd-reads-on-led-1.patch`, for the
  TurboGrafx-16 and TurboGrafx-CD shelves.
- **Nestopia** and **armNES:** `patches/nestopia` and `patches/armnes`, for
  the Famicom Disk System, with the disk and side on LED 2.
- **Genesis Plus GX:** `patches/genesis_plus_gx`, for the Sega CD.
- **PCSX ReARMed** and **armPSX:** `patches/pcsx_rearmed` and
  `patches/armpsx`, for the PlayStation. armPSX reads its Mednafen drive's
  state, as Beetle PSX does, but for data reads only.

Yabanjin reports its own reads, for the Saturn.

- **Ours:**
  - `src/rikugame_core_profiles.c`: the cores that report it, in
    `rg_core_disc_mark`.
  - `src/device/arcs_shared.h`: `DISC_FILE`.
  - The patches.
- **Hooks:**
  - `src/platform.[ch]`: `plat_disc_mark`, `plat_disc_access` and
    `plat_disc_access_set`, all weak. `src/device/arcs.c` gives them. It
    writes the file in `plat_game_starting`, which is given the core.
  - `src/main.c`: the Display page's `DS_DISC` row.
- **Checks:** `make check-profiles` checks which shelves have the mark. The
  NES and Genesis shelves have none, though their cores are the same.

### RetroAchievements for FDS and Arcade

Games on these two shelves are hashed by rcheevos' rules. An FDS image is
hashed without its 16-byte fwNES header. An arcade set is hashed by the MD5
of its file name.

- **Ours:** none.
- **Hooks:** the FDS and ARC rules in `src/rahash.c`. For the host tools,
  the same rules are in `tools/ra-check.py`.
- **Checks:** `make check-rahash` runs `tools/rahash-check.py`. It checks
  that an FDS header is skipped and that an arcade set is hashed by its
  name.

### Games on several discs

**Playlists.** A shelf that takes `.m3u` gets a playlist for every game
whose discs sit loose:

- Loose discs are named "<name> (Disc N)". There are two or more. They sit
  at the shelf's top level or in the game's own folder.
- The playlist is "<name>.m3u". It lists the best image of each disc: a
  .chd before a .cue.
- A playlist is written once. It is never written over one that is there.
  None is written for discs that a playlist already lists.

A disc that comes later joins its game's playlist. This holds while the
playlist has nothing but that game's discs, one a line, as it was written.
Any other playlist is the player's and stays as it is.

When a playlist is first written, the lowest disc's battery save
(`Saves/<disc>.srm`) and its cover are copied to the playlist's name. The
core names a save after the file it loads.

**The shelf.** Two kinds of disc are not games of their own:

- a disc that a playlist lists;
- every "(Disc N)" of a game that has "<name>.m3u".

This holds on the shelf and in box art runs.

**In a game.** The in-game menu has a Disc row under Quick Save, only for a
game on several discs. It shows "2 of 4".

- Left and Right choose a disc.
- A puts the chosen disc in.
- A on the disc that is in chooses the next one.

The disc last in is kept for each game, as `rgdisc.<tag><TAB><file>` in
library.db. The game starts on that disc next time.

The TurboGrafx-CD and Sega CD shelves take `.m3u`, as the PlayStation's and
the Saturn's do.

- **Ours:** `src/rikugame_discs.[ch]`, and the extensions in
  `sd/arcs/systems.cfg`.
- **Hooks:**
  - `src/library.c`: `rg_discs_prepare` before a shelf is read, and
    `rg_discs_listed` in its first pass. Both are weak.
  - `src/artscrape.c`: `rg_discs_listed` in `read_roms`, weak.
  - `src/resident.c`: `DISCS` to `plat_resident_on_quick`.
  - `src/main.c`: `rg_discs_line` in `on_hotkey_line`, `rg_discs_label` in
    `gm_build`, and the Disc row's keys in `gm_key`.
  - `src/game_menu.[ch]`: `GM_DISC` and the rows' order (`gm_bufs.row`).
  - `src/device/arcs.c`: `rg_discs_starting` in `plat_game_starting`.
- **Checks:**
  - `make check-discs` runs `tools/rikugame-discs-check.c`. It checks:
    - names;
    - the playlists written and not written;
    - a later disc joining a playlist;
    - saves and covers;
    - the shelf;
    - the disc that is kept and sent, and not a replay's;
    - the Disc row.
  - `make check-menus` checks that the row is under Quick Save, and that
    every position has its row.

### Play Activity and Performance

Over The Hare has two tabs beside Files. Down To The Wire is the same page.

**Play Activity** shows the play sessions in library.db by day, game and
shelf. Today comes first, and the games come first. Each game has:

- its box art;
- a MobyGames search;
- its RetroAchievements set: the achievements earned, those waiting to
  sync, the day each was earned, and the badges;
- the time charts.

A RetroAchievements summary and notes follow.

**Performance** shows the overlay's recordings in `.userdata/arcs/perf` by
day. Each recording has a verdict. One recording opens its charts and notes,
and its CSVs can be downloaded.

The page draws everything. The device answers `/api/rg/` with rows, behind
the PIN.

Games are named as the shelf names them: from `res/names/<TAG>.txt`, then
from the folder's `map.txt`. A session of a shelf that `systems.cfg` doesn't
list still counts.

- **Ours:**
  - `src/rikugame_web.[ch]`: the routes, and the unlock times as
    `rgchv.<game>.<id>` rows in library.db.
  - `res/web/rikugame.js` and `res/web/rikugame.css`.
- **Hooks:**
  - `src/hare.c`: `rg_web_route` in `on_request`, after the session check.
    It is weak, so hare-check links without it.
  - `src/main.c`: `rg_web_unlocked` in `on_cheevo_unlocked`.
  - `res/web/index.html`: the stylesheet and the script. `mk/payload.sh`
    carries them into `wire.html`.
  - `src/rafetch.c` and `tools/ra-sets.py`: badge lines,
    `#b<TAB>id<TAB>badge`. TortOS's and diatom's readers skip them as any
    other `#` line.
- **Checks:** `make check-web` runs `tools/rikugame-web-check.c`. It checks
  that every route is behind the PIN. It checks the JSON and the names. It
  checks that art and recordings are served from their own folders only.

### USB DAC

A USB sound card is the DAC when it meets three conditions:

- It is the first USB card from card 2 up.
- It has a playback device.
- It isn't a connected pad's. A pad is known by its vendor and product,
  from SDL's GUID.

The last condition matters because a DualShock 4 on a cable is a sound card
too.

A card counts 2 s after it appears, once the pads have been looked for. Only
card 2 is routed (plastron's `pcm.usb`).

The DAC is a fourth output, `usb`. It has its own level and software volume.

- **Ours:** `src/device/arcs_dac.h` holds `arcs_dac_pick`. `dac_card` in
  `src/device/arcs.c` uses it.
- **Hooks:** none.
- **Checks:** `make check-dac` runs `tools/dac-check.c`. It checks the pick
  on made-up cards and pads.

### Shared with diatom

`src/device/arcs_shared.h` holds what TortOS and diatom's ARC-S port must
agree on:

- the volume windows;
- the backlight's rungs;
- the `/tmp` files between them, and their formats;
- the levels file;
- the HDMI cable's debounce;
- the HDMI mode picked.

Text files in `/tmp` are written whole (`arcs_write_whole`).

- **Ours:** `src/device/arcs_shared.h`. It is the same file as diatom's
  `port/arcs_shared.h`.
- **Hooks:** none.
- **Checks:** `make check-pads` checks that the copies match. diatom has
  `make check-shared`.

## Other changes to upstream's files

| File | Change |
|---|---|
| `src/config.h` | `CFG_MAX_SYSTEMS` is 24. There are nineteen shelves, plus Favorites and Muse. |
| `src/db.c` | PicoDrive's and PCSX ReARMed's frame skip are on auto. The arm cores' frame skips stay Off, their default. The arm cores' own button combos are off, and armPSX skips the BIOS intro. The rows both editions share start at BGB on the Game Boy, the Color's colours corrected, and Royaltea with no signal on the NES and FDS. armNES draws 8:7 pixels, armSNES 4:3. |
| `src/resident.c` | It sends `plat_input_map(tag, core)` to diatom in place of `turbo.<TAG>`. |
| `src/platform.c` | The core option cache grows with library.db. `make check-coreopts` checks it. |
| `src/audioout.[ch]` | `AOUT_HDMI` sits between Bluetooth and the speaker in both policies. `tools/audioout-check.c` checks it. |
| `src/main.c` | HDMI's sound is in `aout_now`, `aout_actual` and `aout_apply`. |
| `src/bt_menu.[ch]` | `plat_bt_on_needs_reboot`: the device chooses the "at the next boot" wording. |
| `src/keyboard.c` | A screen change cancels the keyboard, as MENU does. |
| `src/artscrape.c` | It has box art catalogs for the extra shelves. |
| `mk/payload.sh` | It has the `arcs` payload: its `systems.cfg`, `vendor/cores-arcs` and `bt-alsa.sh`. |
| `mk/build-mgba-bridge.sh` | It builds on an x86-64 host. It uses GCC's `gcc-ar` and `gcc-ranlib` for the LTO objects. |
| `mk/cross.mk`, `Makefile` | They have the `arcs` target and our checks. |
| `README.md` | It has RikuGame's banner at the top and its "RikuGame: plans and known issues" section at the end. |
| `THIRD-PARTY-LICENSES.md` | The ARC-S's cores, card sets and name lists are in a section of their own. Fira Sans, the controller layouts, and the adapter and pad lists are under Files TortOS carries. |

## Following the HDMI cable

An HDMI cable going in or out rebuilds the screen. In `src/main.c`:

- The shelf's loop and `menu_run_body()` ask `plat_display_changed()` before
  they poll. When it has changed, they rebuild (`screen_moved()`).
- Every other screen gets B from the device while the screen has changed.
  It backs out to a screen that can rebuild.
- A menu over Muse closes instead (`g_own_textures`), because Muse holds its
  covers as textures.
- Under the in-game menu, the menus close back to `game_menu()`
  (`g_in_game_menu`, `g_screen_moved`). It drops the paused frame's texture,
  rebuilds and opens again, still paused.
- `launch()` rebuilds before the in-game menu when the cable moved during
  the game.

`launch()` runs a teardown and a rebuild around a game without the resident
diatom. They live in `video_down()` and `video_up()`. These are upstream's
blocks as they were. An upstream change to those blocks belongs in those
functions.

Anything kept from one screen to the next is freed in `video_down`.
Otherwise it points into a renderer that is gone.

| Kept across screens | Freed by |
|---|---|
| Shelf covers, system cards, the cube's faces; covers being decoded | `free_all_textures`, `texload_bump` |
| Muse's Now Playing cover | `np_forget` |
| Text cache, glyphs, digits, glow, fonts | `ui_quit` |
| The device's screen texture; the HDMI border around the in-game menu | `plat_video_quit` (`src/device/arcs.c`) |

- **Ours:** `plat_display_changed` and `plat_video_quit` in
  `src/device/arcs.c`.
- **Hooks:**
  - `src/platform.h`: `plat_display_changed`. Its weak default is in
    `src/platform.c`.
  - `src/main.c`: `screen_moved`, `video_down`, `video_up`,
    `g_own_textures`, `g_in_game_menu`, `g_screen_moved` and the checks
    above.
- **Checks:** none.

## Cores

`sd/arcs/systems.cfg` and `vendor/cores-arcs` replace upstream's for the
ARC-S. `vendor/` is not in git, as upstream's isn't. The buildbot keeps only
a short archive. So these hashes record what ships.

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
| `22f8bfbb352df7ad0ac78059f302501655497841dad28784a23d23d6d8391576` | yabanjin | RikuGame's own: v0.5.3 (e2dfc325) of github.com/PitiBatou/yabanjin. Built with PGO and LTO, on the profile from 95379c01's training run. The two commits differ only in the version string. |
| `22f8bfbb352df7ad0ac78059f302501655497841dad28784a23d23d6d8391576` | yabanjin_stv | The same file as `yabanjin` (v0.5.3, e2dfc325). It carries the ST-V port. |
| `6331daea9c22c5673cf59ef67d26d61ca972b552d6646882b16bb01b06d6148c` | armnes | built here, `mk/build-armnes.sh`: github.com/MagnominusGit/armNES v1.5 (12655bb), with `patches/armnes/` |
| `61c00d1675b099637568d0a2ba642996a06e3edf27fe097bdf23796bff5f2da2` | armsnes | built here, `mk/build-armsnes.sh`: github.com/MagnominusGit/armSNES v1.1 (eae880e) |
| `e604a2d6c305db5ac71e6da9a388ce0985681e3e1b48f3021c784ab1a4f5bb27` | armgba | built here, `mk/build-armgba.sh`: github.com/MagnominusGit/armGBA v2.1.1 (a70182a), with `patches/armgba/` |
| `bcccd5799290b95fdfa6f9320a58b9652f9456f288dc42cfef64602bae0ca4b4` | armpsx | built here, `mk/build-armpsx.sh`: github.com/MagnominusGit/armPSX v1.1 (69a7b43), with `patches/armpsx/` |

The arm cores' scripts use plastron's toolchain with CMake from its
Buildroot host. Each pins its release tag. An `OUT` folder in the
environment puts the build elsewhere than `vendor/cores-arcs`.

Beetle SuperGrafx carries
`patches/mednafen_supergrafx/0001-reset-sound-rate-on-unload.patch`. It
resets the core's sound rate when a game is unloaded. Without it, a CD game
after a HuCard in the resident core reads through a null pointer.

- **Ours:**
  - `sd/arcs/systems.cfg`.
  - `mk/build-nestopia.sh`, `mk/build-genesis_plus_gx.sh`,
    `mk/build-supergrafx.sh` and `mk/build-pcsx_rearmed.sh`.
  - `mk/build-armnes.sh`, `mk/build-armsnes.sh`, `mk/build-armgba.sh` and
    `mk/build-armpsx.sh`.
  - `patches/`.
- **Hooks:** `vendor/cores-arcs` in `mk/payload.sh`.
- **Checks:** `make check-profiles` checks that every row of
  `sd/arcs/systems.cfg` has a profile.

## Markers

Every change to one of upstream's code files carries a `RikuGame` marker.
The marker takes one of three forms:

- a `RikuGame:` comment over a block;
- a trailing `RikuGame` on a changed line;
- a marker line just above lines that can't carry a comment.

Files that are wholly ours carry none.

- **Ours:** `tools/rikugame-marks.py`.
- **Hooks:** none.
- **Checks:** `make check-marks`, which is part of `make check`. It runs the
  script against the merge base with `origin/main`.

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

## Credits

TortOS is Eric Reinsmidt's (https://github.com/ericreinsmidt/TortOS).
`THIRD-PARTY-LICENSES.md` lists the cores, their licenses and their sources.
`CREDITS.md` credits their authors and everything else RikuGame is built on.
