/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cores diatom opens at start: those of the shelves in systems.cfg, not
 * every file in the cores folder. */
#ifndef RIKUGAME_PREMAP_H
#define RIKUGAME_PREMAP_H

#include "config.h"

/* PREMAP's field, "\tcores=a,b,c": each shelf's core once. "" when there is
 * no shelf. */
const char *rg_premap(const systems_cfg *s);

#endif
