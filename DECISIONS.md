# Decisions: TortOS on the RG ARC-S

Why the ARC-S code is the way it is, with the measurement or source behind
each choice. The code says what it does; this says why the numbers are what
they are. RIKUGAME.md maps where we differ from upstream; RECORDS.md (outside
the repos) keeps the full dated history.

## Display

- **The picture is turned on the GPU every frame.** A turned present holds
  the panel's full 60 fps (measured on this GPU, 2026-10-01).
- **The first present after the splash is shown twice.** SDL's first frame on
  a display it did not own at start never reaches the panel: filmed on
  2026-10-01, the logo went black for exactly one second, the shelf's
  heartbeat redraw. The frame is still in the texture, so the second showing
  costs one copy.
- **HDMI asks for 60 Hz explicitly.** Given only a size, SDL took the first
  mode of that size: 1080p30 and 720p50 were lit on an LG TV, so half the
  frames never showed (2026-11-09).
- **The HDMI cable is read from sysfs, not by probing the TV.** 1000 reads
  took 70 ms on the device (2026-11-01).
- **A cable reading must hold for a second.** A plug bounces: the picture and
  the sound moved back and forth, the sound several times at every change
  (2026-11-01). A reading after a second or more without one is taken at
  once: the in-game menu, the first to ask after a game, opened on the old
  screen otherwise (2026-11-02).
- **HDMI sound follows the EDID, not the ELD control.** dw-hdmi fills the ELD
  only while the output is lit, so the copy made at the plug is empty: the
  sound moved to the TV at the first plug and never again (2026-11-01). The
  EDID test is the kernel's own, drm_detect_monitor_audio.

## Input

- **Buttons are mapped by the codes each cap sends.** Measured with evtest on
  2026-10-30: A, B, X, Y send EAST, SOUTH, NORTH, WEST (305, 304, 307, 308).
  The device tree's own labels have A and B the other way round.
- **Input nodes are found in one pass, closing none.** Closing an evdev node
  waits out an RCU grace period, 10 to 50 ms each while the boot is busy; the
  old scan spent about 190 ms of the boot in close() (2026-10-02).
- **Built-in devices are matched by name too.** A GameSir pad plugged in at
  boot took their places (2026-11-08).
- **No settle wait before input.** The keys come straight from the kernel;
  the Brick's 350 ms wait caught nothing here (2026-10-02).
- **MENU is reported when FUNCTION comes up**, unless a volume key came in
  between, as FUNCTION plus volume is brightness. It costs a tap's length
  before a menu opens; accepted 2026-10-01.

## Sound

- **The RK817's volume is not inverted.** 0-255, 255 is 0 dB and 0 is -95 dB,
  0.375 dB a step (read with amixer, 2026-10-01 and 2026-10-30). It has no
  switch, so 0 is the cut.
- **The speaker and headphone windows are the Pixel 2's,** checked on the
  ARC-S and kept (2026-11-14). On the Pixel 2 they were set by ear with a
  game playing, the register stepped over SSH until each end was called:
  - speaker: full volume comfortable and undistorted, so position 20 is raw
    255; the floor walked up from raw 140 (148 and 156 too quiet, 164 too
    quiet beside 172), 172 called right for position 1: about 31 dB, 1.6 dB
    a press;
  - headphones (Apple EarPods): raw 244 the top, full volume a step too far;
    the floor walked down from 172, 6 dB at a time, too loud until raw 76:
    about 63 dB, 3.3 dB a press. A less sensitive pair will want another
    floor.
  As attenuation: speaker 0-87, headphones 11-188.
- **HDMI's window:** level 20 at 0 dB, as a TV has its own volume, level 1 at
  -40 dB; fine on a TV (2026-11-28).
