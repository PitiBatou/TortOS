/* RikuGame: a game's name from a list, where its file name says nothing.
 *
 * Arcade sets are named for the emulator ("sf2.zip"), not for people. Two
 * lists give a shelf's games their names, in NextUI's map.txt form - the
 * file, a tab, the name; a name starting with a dot hides the file:
 *
 * - map.txt in the system's Roms folder, written by the player;
 * - TortOS/res/names/<TAG>.txt, shipped: ARC.txt from FinalBurn Neo's dat
 *   (the workspace's workbench/names/arcade-names.py).
 *
 * map.txt wins, line by line. Only the title changes: box art and saves
 * still go by the file's name. A named game sorts by its name.
 *
 * Hooks in upstream's files, each marked "RikuGame" (RIKUGAME.md): scan_all
 * loads a system's lists before lib_scan; lib_scan asks rg_names_apply for
 * each game; the name orders (library.c, sort.h) sort by rg_sort_key; the
 * generated card sets the part in brackets smaller (ui.c, rg_title_split);
 * the box art scraper looks a listed game's cover up by its name
 * (artscrape.c, rg_names_art), as libretro files arcade covers by title.
 *
 * No SDL here. */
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

/* The name libretro files a listed game's cover under: its listed name with
 * the characters a file name can't hold (& * / : ` < > ? \ | ") as '_', as
 * libretro-thumbnails does. False for a game the lists don't name or hide;
 * its own name is used then. `stem` is the file's name without extension. */
bool rg_names_art(const char *stem, char *out, size_t n);

/* Whether the lists hide this game (a BIOS set): it has no cover to fetch.
 * `stem` is the file's name without extension. */
bool rg_names_hidden(const char *stem);

/* Give a game its listed name, by its file in the folder (`sf2.zip`, or a
 * disc folder's name). False when the list hides it. */
bool rg_names_apply(game_entry *g, const char *file);

/* What a game sorts by: its listed name, else its file name, as upstream.
 * A title is always the start of the name unless a list gave it. */
static inline const char *rg_sort_key(const game_entry *g)
{
	size_t n = strlen(g->title);

	return strncmp(g->title, g->name, n) ? g->title : g->name;
}

/* A title's name and its bracketed rest: "1941: Counter Attack (World
 * 900227)" puts "1941: Counter Attack" in `main` and returns "(World
 * 900227)"; NULL, and the whole title in `main`, when there is none. */
const char *rg_title_split(const char *title, char *main, size_t n);

/* The bracketed part's size on a generated card, in card pixels: about 0.7 of
 * the title's 62 */
#define RG_CARD_DETAIL_PT 44

#endif
