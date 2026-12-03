# Decisions: TortOS on the RG ARC-S

This file says why the ARC-S code is the way it is. Each choice comes with
the measurement or the source behind it. The code says what it does. This
file says why, and why the numbers are what they are.
[RIKUGAME.md](RIKUGAME.md) maps where the branch differs from upstream.

## Display

- **The picture is turned on the GPU every frame.** A turned present holds
  the panel's full 60 fps on this GPU.
- **The first present after the splash is shown twice.** SDL's first frame
  never reaches the panel when SDL did not own the display at start. On
  film, the logo goes black for exactly one second. One second is the
  shelf's heartbeat redraw. The frame is still in the texture, so the
  second showing costs one copy.
- **HDMI asks for 60 Hz explicitly.** Given only a size, SDL takes the first
  mode of that size. On an LG TV those are 1080p30 and 720p50, where half
  the frames never show.
- **The HDMI cable is read from sysfs, not by probing the TV.** 1000 reads
  take 70 ms on the device.
- **A cable reading must hold for a second.** A plug bounces. Without the
  wait, the picture and the sound move back and forth. The sound moves
  several times at every change. One case skips the wait: a reading that
  comes a second or more after the last one is taken at once. The in-game
  menu is the first to ask after a game, so it opens on the right screen.
- **HDMI sound follows the EDID, not the ELD control.** dw-hdmi fills the ELD
  only while the output is lit. So the copy made at the plug is empty.
  Going by the ELD, the sound moves to the TV at the first plug and never
  again. The EDID test is the kernel's own, drm_detect_monitor_audio.

## Input

- **Buttons are mapped by the codes each cap sends.** Under evtest, A, B, X
  and Y send EAST, SOUTH, NORTH and WEST (305, 304, 307, 308). The device
  tree's own labels have A and B the other way round.
- **Input nodes are found in one pass, closing none.** Closing an evdev node
  waits out an RCU grace period. That is 10 to 50 ms for each node while the
  boot is busy. A scan that opens and closes every node spends about 190 ms
  of the boot in close().
- **Built-in devices are matched by name too.** Without the name, a GameSir
  pad plugged in at boot takes their places.
- **No settle wait before input.** The keys come straight from the kernel.
  The Brick's 350 ms wait catches nothing here.
- **MENU is reported when FUNCTION comes up.** The exception is when a
  volume key came in between, because FUNCTION plus volume is brightness.
  The cost is a tap's length before a menu opens.

## Sound

- **The RK817's volume is not inverted.** Its range is 0-255. 255 is 0 dB
  and 0 is -95 dB, at 0.375 dB a step (read with amixer). It has no switch,
  so 0 is the cut.
- **The speaker and headphone windows are the Pixel 2's.** They suit the
  ARC-S as they are. They are set by ear with a game playing. The register
  is stepped until each end sounds right.
  - Speaker, top: full volume is comfortable and undistorted, so position
    20 is raw 255.
  - Speaker, floor: position 1 is raw 172, as 148, 156 and 164 are too
    quiet.
  - Speaker, window: about 31 dB, 1.6 dB a press.
  - Headphones (Apple EarPods), top: raw 244. Full volume is a step too
    far.
  - Headphones, floor: raw 76. Going down from 172, 6 dB at a time, it is
    the first step that isn't too loud.
  - Headphones, window: about 63 dB, 3.3 dB a press. A less sensitive pair
    wants another floor.
  - As attenuation: speaker 0-87, headphones 11-188.
- **HDMI's window:** level 20 is at 0 dB, as a TV has its own volume. Level
  1 is at -40 dB.
- **A USB DAC is chosen by what it is, not by being card 2.** A DualShock 4
  on a cable is a USB sound card too, for its headset jack. Plugged in after
  boot, it takes card 2. A rule that goes by number moves the sound to the
  pad and sets its controls to full. The rule used instead: a DAC is the
  first USB card from 2 up with a playback device that isn't a connected
  pad's. A pad is known by its vendor and product, from SDL's GUID.
  check-dac runs the rule.
  Playback is read from /dev/snd/pcmC<n>D0p. This kernel has no verbose
  ALSA procfs, so /proc's pcm0p is absent.
- **A DAC counts only after 2 s.** A pad's sound card must be known as a pad
  first, and the pads are looked for once a second. There is a second
  reason: a KTMicro DAC opened at once after a plug-in fails with "unable to
  start PCM stream".
