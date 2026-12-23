/* RikuGame: the Arcade shelf's boards.
 *
 * The Arcade shelf stays one shelf, one folder and one tag. Its row first
 * shows board cards (All, CPS, Neo Geo, Cave, ... the makers, the two eras),
 * and a board's card opens a row of that board's sets. res/arcade/shelves.txt
 * gives each set its board, res/arcade/boards.txt the boards in order; both
 * come from the workspace's workbench/names/arcade-shelves.py.
 *
 * A board card is a game_entry whose name and file start with RG_ARC_MARK,
 * a byte no file name has. main.c's hooks keep such cards from launching,
 * favoriting or opening an info screen. */
#ifndef RIKUGAME_ARCADE_H
#define RIKUGAME_ARCADE_H

#include <stdbool.h>
#include <stddef.h>
#include "config.h"
#include "library.h"

#define RG_ARC_MARK  '\x01'
#define RG_ARC_BOARDS (-1)   /* the row of boards */
#define RG_ARC_ALL    (-2)   /* every set, as one shelf */

/* Whether `s` is the shelf with boards: the ARC tag, and a board list under
 * `root`/res/arcade. Loads the lists the first time. */
bool rg_arcade_is(const char *root, const system_cfg *s);

/* Keeps a scanned list as the shelf's sets and puts the boards' row in its
 * place. Takes the list's memory; a list with no sets is left empty. */
void rg_arcade_take(game_list *l);

/* Fills an empty list with a level: RG_ARC_BOARDS, RG_ARC_ALL or a board.
 * `cursor` gets the card to stand on: the board just left, on the way back.
 * Returns false when memory runs out, with the list left empty. */
bool rg_arcade_fill(game_list *l, int board, int *cursor);

/* The level the shelf shows now. */
int rg_arcade_level(void);

/* Whether an entry is a board card, and the level it opens. */
bool rg_arcade_card_opens(const game_entry *e, int *level);

/* The board that shows `file`; RG_ARC_ALL for a set on none. */
int rg_arcade_board_of(const char *file);

/* Every set on the shelf, whatever level it shows. */
const game_list *rg_arcade_sets(void);

/* A board card's file in a card set: "ARC-CPS.png", or "ARC.png" for All and
 * the way back. False for an entry that is not a board card. */
bool rg_arcade_card_file(const char *name, char *out, size_t n);

/* Puts the board cards back in front, in their order, after a sort. */
void rg_arcade_pin(game_list *l);

#endif
