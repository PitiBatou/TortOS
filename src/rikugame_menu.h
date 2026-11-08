/* RikuGame: the TortOS menu in groups.
 *
 * Upstream's TortOS menu is one flat list (src/sys_menu.h says why each row
 * sits where it does). RikuGame shows it as a short top level - Transfer,
 * Wi-Fi, Bluetooth - and groups: Sound, User Interface, Accounts, Library, Settings,
 * About. Eric's design differs on purpose, so this lives here rather than in
 * his files: which row goes where, the group rows' labels and the few renamed
 * rows. What a row DOES is still upstream's, in main.c's sysmenu_key.
 *
 * The hooks in upstream's files, each marked "RikuGame" (RIKUGAME.md):
 * - sys_menu_tortos_rows hands its list to rg_menu_rows;
 * - sys_menu_build asks rg_menu_row for each row and rg_menu_heading;
 * - sysmenu_key opens a group's page with the same menu.
 *
 * A row upstream adds that this table doesn't place lands at the end of
 * Settings, and make check-menus fails until it is placed.
 *
 * No SDL here: tools/menu-check.c links this file. */
#ifndef RIKUGAME_MENU_H
#define RIKUGAME_MENU_H

#include <stdbool.h>

#include "sys_menu.h"

/* The group rows, numbered past upstream's rows so the two never meet. A
 * group with one row shows that row in its place. */
enum {
	RG_SOUND = PM_ROWS + 1, RG_UI, RG_ACCOUNTS, RG_LIBRARY,
	RG_SETTINGS, RG_ABOUT, RG_END
};

/* On by default; menu-check turns it off to hold upstream's flat menu to
 * upstream's own checks. */
extern bool rg_menu_on;

/* 0 for the top level, else the open group (RG_SOUND ...). */
extern int rg_menu_page;

/* The open page's rows, from the rows the device has (upstream's list, in
 * place). Groups with nothing in them are left out. Returns how many. */
int rg_menu_rows(const sys_ui *u, pm_row *ids, int n);

/* A row's label and value as RikuGame shows them: a group's name with ">",
 * and the renamed rows. */
void rg_menu_row(const sys_ui *u, int id, menu_row *r);

/* The heading for the open page. */
const char *rg_menu_heading(void);

/* Whether the table places this upstream row; for check-menus. */
bool rg_menu_placed(pm_row r);

/* The system menu (a console's shelf; not Favorites' or Muse's, which keep
 * upstream's): Sort By, Display >, Box Art, Rescan Folder, then Games and
 * Core as one quiet line under them, "245 games · Nestopia", which nothing
 * selects. Display opens the in-game Display screen, saving for the system's
 * next game (main.c's display_screen, over the shelf).
 *
 * The hooks: sys_menu_system_rows hands its list to rg_system_rows,
 * sys_menu_build asks rg_system_row for the two rows it changes, sysmenu_key
 * opens Display, and menu_shelf_width finds Sort By with rg_system_sort_row. */
/* Our own row in the system menu: Controllers >, after Display, where the system
 * has controller options (sys_ui's rg_pads); past upstream's sm_row values */
#define RG_SM_PADS ((sm_row)(SM_ROWS + 1))

int  rg_system_rows(const sys_ui *u, sm_row *ids, int n);
void rg_system_row(const sys_ui *u, int id, menu_row *r, menu_bufs *b);
int  rg_system_sort_row(void);

/* A core's name as people know it, from its id in systems.cfg ("mgba" is
 * mGBA); the id itself for one not listed. */
const char *rg_core_name(const char *id);

#endif
