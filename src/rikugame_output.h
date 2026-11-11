/* RikuGame: keep Scaling (display.<TAG>), Shader (look.<TAG>) and the Display
 * screen's core options (coreopt.<TAG>.<option>) per output. The device picks
 * which keys are per output and where the TV's are stored (plat_output_key),
 * and what the TV starts from (plat_output_default); without HDMI both are
 * no-ops and every key behaves as upstream's. RIKUGAME.md lists the hooks. */
#ifndef RIKUGAME_OUTPUT_H
#define RIKUGAME_OUTPUT_H

#include <stdbool.h>
#include <stddef.h>

#include "db.h"

/* Read a setting for the current output: its own value, else the output's
 * default; false if neither. `key` is the plain key. */
bool rg_setting_get(db *d, const char *key, char *out, size_t n);

/* Rewrite a plain key, in place, as the current output's before saving */
void rg_setting_key(char *key, size_t n);

#endif
