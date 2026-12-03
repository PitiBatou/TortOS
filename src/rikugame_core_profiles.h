/* The cores' profiles on the RG ARC-S: each core's map of the ARC's
 * buttons, in-game Options, 4-Player Adapter, which Options the Display
 * screen keeps per output, and what HDMI starts from. Data and lookups, no
 * device; src/device/arcs.c hands them to the launcher (plat_options,
 * plat_pad_options, plat_input_map, plat_output_key, plat_output_default,
 * plat_output_coreopts). See rikugame_core_profiles.c. */
#ifndef RIKUGAME_CORE_PROFILES_H
#define RIKUGAME_CORE_PROFILES_H

#include <stdbool.h>

#include "platform.h"

/* Libretro device ids sent as rikugame_port<N>, from the cores' sources */
#define DEV_JOYPAD         "1"     /* RETRO_DEVICE_JOYPAD */
#define DEV_SNES_MULTITAP  "257"   /* armSNES libretro.c: DEVICE_LR_MULTITAP */
#define DEV_MD_EA_4WAY     "1025"  /* Genesis Plus GX libretro.c: RETRO_DEVICE_MDPAD_3B_WAYPLAY */
#define DEV_MD_TEAMPLAYER  "1537"  /* Genesis Plus GX libretro.c: RETRO_DEVICE_MDPAD_3B_TEAMPLAYER */

/* The in-game Options for a system and its core, or NULL */
const plat_opt *rg_core_options(const char *tag, const char *core, int *count);
/* The 4-Player Adapter row for a system and its core, or NULL */
const plat_opt *rg_core_adapters(const char *tag, const char *core, int *count);
/* Sets what Auto selects for the game starting, from its res/multitap listing:
 * "on" (the SNES's Multitap), "team" or "ea" (the Mega Drive's), or "" for
 * plain pads. */
void rg_core_adapter_auto(const char *adapter);
/* What the PC Engine's 6-Button Pad Auto selects for the game starting:
 * 6 buttons when it is listed in res/pad6, else 2. */
void rg_core_pad6_auto(bool listed);
/* The core options for every player's pad, 6 buttons or 2 */
const char *rg_core_pad6_options(bool six);
/* The button map with the 6-button pad on (Diatom's SETMAP) */
const char *rg_core_pad6_map(void);

/* The button map for a system and core (Diatom's SETMAP), or NULL */
const char *rg_core_input_map(const char *tag, const char *core);

/* Whether an option is kept per output: one the Display screen shows, or one
 * a value there sets with it */
bool rg_core_output_option(const char *name);
/* Step through a "key=value;key=value" list: copy the next pair into key and
 * value and return the rest, or NULL when no pair is left. A segment without
 * '=' is skipped; key and value are cut to their buffers. */
const char *rg_more_next(const char *m, char *key, size_t kn, char *value, size_t vn);

/* What a value of one of those sets with it ("key=value;..."), or NULL */
const char *rg_core_value_more(const char *key, const char *value);
/* Whether a tag is a handheld's, which HDMI starts at Integer with LCD Grid
 * rather than Aspect with Scanlines */
bool rg_core_handheld(const char *tag);

/* The disc mark a shelf's core can drive, as diatom's port numbers them (1 a
 * disc, 2 the Famicom Disk System's card), or 0: only a core that reports
 * its drive light (libretro's LED 1) has one */
int rg_core_disc_mark(const char *tag, const char *core);
/* HDMI's starting core options: a system's tag, option and value each */
typedef struct { const char *tag, *key, *value; } rg_core_preset;
int rg_core_hdmi_presets(const rg_core_preset **presets);
/* The core options held on every output, after every stored one: the cores'
 * own NTSC filters, off, where diatom's look is the Video Signal */
int rg_core_held(const rg_core_preset **presets);
/* The value a Video Signal saved under an old core's NTSC option takes under
 * the option that now draws it, named in *to; NULL when the key isn't such
 * an option or the signal has no match */
const char *rg_core_ntsc_from(const char *key, const char *value, const char **to);

#endif
