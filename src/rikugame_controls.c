/* The ARC-S's "In a game" controls page: src/rikugame_controls.h */
#include "rikugame_controls.h"

int rg_controls_game(menu_row *out)
{
	int n = 0;

	out[n++] = (menu_row){ "MENU",         "Menu",               false };
	out[n++] = (menu_row){ "MENU+d-pad",   "L/R slot, U/D perf", false };
	out[n++] = (menu_row){ "SELECT+R1/L1", "FF/rewind, held",    false };
	out[n++] = (menu_row){ "SELECT+R2/L2", "Quick save/load",    false };
	/* Turbo as upstream's page has it, its "for some systems" note left out
	 * for room; POWER is on Anywhere's page */
	out[n++] = (menu_row){ "X/Y/L2/R2",    "Turbo A/B/L1/R1",    false };
	return n;
}
