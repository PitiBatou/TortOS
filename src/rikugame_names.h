/* RikuGame title mappings: user map.txt overrides res/names/<TAG>.txt per
 * entry; a leading dot hides a file. Sorting and display use the mapped title and
 * cover lookup the sanitized one, while saves and cover storage keep the file
 * name. SDL-free; hook locations and source provenance are in
 * RIKUGAME.md. */
#ifndef RIKUGAME_NAMES_H
#define RIKUGAME_NAMES_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "library.h"

/* The lists for one system, replacing the last system's: `shipped_dir` holds
 * <tag>.txt, and map.txt is in roms_root/folder. Either may be missing. */
void rg_names_load(const char *shipped_dir, const char *roms_root,
                   const char *folder, const char *tag);

/* The same lists for the box art scraper, from the shipped folder the last
 * rg_names_load was given (scan_all runs before any scrape). */
void rg_names_reload(const char *roms_root, const char *folder, const char *tag);

/* The sanitized mapped title for cover lookup. stem excludes the
 * extension. False means unmapped, hidden or truncated; callers handle
 * fallback/skip. */
bool rg_names_art(const char *stem, char *out, size_t n);

/* Whether the lists hide this game (a BIOS set): it has no cover to fetch.
 * `stem` is the file's name without extension. */
bool rg_names_hidden(const char *stem);

/* A game's listed name, by its file in the folder (`sf2.zip`, or a
 * disc folder's name). False when the list hides it. */
bool rg_names_apply(game_entry *g, const char *file);

/* What a game sorts by: its listed name, else its file name, as upstream.
 * A title is always the start of the name unless a list gave it. */
static inline const char *rg_sort_key(const game_entry *g)
{
	size_t n = strlen(g->title);

	return strncmp(g->title, g->name, n) ? g->title : g->name;
}

/* Splits trailing bracket metadata from the title: the main title is copied
 * into main, and the suffix pointer returned, or NULL if absent. */
const char *rg_title_split(const char *title, char *main, size_t n);

/* The bracketed part's size on a generated card, in card pixels: about 0.7 of
 * the title's 62 */
#define RG_CARD_DETAIL_PT 44

#endif