- **Only card 2 is routed.** plastron's pcm.usb names hw:2,0. A DAC on
  another number stays unused and is logged. With one OTG port, that takes a
  hub. A pad present at boot takes card 0 and moves HDMI and the codec down.
  Those two are named, not numbered, so they still work.

## Backlight

- **The floor is 17, and the rungs are equal ratios to 255.** That is about
  28% a step, as brightness is perceived in ratios. The floor and the rungs
  are the Pixel 2's. The Pixel 2's device tree has a brightness-levels table
  that sends 1 to 17 to the same output. So the Brick's ladder spends four
  rungs on one brightness there. Driving the Pixel 2's PWM directly, 1000 ns
  is black. The ARC-S's levels are linear (ROCKNIX patch 0015). The same
  floor and rungs suit its panel.

## CPU governor

- **performance for the Saturn and the ST-V, ondemand for the rest.** Both
  systems run on Yabanjin. Yabanjin's threads keep each core under
  ondemand's 80% trigger, so the clock sits at 1.1-1.2 GHz.

  The measurement is paced headless runs on the device: 60 frames a second,
  3,000 frames, in ABBA order. The share of frames over 16.7 ms:

  | Game | performance | ondemand |
  |---|---|---|
  | Burning Rangers | 0.38-0.42% | 1.12-1.29% |
  | Panzer Dragoon Saga | 0.33-0.42% | 0.67-0.71% |
  | Fighting Vipers and Virtua Fighter 2 | 0.67-1.21% | 0.67-1.21%, about even |

  Under performance, median frames are 15-40% shorter. The device runs 5-8 C
  warmer, up to 75 C, where the second trip caps the clock. schedutil, and
  ondemand at 50%, do no better than ondemand at 80% (0.9-2.3%).
- **Back to ondemand when the launcher starts past 25 s of uptime.** A
  launcher that stops during a Saturn or ST-V game otherwise comes back on
  performance until the next game ends. Earlier than 25 s is the boot.
  There, plastron's S01governor holds performance until the splash goes,
  20 s at most.

## Button maps

Each map is per system and core. It is read from the core's own source at
the commit shipped. Each core puts a console's buttons on different RetroPad
buttons.

| Core | Buttons | Source |
|---|---|---|
| mgba | A = A, B = B | TortOS v2.1.1's |
| genesis_plus_gx | 6-button: Y = A, B = B, A = C, L = X, X = Y, R = Z, SELECT = MODE; Master System and Game Gear: B = 1, A = 2 | b7e79b3, libretro.c; core/input_hw/input.h |
| fbneo | columns: bottom B, A, R; top Y, X, L; then R2, L2 | libretro/FBNeo 384609f, retro_input.cpp |
| picodrive | B = B, A = C, X = Y, Y = A, L = X, R = Z | libretro/picodrive 1890c29, platform/libretro/libretro.c |
| mednafen_supergrafx | A = I, B = II, Y = III, X = IV, L = V, R = VI, L2 = Mode | beetle-supergrafx-libretro 9c11dcd, libretro.cpp |
| nestopia | A = A, B = B, X and Y its own turbo | libretro/nestopia f1e02d1, libretro/libretro.cpp |
| gambatte | A = A, B = B | gambatte-libretro 77f2567, libgambatte/libretro/libretro.cpp |
| snes9x | the SNES's own names | libretro/snes9x fae2fea, libretro/libretro.cpp |
| mednafen_ngp | B = A, A = B | TortOS v2.1.1's, a50d5ac, libretro.c |
| pcsx_rearmed | B = Cross, A = Circle, X = Triangle, Y = Square | pcsx_rearmed 7b0e8f8, frontend/libretro.c |
| yabanjin | B = A, A = B, R = C, Y = X, X = Y, L = Z, L2 = L, R2 = R | PitiBatou/yabanjin e2dfc325 (v0.5.3), yabause/src/libretro/libretro.c |
| yabanjin_stv | the Saturn's places: B, A, R switches 1-3; Y, X, L switches 4-6; Select the coin; L3, R3 Test and Service | PitiBatou/yabanjin e2dfc325 (v0.5.3), yabause/src/libretro/libretro.c |
| armnes | A = A, B = B, X and Y its own turbo, L3 the Disk System's next side | MagnominusGit/armNES 12655bb (v1.5), libretro/libretro.c |
| armsnes | the SNES's own names, L3 and R3 its turbo L and R | MagnominusGit/armSNES eae880e (v1.1), libretro/libretro.c |
| armgba | A = A, B = B, L = L, R = R, X and Y its own turbo | MagnominusGit/armGBA a70182a (v2.1.1), libretro/libretro.c |
| armpsx | B = Cross, A = Circle, X = Triangle, Y = Square | MagnominusGit/armPSX 69a7b43 (v1.1), libretro/libretro.c |

