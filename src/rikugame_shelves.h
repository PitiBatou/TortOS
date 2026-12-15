/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The order of the shelves on the systems row, chosen under User Interface:
 * by release date (systems.cfg's own order), A to Z, by maker, most played or
 * recently played. Favorites stays first, and Lore and Muse last, as they are
 * added after the order is applied. */
#ifndef RIKUGAME_SHELVES_H
#define RIKUGAME_SHELVES_H

#include "config.h"

/* The order in use, read from the device database ("shelf_order"). */
void rg_shelves_load(void);

/* Its name, as the row shows it. */
const char *rg_shelves_name(void);

/* The next (d > 0) or previous order, going round, saved. */
void rg_shelves_step(int d);

/* Puts the systems in the order in use. Systems that tie keep their order in
 * systems.cfg. Played and recent read Play Activity's sessions, so the
 * sessions must have been recovered first (stats_recover). */
void rg_shelves_sort(systems_cfg *s);

/* A system's maker, by its tag, for "By Maker"; "Other" for one not listed. */
const char *rg_shelves_maker(const char *tag);

#endif
