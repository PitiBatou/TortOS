/* RikuGame: the cores' profiles on the RG ARC-S: each core's map of the ARC's
 * buttons, in-game Options, 4-Player Adapter, which Options the Display
 * screen keeps per output, and what HDMI starts from. Data and lookups, no
 * device; src/device/arcs.c hands them to the launcher (plat_options,
 * plat_pad_options, plat_input_map, plat_output_key, plat_output_default,
 * plat_output_coreopts). See rikugame_core_profiles.c. */
#ifndef RIKUGAME_CORE_PROFILES_H
#define RIKUGAME_CORE_PROFILES_H

#include <stdbool.h>

#include "platform.h"

/* The in-game Options for a system and the core running it, or NULL */
const plat_opt *rg_core_options(const char *tag, const char *core, int *count);
/* Its 4-Player Adapter, one row, or NULL */
const plat_opt *rg_core_adapters(const char *tag, const char *core, int *count);
/* The game starting is listed (res/multitap) with this adapter: "on" (the
 * SNES's Multitap), "team" or "ea" (the Mega Drive's), or "" for none. What
 * the Auto value sets follows. */
void rg_core_adapter_auto(const char *adapter);

/* The ARC's buttons for a system and core (Diatom's SETMAP), or NULL */
const char *rg_core_input_map(const char *tag, const char *core);

/* An option the Display screen shows, or one a value there sets with it:
 * kept per output */
bool rg_core_output_option(const char *name);
/* What a value of one of those sets with it ("key=value;..."), or NULL */
const char *rg_core_value_more(const char *key, const char *value);
/* A handheld's tag: HDMI starts it at Integer with LCD Grid, not Aspect
 * with Scanlines */
bool rg_core_handheld(const char *tag);
/* HDMI's starting core options, a system's tag, option and value each */
typedef struct { const char *tag, *key, *value; } rg_core_preset;
int rg_core_hdmi_presets(const rg_core_preset **presets);

#endif