## The disc mark

- **On screen, never the device's LEDs, and no read-error mark.** A light on
  the device would confuse. Dumps are expected to be good. The mark is one
  small icon, by the low-battery dot's example. It tells the player that a
  load is under way.
- **Bottom right.** The performance overlay has the top left. The battery
  dot has the top right. The notices have the bottom middle. The bottom
  right is also where consoles have put their loading marks.
- **Data reads only.** Beetle PSX lights its drive for CD audio too. That
  would keep the mark on through a whole PC Engine CD soundtrack. The
  SuperGrafx patch counts a read from its seek to its last sector.
- **Data reads, not each console's own light.** The Mega-CD's BIOS keeps its
  access LED on while CD audio plays. In Bari-Arm it is on throughout. So
  Genesis Plus GX's own LED report is replaced: the mark follows its drive
  playing or seeking on a data track.
- **The PlayStation's mark leaves out streams.** PCSX ReARMed's report leaves
  out reads with XA sound on. armPSX's comes from its Mednafen drive. Beetle PSX
  lights its drive whenever it isn't stopped. Ours counts a read, or a seek
  to one, and leaves out reads with XA sound on and CD audio. Those are the
  music and movies a game streams as it plays.
- **Shown 0.4 s past the last read.** A load comes in bursts. A mark that
  went out between them would flash rather than say "loading".
- **A turning disc, steady.** Two bands of light sweep round it. A still
  stripe on the disc looks off. A flickering disc hides its turning.
- **The Famicom Disk System's card is yellow and flickers, with the side on
  its label.** Nestopia has auto-insert: disk 1 side A at start. It has no
  auto-flip, and L1 changes the side. armNES turns the disk to the side the BIOS asks for, and Z
  (L3) turns it by hand. The light is on while the drive's motor runs with a
  disk in it. The card is the medium, not Nintendo's Disk-kun.
- **Four cores are built here, at the commits of the prebuilt binaries they
  replace.** They are Nestopia, Genesis Plus GX, PCSX ReARMed and Beetle
  SuperGrafx. Each carries a patch. PCSX ReARMed is built as the buildbot
  builds it (ari64 dynarec, NEON GPU), with GCC 15.2 in place of 12.3.

  Core time a frame, over 30 s of the same game:

  | Game | Built here | Prebuilt |
  |---|---|---|
  | WipEout 3 | 3.80 ms | 3.77 ms |
  | Bari-Arm | 7.98 ms | 7.88 ms |
  | Gunstar Heroes | 12.01 ms | 12.07 ms |

## Quick saves

- **The quick slot is the newest state's at a game's start.** There is no
  new setting to keep per game. A quick load right after starting takes back
  the last save.
- **Quick saves are on Select+R2 and L2.** The slot is on MENU+Left and
  Right. A Quick Save row moves on to the next slot.
- **The quick slots are named from the menu's own slots 1 and 2.** Quick
  saves are off when the two names don't share a shape. A quick save to a
  file that no slot shows is one the player can't load from the menu.
  check-quick holds both.
- **Next Slot moves on only past a slot that holds a state.** So a quick
  load always takes the newest back. The row is named Quick Save, with Same
  Slot or Next Slot. It is not named "Auto": that is the resume slot's name
  in the save strip.
- **The ARC-S has its own "In a game" Controls page.** Six rows fit. So
  three things give way to the hotkeys:
  - POWER, which is on Anywhere's page;
  - SELECT's Muse in the menu;
  - the turbo row's "for some systems" note.
- **The performance overlay's rows are on the in-game Info page.** They sit
  beside the memory and battery that the overlay reports on. MENU+Up and
  MENU+Down change the level without the menu. They stop at Off and Full
  rather than wrap.

## Controllers

- **A pad's key includes its unique id.** Without it two DualShock 4s are
  one key and share a player.
