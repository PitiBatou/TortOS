/* Menu grouping and labels; actions remain in upstream sysmenu_key.
 * Unclassified upstream rows appear in Settings and fail check-menus until
 * assigned. SDL-free; see RIKUGAME.md for hook locations. */
#ifndef RIKUGAME_MENU_H
#define RIKUGAME_MENU_H

#include <stdbool.h>

#include "sys_menu.h"

/* The group rows, numbered past upstream's rows so the two never meet. A
 * group with one row shows that row in its place. */
enum {
	RG_SOUND = PM_ROWS + 1, RG_UI, RG_ACCOUNTS, RG_LIBRARY,
	RG_SETTINGS, RG_ABOUT,
	RG_SHELVES,   /* a setting of ours, not a group: the shelves' order */
	RG_EDITION,   /* the same: Legacy Cores or Armulator */
	RG_END
};

/* Whether a row of ours is a setting, stepped where it stands, rather than a
 * group that opens a page. */
bool rg_menu_setting(int id);

/* On by default; menu-check turns it off to hold upstream's flat menu to
 * upstream's own checks. */
extern bool rg_menu_on;

/* True where the device can't update itself (plat_system_update): System
 * Update is left out of every page. */
extern bool rg_menu_no_update;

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

/* Console shelf rows, optional Controllers included, with game count and core
 * in a non-selectable footer. Display and Controllers save
 * next-launch settings. Favorites and Muse retain their existing menus. */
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
