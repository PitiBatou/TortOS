# RikuGame: TortOS on the Anbernic RG ARC-S

This is the `arc-s` branch of TortOS, part of RikuGame (陸亀, "tortoise"),
a port of TortOS, diatom and plastron to the Anbernic RG ARC-S. It adds the
device's file, `src/device/arcs.c` (its panel, buttons, sound, battery,
cable and per-system button maps), `sd/arcs/launch.sh`, the `arcs` payload
in `mk/payload.sh`, and a few small changes to shared code, listed below.
Based on upstream's v2.1.1, and its libretro cores are v2.1.1's own.

## Changes to shared code

Kept small, so upstream merges stay easy. Each optional hook has a weak
default that leaves the Brick and the GKD Pixel 2 as they were. Everything
else on this branch is the ARC-S's own: `src/device/arcs.c`,
`sd/arcs/launch.sh` and this file.

The shared files touched, against upstream, and why (`git diff
v2.1.1 --stat` lists these, with the three above):

| File | What changed |
|---|---|
| `mk/payload.sh` | the `arcs` payload, and `bt-alsa.sh` in it, as for the Brick |
| `mk/build-mgba-bridge.sh` | builds on an x86-64 host: GCC's own `gcc-ar` and `gcc-ranlib` for the LTO objects |
| `src/platform.h`, `src/platform.c` | three optional hooks with weak defaults: `plat_input_map`, `plat_hdmi_audio_present`, `plat_display_changed` |
| `src/platform.h`, `src/platform.c` (more) | the optional hooks `plat_looks`, weak default none: the Looks this device draws; `plat_dmode_hidden`, weak default false: display modes it doesn't offer; `plat_look_default`, weak default 0: the Look a system starts on, by tag |
| `src/game_menu.h`, `src/game_menu.c`, `tools/menu-check.c` | the in-game rows `Overlay`, `Filter` (the Look), `Scaling` (was `Display`), in that order; `Filter` left out when the device has no Looks (`gm_row_at`); `Scaling` quiet when an overlay sets the rect |
| `src/sys_menu.c`, `src/sys_menu.h`, `src/main.c`, `tools/menu-check.c` | the shelf's `Display Mode` row is `Scaling` too; an `HDMI` row in the TortOS menu under `Audio Channels`, there only when `plat_hdmi_mode_label` offers a choice |
| `src/main.c` (more) | `look.<tag>` in library.db, `send_display`, `gm_cycle_look`, the row's width, `plat_look_moved` at the menu's opening, the in-game `Overlay` and `HDMI` rows (`plat_overlay_*`, `plat_hdmi_mode_*`), `plat_overlay_apply` in `send_display`, `dmode_step`, `Set by overlay` in `gm_build` and the width |
| `src/resident.c` | sends `plat_input_map(tag, core)` to Diatom in place of `turbo.<TAG>` |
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