- **A pad seen twice keeps one player.** A Bluetooth pad reconnecting can be
  open twice for a moment. That puts one DualShock 4 on players 2 and 3.
- **Sensor and touchpad halves are not pads.** SDL lists a DualShock 4's
  motion sensors and touchpad as pads of their own, two entries each.
- **A pad that went while paused is not reported on resume.** The menu
  shows it already. By then the report is stale: the pad may have another
  player.
- **No 4-player adapter on the 32X.** None of its 40 games plays four.
- **No Auto on the Sega CD.** There is no list for it.
- **The Saturn's Auto is the disc's own word, not a list.** Every Saturn disc
  lists its peripherals in its boot header. 'T' stands for the 6Player.
  Sega's DTS newsletter required it of games for more than two players. So
  Yabanjin decides from the header.

  Sega required every game to work with a 6Player on port 1. So a one-player
  disc that lists it, such as Quake, plays the same. The tests:
  - 8 of the test games list the 6Player.
  - Bomberman, Soukyuu Gurentai and Madden 97 show the same pictures with it
    on and off, under the bench's one-player script.
  - With it and four pads, Saturn Bomberman offers four human players.
    Without it, it offers two.

## Core options

- **The core option cache grows with library.db.** A cache of upstream's
  fixed size holds 48 options for every system together. Past 48, an option
  never reaches the core. The menu reads the database, so it still shows
  the option as set. Per-output defaults and the adapters' Auto add more
  options.

## Two editions

- **Legacy Cores and Armulator are one card, chosen by Settings' Cores row.**
  Both core sets ship. The arm cores run the NES, Famicom Disk System, SNES,
  Game Boy, Color, Advance and PlayStation shelves. Headless on the ARC-S,
  armNES, armSNES and armGBA run 1.4 to 3.4 times as fast as Nestopia, Snes9x
  and mGBA. The Saturn stays on Yabanjin in both.
- **Legacy Cores is the default.** An updated card plays as it did until the
  player chooses.
- **Feature parity: both editions show the same rows.** A look is diatom's
  wherever diatom can draw it, and the cores run plain. A row only a core can
  do sets both cores' options at once, so one choice holds in both. A feature
  one edition lacks is dropped from both: the Super Game Boy, which armGBA
  doesn't have.
- **The NES's signal is the core's.** nes_ntsc and armNES's filter make the
  picture from each pixel's palette entry and emphasis bits, which only the
  core has. Every other console's Video Signal is diatom's, on frames its
  check holds to blargg's pixels.
- **armNES's RGB and Monochrome follow nes_ntsc's setups by what each
  parameter does.** armNES models the signal its own way, so nes_ntsc's
  numbers don't apply as such. RGB has no artifacts, fringing or bleed:
  S-Video's luma and each pixel's own colour. Monochrome has no colour: the
  composite luma alone.
- **The NES palettes are Nestopia's on both.** armNES's own CXA2025AS (US) and
  Digital Prime are other tables, the first up to 26 levels a channel away. A
  patch gives armNES Nestopia's, US, JP and Digital Prime. Royaltea's table is
  the same in both.
- **Interframe Blending is diatom's, after mGBA's libretro port.** Simple and
  Smart give mGBA's pixels exactly, the two ghostings within one step of 31.
  Gambatte's accurate LCD Ghosting weighs the picture three frames back as if
  it were the last one (77f2567, its history ring steps the wrong way), so
  mGBA's order is the one used.
- **SNES Crop Overscan's Off is Snes9x's Auto.** armSNES's Shown gives the
  same picture. Snes9x's own Off adds black lines to most games.
- **The Game Boy's Auto and GBC are the core's.** The Color's boot ROM picks
  the colours. The other palettes are diatom's, on either core's greys.
- **Save states are kept by core.** diatom puts another core's states aside
  at a game's start and brings this one's back (its RIKUGAME.md). An edition
  changed and changed back loses none.
- **CD systems take .cue, .chd and .m3u.** Those are Redump's and MAME's
  formats, and every CD core opens them. ST-V and Arcade keep MAME's zips.
- **Only the edition in use is in memory.** TortOS names its cores in `PREMAP`
  and diatom opens no others. Changing the edition starts both again, so no
  core of the other one stays. `make check-profiles` holds each edition to
  diatom's limit of sixteen.
