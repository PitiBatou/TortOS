/* RikuGame: display settings kept per output, the device's screen and HDMI.
 *
 * Scaling (display.<TAG>), Shader (look.<TAG>) and the core options on the
 * Display screen (coreopt.<TAG>.<option>) each have a value per output. The
 * device decides which keys are per output and stores the TV's under its
 * own key (plat_output_key), and gives what the TV starts from
 * (plat_output_default); on a device without HDMI both are no-ops and
 * every key is read and written as upstream does.
 *
 * Hooks in upstream's files, each marked "RikuGame": display_load,
 * display_save, gm_cycle_look, opt_current, opt_step and screen_moved in
 * src/main.c; the core option list sent at launch in src/platform.c. */
#ifndef RIKUGAME_OUTPUT_H
#define RIKUGAME_OUTPUT_H

#include <stdbool.h>
#include <stddef.h>

#include "db.h"

/* A setting's value on the current output: its own if set, else the
 * output's default; false if neither. `key` is the setting's plain key. */
bool rg_setting_get(db *d, const char *key, char *out, size_t n);

/* Turn a plain key into the current output's key, in place, before saving. */
void rg_setting_key(char *key, size_t n);

#endif