- **A USB DAC is chosen by what it is, not by being card 2.** A DualShock 4
  by cable is a USB sound card too (its headset jack): plugged in after boot it
  took card 2, the sound moved to it and its controls were set to full
  (2026-11-12). A DAC is the first USB card from 2 up with a playback
  device that isn't a connected pad's (vendor and product from SDL's GUID);
  check-dac runs the rule. Playback is read from /dev/snd/pcmC<n>D0p: this
  kernel has no verbose ALSA procfs, so /proc's pcm0p is absent.
- **It counts only after 2 s.** A pad's sound card must be known as a pad
  first, and the pads are looked for once a second. Opened at once after a
  plug-in, the KTMicro failed with "unable to start PCM stream" (2026-11-07).
- **Only card 2 is routed** (plastron's pcm.usb names hw:2,0). A DAC on
  another number stays unused and is logged. With one OTG port that takes a
  hub; a pad present at boot takes card 0 and moves HDMI and the codec down,
  which are named, not numbered, so they still work.
- **Plug the DAC before its headphones.** With headphones already in it, a
  plug-in froze the device once (2026-11-12, log lost); likely the OTG port's
  power or ground, not looked into.

## Backlight

- **The floor is 17, and the rungs are equal ratios to 255** (about 28% a
  step, as brightness is perceived in ratios). The device tree's
  brightness-levels table sends 1 to 17 to the same output, so the Brick's
  ladder spent four rungs on one brightness (reported 2026-10-02); driving
  the PWM directly, 1000 ns was black. These are the Pixel 2's; the ARC-S's
  levels are linear (ROCKNIX patch 0015), and its floor and rungs were
  checked on the ARC-S and kept (2026-11-14).

## CPU governor

- **performance for the Saturn and the ST-V, both on Yabanjin; ondemand for
  the rest** (2026-11-20).
  Yabanjin's threads keep each core under ondemand's 80% trigger, so it sat
  at 1.1-1.2 GHz. Paced headless runs on the device (60 frames a second,
  3,000 frames, in ABBA order) under performance, against ondemand: Burning
  Rangers 0.38-0.42% of frames over 16.7 ms against 1.12-1.29%, Panzer
  Dragoon Saga 0.33-0.42% against 0.67-0.71%, Fighting Vipers and Virtua
  Fighter 2 about even (0.67-1.21% both); median frames 15-40% shorter; 5-8 C
  warmer (up to 75 C, where the second trip caps the clock). schedutil and
  ondemand at 50% did no better than ondemand at 80% (0.9-2.3%).
- **Back to ondemand when the launcher starts past 25 s of uptime:** a
  launcher that went during a Saturn or ST-V game came back on performance
  until the next game ended. Earlier is the boot, where plastron's
  S01governor holds performance until the splash goes (20 s at most).

## Button maps

Each map is per system and core, read from the core's own source at the
commit shipped, as each core puts a console's buttons on different RetroPad
buttons:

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

## The disc mark

- **On screen, never the device's LEDs; no read-error mark** (Bap,
  2026-11-23): a light on the device would confuse, and dumps are expected
  to be good. One small icon, by the low-battery dot's example, so a
  player knows a load is under way.
- **Bottom right:** the performance overlay has the top left, the battery
  dot the top right and the notices the bottom middle; it is also where
  consoles have put their loading marks.
- **Data reads only:** Beetle PSX lights its drive for CD audio too, which
  would keep the mark on through a whole PC Engine CD soundtrack. Our
  SuperGrafx patch counts a read from its seek to its last sector.
- **Data reads, not each console's own light:** the Mega-CD's BIOS keeps its
  access LED on while CD audio plays (Bari-Arm: on throughout), so Genesis
  Plus GX's own LED report is replaced by its drive playing or seeking on a
  data track; PCSX ReARMed's leaves out reads with XA sound on, the music
  and movies a game streams as it plays.
- **Shown 0.4 s past the last read:** a load comes in bursts, and a mark
  that went out between them would flash rather than say "loading".
- **A turning disc, steady** (Bap, 2026-11-24): its first, flickering form
  had a still white stripe that looked off; the disc now turns, two bands of
  light sweeping round it, and the flicker went, as it hid the turning.
- **The Famicom Disk System's card flickers, with the side on its label**
  (Bap, 2026-11-24: a yellow disk, flickering, and the side if it can be
  had). Nestopia has auto-insert (disk 1 side A at start) but no auto-flip;
  L1 changes the side. The card is the medium, not Nintendo's Disk-kun.
- **Four cores built here now, at the commits shipped before:** Nestopia,
  Genesis Plus GX and PCSX ReARMed join Beetle SuperGrafx. Measured against
  the binaries they replace over 30 s of the same game (core time a frame):
  WipEout 3 3.80 against 3.77 ms, Bari-Arm 7.98 against 7.88, Gunstar Heroes
  12.01 against 12.07; PCSX ReARMed built as the buildbot did (ari64
  dynarec, NEON GPU), with GCC 15.2 for 12.3.

## Quick saves

- **The quick slot is the newest state's at a game's start:** no new setting
  to keep per game, and a quick load right after starting takes back the
  last save.
- **Quick saves on Select+R2 and L2, the slot on MENU+Left and Right, and a
  Quick Save row for moving on to the next slot** (Bap, 2026-11-23).
- **The quick slots are named from the menu's own slots 1 and 2,** and quick
  saves are off when the two names don't share a shape: a quick save to a
  file no slot shows is one the player can't load from the menu. check-quick
  holds both.
- **Next Slot moves on only past a slot that holds a state,** so a quick load
  always takes the newest back. Named Quick Save, Same Slot or Next Slot:
  "Auto" is the resume slot's name in the save strip.
- **The ARC-S's own "In a game" Controls page:** six rows fit, so POWER
  (on Anywhere's page), SELECT's Muse in the menu and the turbo row's "for
  some systems" note gave way to the hotkeys.
- **The performance overlay's rows on the in-game Info page,** beside the
  memory and battery it reports on; MENU+Up and MENU+Down change the level
  without the menu, and stop at Off and Full rather than wrap.

## Controllers

- **A pad's key includes its unique id.** Two DualShock 4s were one key and
  shared a player without it.
- **A pad seen twice keeps one player.** A Bluetooth pad reconnecting can be
  open twice for a moment; a DualShock 4 ended on players 2 and 3
  (2026-11-08).
- **Sensor and touchpad halves are not pads.** SDL lists a DualShock 4's
  motion sensors and touchpad as pads of their own, two entries each.
- **A pad that went while paused is not reported on resume.** The menu
  showed it already, and the report was stale for a pad since reassigned
  (2026-11-08).
- **No 4-player adapter on the 32X:** none of its 40 games plays four. No
  Auto on the Sega CD: there is no list for it.
- **The Saturn's Auto is the disc's own word, not a list.** Every Saturn disc
  lists its peripherals in its boot header, 'T' for the 6Player (Sega's DTS
  newsletter asked it of games for more than two), so Yabanjin decides. Sega
  required every game to work with a 6Player on port 1, so a one-player disc
  that lists it (Quake) plays the same: 8 of the test games list it, and
  Bomberman, Soukyuu Gurentai and Madden 97 showed the same pictures with it
  on and off under the bench's one-player script.
  With it and four pads Saturn Bomberman offers four human players, two without.

## Core options

- **The core option cache grows with library.db.** Upstream's held 48 for
  every system together: past it an option never reached the core while the
  menu, which reads the database, still showed it set, and per-output
  defaults and the adapters' Auto add more.

## Defaults

- **Overlays on the panel are on until chosen otherwise:** the first by name
  that is not Int., Glow or Dark Grey. On HDMI, none until chosen.
- **The add-on shelves, arcade and Saturn share their console's CRT overlays**
  (the Saturn and PlayStation the Mega Drive's), though many arcade games are
  vertical. The ST-V, an arcade board, shares the Arcade shelf's.
- **HDMI starts consoles and arcade at Aspect with Scanlines, handhelds at
  Integer with LCD Grid**, with the core options in rikugame_core_profiles.c.
- **Console Logos replace Plain Jane and Fancy Pants**, EU first, so an
  unknown or removed set's setting lands on it.

## Games on several discs

- **Playlists written on the card, beside the discs** (Bap, 2026-11-25),
  where the player sees and can change them; a playlist always wins over the
  discs it lists, the player's own included. Written once: one the player
  changed is theirs.
- **A disc that comes later joins its playlist** (2026-11-28): discs copied
  in two sittings left the later ones hidden behind a playlist that didn't
  list them, with no way to them but editing the file. A playlist that holds
  nothing but its game's "(Disc N)" files, one a line, is taken as still
  ours and written again with every disc; a comment, a quoted name or any
  other file makes it the player's. The cost: a line the player removed from
  one of ours comes back while its disc is on the card.
- **The lowest disc's save, copied, not moved**: the playlist is a new game
  to the core, whose save is named after the file it loads. A game played
  disc by disc kept its progress on the disc where the player saved it, and
  the next disc started empty, so the lowest is the likeliest to hold it; the
  others stay, under their own names.
- **The disc last in, kept a game and sent at the start** (diatom's
  `set_initial_image`; the reason is in diatom's DECISIONS.md, Games on
  several discs).
- **The Disc row chooses, then A puts the disc in** rather than every press
  swapping: a game sees the tray open and close for each swap, and a Saturn
  can leave the game for its CD player when the tray opens.
- **Folders found without a stat for every game**: on exFAT readdir says no
  type, and the library scan was 0.95 s of card 2's boot (2026-11-13); a name
  a game or a track would have is passed over.

## Play Activity and Performance (Over The Hare)

- **Today and the games first** (Bap, 2026-11-24, on the mockup), as the
  Switch's activity page: the day's games, then the charts.
- **The device sends rows, the page draws.** 368 sessions and 34 sets make
  one reply; the charts, notes and per-range sums are the browser's work, so
  the launcher does no more than read the database and the set files.
- **Unlock times in rows of our own** (`rgchv.<game>.<id>`, unix time) beside
  TortOS's `chv.` rows, whose value and sync stay as they are. Achievements
  earned before have no day; the page says how many.
- **Badges as `#b` lines in the set file**, from RA's `BadgeName`, which the
  fetch already receives. Both readers skip unknown `#` lines. A set fetched
  before has none (sets are fetched on a game's first play), so its
  achievements show their points instead; deleting a set file fetches it
  again with badges.
- **Names read per request from the lists**, not through `rg_names_load`,
  which keeps one shelf's lists in globals for the scanner and the box art
  scraper.
- **A recording's verdict:** Full speed when over 98 % of its half-second
  readings are within 3 % of the game's rate, Brief slowdowns over 90 %,
  Struggling below. The battery estimate takes 12.8 Wh, the 3,472 mAh
  measured full (2026-11-14) at 3.7 V.
- **Shelf colours in the charts:** each shelf's accent, except where two in
  view are close (the PC Engine and its CD): the less played one turns round
  the colour wheel.
- **The tab is not in the address:** Hare's hash is the folder being browsed.

## Replays

- **Asked for by a file in /tmp, taken at the shelf** (Bap, 2026-11-27): the
  benchmark runs on the PC over SSH, and TortOS alone can hand diatom a game
  with the display, the sound and the governor as in play. Only the shelf's
  loop looks, so a request never interrupts a game or a menu.
- **A launch of its own, not `launch`'s.** The shelf's launch belongs to the
  game under the cursor: its state, picture, achievements, quick-save slots
  and Play Activity session. A replay has none of them, and its game need
  not be under the cursor.
- **A replay that loses the emulator starts it again**: only the shelf's
  launch did, on its fallback, so one crash failed every replay after it
  until a game was started by hand.
- **MENU ends a replay.** The in-game menu's rows (Save, Load, Reset, the
  options) would each change what is replayed or write the player's data, and
  the menu reads the game under the cursor.

## Wired transfer and Bluetooth

- **Down To The Wire follows usb0's carrier and the cable's power.** Turning
  Wi-Fi off leaves an address on wlan0, so going by it, Down To The Wire never
  came (2026-11-02).
- **Bluetooth is always reported as present; hci0 means on.** plastron's stop
  removes hci0, and a test for it hid the menu once Bluetooth was off, so it
  couldn't be turned on again (2026-11-01).

## Start-up (sd/arcs/launch.sh)

- **Few process starts before the launcher.** Each is 5 to 15 ms on this CPU
  while the boot runs; they added up to 93 ms (2026-10-01).
- **Old logs are shifted in the background.** In line, the renames took 260
  ms of the boot on TrimUI's firmware (2026-10-02).
- **Mesa's shader cache is on the card, capped at 64 MB** (its default limit
  is 1 GB), as the root is read-only.

## Our screens stay in main.c

- **The Display, Info and Controllers screens, and the per-output helpers,
  stay in main.c as self-contained `RikuGame:` blocks.** They read main.c's
  `app` (defined in main.c, about 50 uses in 220 lines) and its static
  helpers; moving them out means exporting `app` or a callback adapter
  larger than the code moved, both editing more of Eric's code than they
  remove. A trial merge of v2.2.0 (2026-11-12) conflicted in three small
  hooks threaded through his functions (menu_build, sysmenu_key, gm_build),
  never in these blocks: big blocks conflict only when he edits at their
  edges. 2.2.1 merged with no conflict.