- **Built from their release tags with plastron's toolchain.** CMake comes
  from plastron's Buildroot host, with the arm cores' own -O3. armNES and
  armGBA, each built twice, gave the same file.
- **The arm cores' own button combos are off.** MENU and the hotkeys do that
  work, and a combo could fire in play.
- **The arm cores' Frame Skip stays Off.** diatom reports an underrun for the
  frames fast forward hides. armPSX's Auto skips the buffer drawn after that
  report, which the game shows a frame later, in the frame diatom shows. The
  picture freezes: on the ARC-S, Sexy Parodius gives 0 new pictures in 240
  shown frames at 2x, 3x and 4x on Auto, and 240 on Off. armSNES and armGBA
  give the same pictures at about the same speed either way.

## Defaults

- **Overlays on the panel are on until chosen otherwise.** The default is
  the first by name that is not Int., Glow or Dark Grey. On HDMI there is
  none until chosen.
- **The add-on shelves, arcade and Saturn share their console's CRT
  overlays.** The Saturn and PlayStation share the Mega Drive's. Arcade
  shares them though many arcade games are vertical. The ST-V is an arcade
  board and shares the Arcade shelf's.
- **HDMI starts consoles and arcade at Aspect with Scanlines.** It starts
  handhelds at Integer with LCD Grid. The core options are in
  rikugame_core_profiles.c.
- **The Black Belt themes replace Plain Jane and Fancy Pants.** EU is first, so the
  setting of an unknown or removed set lands on it.

## Themes

- **A theme is a card set with a palette.** Upstream's UI Theme row already
  picks the card set, and its comment leaves room for menu colours to join
  it. One row picks the whole look.
- **The palette is read where ui.h names its colours.** Every screen follows
  the theme without a change of its own. With TortOS's palette, the shelf, a
  game list and the menu are identical pixel for pixel to upstream's drawing.
- **The systems keep their accents in every theme.** The rule under a logo,
  the rail and the glow still tell the shelves apart.
- **Segata White's frame is a texture drawn once per menu size.** Drawn as
  one line per column, it took about 700 draw calls a frame and the menus
  felt slow on the ARC-S.
- **Segata White shades side cards instead of fading them.** A card faded
  toward a light ground reads as washed out, not as further away.
- **ChaOS Pixel Cards is ChaOS's code, not a redrawing of it.** Its files are
  kept as ChaOS has them, with their changes listed at their top, so a newer
  ChaOS can be compared file to file. Pixel Names and Pixel Burst are left
  out: Pixel Burst redraws the shared screens in its own style.
- **The pixel cards run at ChaOS's Normal speed, without its speed row.**
- **The light version's letters are dark.** ChaOS draws a name in its logo's
  cream; on a cream ground most names disappeared.

## Games on several discs

- **Playlists are written on the card, beside the discs.** There the player
  sees them and can change them. A playlist always wins over the discs it
  lists, and that includes the player's own playlists. A playlist is written
  once: one that the player changed is theirs.
- **A disc that comes later joins its playlist.** Without this, discs copied
  in two sittings leave the later ones hidden. The playlist doesn't list
  them, and the only way to them is editing the file.

  A playlist is taken as still ours when it holds nothing but its game's
  "(Disc N)" files, one a line. It is then written again with every disc. A
  comment, a quoted name or any other file makes it the player's.

  The cost: a line that the player removed from one of ours comes back
  while its disc is on the card.
- **The lowest disc's save is copied, not moved.** The playlist is a new
  game to the core, which names a save after the file it loads. A game
  played disc by disc keeps its progress on the disc where the player saved
  it. The next disc starts empty. So the lowest disc is the likeliest to
  hold the progress. The other saves stay, under their own names.
- **The disc last in is kept for each game and sent at the start.** This
  uses diatom's `set_initial_image`. The reason is in diatom's DECISIONS.md,
  Games on several discs.
- **The Disc row chooses, then A puts the disc in.** The other way is a swap
  on every press. A game sees the tray open and close for each swap. A
  Saturn can leave the game for its CD player when the tray opens.
- **Folders are found without a stat for every game.** On exFAT, readdir
  says no type. A stat for each game makes the library scan 0.95 s of the
  boot with card 2 in. So a name that a game or a track would have is passed
  over.

## Play Activity and Performance (Over The Hare)

