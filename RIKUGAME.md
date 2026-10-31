# RikuGame: TortOS on the Anbernic RG ARC-S

This is the `arc-s` branch of TortOS, part of RikuGame (陸亀, "tortoise"),
a port of TortOS, diatom and plastron to the Anbernic RG ARC-S. It adds the
device's file, `src/device/arcs.c` (its panel, buttons, sound, battery,
cable and per-system button maps), `sd/arcs/launch.sh`, the `arcs` payload
in `mk/payload.sh`, and one optional hook in shared code
(`plat_input_map`). Its libretro cores are TortOS v2.1.1's own.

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
