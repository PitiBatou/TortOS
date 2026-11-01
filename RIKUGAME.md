# RikuGame: TortOS on the Anbernic RG ARC-S

This is the `arc-s` branch of TortOS, part of RikuGame (陸亀, "tortoise"),
a port of TortOS, diatom and plastron to the Anbernic RG ARC-S. It adds the
device's file, `src/device/arcs.c` (its panel, buttons, sound, battery,
cable and per-system button maps), `sd/arcs/launch.sh`, the `arcs` payload
in `mk/payload.sh`, and a few small changes to shared code, listed below.
Its libretro cores are TortOS v2.1.1's own.

## Changes to shared code

Kept small, so upstream merges stay easy. Each optional hook has a weak
default that leaves the Brick and the GKD Pixel 2 as they were.

- `plat_input_map` (`src/platform.c`, `platform.h`): per-system button maps,
  sent to Diatom in place of `turbo.<TAG>`.
- `plat_bt_on_needs_reboot` (`src/bt_menu.c`, `bt_menu.h`): the Bluetooth
  screen's "at the next boot" wording. Likely wrong on the Brick too; if
  upstream changes the string, this hook goes.
- `plat_hdmi_audio_present` (`src/platform.c`, `platform.h`) and the
  `AOUT_HDMI` destination (`src/audioout.c`, `audioout.h`,
  `tools/audioout-check.c`, and `aout_now`, `aout_actual` and `aout_apply` in
  `src/main.c`): HDMI's sound, below Bluetooth and above the speaker.
- `plat_display_changed` (`src/platform.c`, `platform.h`), polled in
  `main()`'s loop and in `menu_run_body()`: an HDMI cable in or out at the
  shelf or in a menu. Screens with loops of their own leave as if B were
  pressed (`screen_gone_back()`, one line after each loop's
  `plat_input_poll`, 19 of them; MENU in `src/keyboard.c`), down to a level
  that can rebuild. A counter, `g_own_textures`, raised around
  `muse_open()`'s screens, makes a menu over Muse close instead of
  rebuilding, as Muse holds its covers as textures. Under the in-game menu the menus
  close back to `game_menu()` instead (`g_in_game_menu`, `g_screen_moved`),
  which drops the paused frame's texture, rebuilds, and opens again, still
  paused; its preview load moved into that loop. `launch()` also rebuilds
  before the in-game menu when the cable moved during the game. All of
  these go through `screen_moved()`, which also forgets Muse's cached Now
  Playing cover (`np_forget()`), as no teardown frees it.
- **A pure move in `src/main.c`, for merges:** the screen teardown and
  rebuild that `launch()` runs around a game without a resident were moved,
  unchanged, into `video_down()` and `video_up()` just above `launch()`, so
  the main loop can run them too. The only edits are the indent and
  `return` becoming `return false` in `video_up()`. An upstream change to
  either block belongs in those functions now.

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
