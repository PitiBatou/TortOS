/* The ARC-S's "In a game" page of MENU > Controls: the hotkeys are Select's
 * (diatom's src/rikugame_hotkeys.h), and MENU with Left or Right picks the
 * quick save slot. Set with ctl_set_game_page. */
#ifndef RIKUGAME_CONTROLS_H
#define RIKUGAME_CONTROLS_H

#include "menu.h"

int rg_controls_game(menu_row *out);

#endif
