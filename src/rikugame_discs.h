/* Games on several discs.
 *
 * A shelf that takes .m3u playlists gets one for every game whose discs sit
 * loose as "<name> (Disc N).<ext>", two discs or more, at its top level or
 * in a game's own folder: "<name>.m3u", the discs by number, one a line,
 * written once. The first time, the cover and the battery save of the lowest
 * disc that has one are copied to the playlist's name, as the playlist is a
 * new game to the shelf and to the core. A disc any .m3u in its folder lists
 * is not a game of its own, so a playlist always wins over its discs. A disc
 * that comes after its game's playlist joins it, while the playlist is still
 * as it was written: nothing in it but that game's discs, one a line.
 *
 * In a game, diatom reports the discs ("DISCS\tcount=\tindex=\tpath=") and
 * the in-game menu's Disc row chooses one (SETDISC). The disc last in is kept
 * per game (rgdisc.<tag><TAB><file> in library.db, "<index><TAB><path>") and
 * the game starts on it next time, so a state made on disc 2 resumes with
 * disc 2 in. */
#ifndef RIKUGAME_DISCS_H
#define RIKUGAME_DISCS_H

#include <stdbool.h>
#include <stddef.h>

/* Before a shelf's folder is read: playlists written where they are missing,
 * and what the folder's playlists list, for rg_discs_listed. `folder` is the
 * shelf's under `roms_root`; `exts` its extensions. */
void rg_discs_prepare(const char *roms_root, const char *folder, const char *exts);

/* Whether a .m3u in `dir` lists `name` (a file at that folder's top level) */
bool rg_discs_listed(const char *dir, const char *name);

/* The game about to start: the disc it starts on, sent to diatom */
void rg_discs_starting(const char *tag, const char *rom);

/* No game of the player's is starting (a replay): the disc diatom reports
 * from here on is kept for no game */
void rg_discs_forget(void);
/* A line from diatom; DISCS is ours */
void rg_discs_line(const char *line);

/* The game's discs as diatom last said, 0 for a game on one; `cur` the disc
 * in and `want` the one the Disc row has chosen, from 0 */
int rg_discs_count(int *cur, int *want);

/* The Disc row: -1 and +1 choose, 0 puts the chosen disc in (or chooses the
 * next when it is the one in). Returns whether anything changed. */
bool rg_discs_key(int step);

/* The Disc row's value, "2 of 4" or "Insert 3 of 4" */
const char *rg_discs_label(void);

/* Pure, for the check: the name without its " (Disc N)" tag and extension,
 * and N; false for a name with no such tag */
bool rg_discs_parse(const char *name, char *key, size_t kn, int *disc);

#endif
