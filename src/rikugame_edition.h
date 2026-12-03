/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The two editions in one card: Legacy Cores and Armulator (MagnominusGit's
 * arm cores). Settings' Cores row chooses. A shelf whose core differs names
 * both in systems.cfg's core field, Legacy's first: `nestopia,armnes`. */
#ifndef RIKUGAME_EDITION_H
#define RIKUGAME_EDITION_H

#include <stdbool.h>

/* The edition in use, read from the device database ("edition"): Legacy
 * Cores until chosen. Read before systems.cfg. */
void rg_edition_load(void);

/* Armulator is in use */
bool rg_edition_arm(void);

/* Its name, as the row shows it */
const char *rg_edition_name(void);

/* The other edition, saved. The shelves are read again after it. */
void rg_edition_step(void);

/* A core field of systems.cfg, cut in place to the edition's core. A field
 * with one core is left alone. */
void rg_edition_core(char *core);

#endif
