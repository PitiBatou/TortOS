/* The ARC-S's "In a game" controls page: src/rikugame_controls.h */
#include "rikugame_controls.h"

int rg_controls_game(menu_row *out)
{
	int n = 0;

	out[n++] = (menu_row){ "MENU",         "Menu, +Left/Right slot", false };
	out[n++] = (menu_row){ "SELECT+R1/L1", "FF/rewind, held",        false };
	out[n++] = (menu_row){ "SELECT+R2/L2", "Quick save/load",        false };
	/* Turbo as upstream's page has it; POWER is on Anywhere's */
	out[n++] = (menu_row){ "X/Y/L2/R2",    "Turbo A/B/L1/R1 *",      false };
	out[n++] = MENU_NOTE("* for some systems");
	return n;
}