- **Today and the games first,** as on the Switch's activity page: the day's
  games, then the charts.
- **The device sends rows, the page draws.** 368 sessions and 34 sets make
  one reply. The charts, notes and per-range sums are the browser's work. So
  the launcher does no more than read the database and the set files.
- **Unlock times are in rows of our own.** They are `rgchv.<game>.<id>` rows
  holding a unix time. They sit beside TortOS's `chv.` rows, whose value and
  sync stay as they are. An achievement without such a row has no day. The
  page says how many there are.
- **Badges are `#b` lines in the set file.** They come from RA's
  `BadgeName`, which the fetch already receives. Both readers skip unknown
  `#` lines. A set file without badge lines shows its achievements' points
  instead. Sets are fetched on a game's first play. Deleting a set file
  fetches it again, with badges.
- **Names are read per request from the lists**, not through
  `rg_names_load`. That function keeps one shelf's lists in globals for the
  scanner and the box art scraper.
- **A recording's verdict** comes from its half-second readings. A reading
  is good when it is within 3 % of the game's rate.
  - Full speed: over 98 % of the readings are good.
  - Brief slowdowns: over 90 %.
  - Struggling: below that.

  The battery estimate takes 12.8 Wh. That is the 3,472 mAh the ARC-S's
  battery measures full, at 3.7 V.
- **Shelf colours in the charts:** each shelf has its accent. The exception
  is two shelves in view with close colours, such as the PC Engine and its
  CD. The less played one then turns round the colour wheel.
- **The tab is not in the address.** Hare's hash is the folder being
  browsed.

## Replays

- **Requested by a file in /tmp, taken at the shelf.** The benchmark runs on
  a PC over SSH. TortOS alone can hand diatom a game with the display, the
  sound and the governor as in play. Only the shelf's loop looks for the
  file, so a request never interrupts a game or a menu.
- **A launch of its own, not `launch`'s.** The shelf's launch belongs to the
  game under the cursor: its state, picture, achievements, quick-save slots
  and Play Activity session. A replay has none of them. Its game need not be
  under the cursor.
- **A replay that loses the emulator starts it again**, as the shelf's
  launch does on its fallback. Otherwise one crash fails every replay after
  it, until a game is started by hand.
- **MENU ends a replay.** Each of the in-game menu's rows (Save, Load,
  Reset, the options) would change what is replayed or write the player's
  data. The menu also reads the game under the cursor.

## Wired transfer and Bluetooth

- **Down To The Wire follows usb0's carrier and the cable's power.** Turning
  Wi-Fi off leaves an address on wlan0. Going by that address, Down To The
  Wire would never come.
- **Bluetooth is always reported as present; hci0 means on.** plastron's stop
  removes hci0. A test for hci0 would hide the menu once Bluetooth is off,
  with no way to turn it on again.

## Start-up (sd/arcs/launch.sh)

- **Few process starts before the launcher.** Each start costs 5 to 15 ms on
  this CPU while the boot runs. The ones avoided come to 93 ms.
- **Old logs are shifted in the background.** In line, the renames take 260
  ms of the boot on TrimUI's firmware.
- **Mesa's shader cache is on the card, capped at 64 MB.** It is on the card
  because the root is read-only. Mesa's default limit is 1 GB.

## Shelf Order

- **The order is applied where systems.cfg is read.** The shelves, their
  views and their textures are parallel arrays. Sorting the list before the
  scan keeps them aligned for free; a change of order rescans, as a transfer
  does.
- **The row is a setting of our grouped menu, not an upstream row.** Eric's
  row table and settings struct stay as they are.
- **Makers sort by name, with Arcade after them.** The Arcade shelf holds many
  makers' boards.

## Our screens stay in main.c

- **The Display, Info and Controllers screens, and the per-output helpers,
  stay in main.c as self-contained `RikuGame:` blocks.** They read main.c's
  `app` and its static helpers. `app` is defined in main.c, with about 50
  uses in 220 lines. Moving the blocks out means exporting `app`, or writing
  a callback adapter larger than the code moved. Both edit more of
  upstream's code than they remove.

  A merge of upstream's v2.2.0 conflicts in three small hooks threaded
  through its functions (menu_build, sysmenu_key, gm_build). It never
  conflicts in these blocks: big blocks conflict only when upstream edits at
  their edges. v2.2.1 merges with no conflict.
