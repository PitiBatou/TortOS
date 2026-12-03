/* The TortOS menu in groups. See src/rikugame_menu.h. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "rikugame_menu.h"

bool rg_menu_on = true;
bool rg_menu_no_update;
int  rg_menu_page;

#define END (-1)

/* The shelves' order's name (src/rikugame_shelves.c). Weak, so check-menus
 * links without it and shows the default. */
const char *rg_shelves_name(void) __attribute__((weak));
/* The edition's (src/rikugame_edition.c), weak for the same reason */
const char *rg_edition_name(void) __attribute__((weak));

bool rg_menu_setting(int id)
{
	return id == RG_SHELVES || id == RG_EDITION;
}

/* Each page, in order. Group rows sit on the top level only. */
static const int PAGE_TOP[] = {
	PM_XFER, PM_WIFI, PM_BT,
	RG_SOUND, RG_UI, RG_ACCOUNTS, RG_LIBRARY, RG_SETTINGS, RG_ABOUT, END
};
static const int PAGE_SOUND[]    = { PM_AUDIO, PM_CHANNELS, END };
static const int PAGE_UI[]       = { PM_THEME, PM_DIR, RG_SHELVES, END };
static const int PAGE_ACCOUNTS[] = { PM_ACHIEVEMENTS, PM_SS, END };
static const int PAGE_LIBRARY[]  = { PM_SCRAPE, PM_STATS, END };
static const int PAGE_SETTINGS[] = { PM_CLOCK, PM_SLEEP, PM_HDMI, RG_EDITION, END };
static const int PAGE_ABOUT[]    = { PM_ABOUT, PM_UPDATE, PM_CONTROLS, END };

static const struct { int id; const char *name; const int *rows; } GROUPS[] = {
	{ RG_SOUND,    "Sound",    PAGE_SOUND },
	{ RG_UI,       "User Interface", PAGE_UI },
	{ RG_ACCOUNTS, "Accounts", PAGE_ACCOUNTS },
	{ RG_LIBRARY,  "Library",  PAGE_LIBRARY },
	{ RG_SETTINGS, "Settings", PAGE_SETTINGS },
	{ RG_ABOUT,    "About",    PAGE_ABOUT },
};
#define NGROUPS ((int)(sizeof GROUPS / sizeof GROUPS[0]))

static bool in_list(const int *list, int r)
{
	for (; *list != END; list++)
		if (*list == r) return true;
	return false;
}

bool rg_menu_placed(pm_row r)
{
	int g;

	if (in_list(PAGE_TOP, r)) return true;
	for (g = 0; g < NGROUPS; g++)
		if (in_list(GROUPS[g].rows, r)) return true;
	return false;
}

static bool is_group(int id)
{
	int g;

	for (g = 0; g < NGROUPS; g++)
		if (GROUPS[g].id == id) return true;
	return false;
}

/* Whether the device has this row now: upstream's list says. */
static bool has(const pm_row *avail, int n, int r)
{
	int k;

	for (k = 0; k < n; k++)
		if ((int)avail[k] == r) return true;
	return false;
}

/* Unavailable rows and empty groups are left out, single-row groups inlined,
 * and unclassified upstream rows go in Settings. */
static int page_rows(const sys_ui *u, int page, const pm_row *avail, int na,
                     pm_row *out)
{
	const int *list = PAGE_TOP;
	int g, k, n = 0;

	for (g = 0; g < NGROUPS; g++)
		if (GROUPS[g].id == page) list = GROUPS[g].rows;
	for (; *list != END; list++) {
		if (is_group(*list)) {
			pm_row tmp[PM_ROWS];
			int m = page_rows(u, *list, avail, na, tmp);

			if (m == 1)     out[n++] = tmp[0];
			else if (m > 1) out[n++] = (pm_row)*list;
		} else if (rg_menu_setting(*list) || has(avail, na, *list)) {
			out[n++] = (pm_row)*list;
		}
	}
	if (page == RG_SETTINGS)
		for (k = 0; k < na; k++)
			if (!rg_menu_placed(avail[k])) out[n++] = avail[k];
	return n;
}

int rg_menu_rows(const sys_ui *u, pm_row *ids, int n)
{
	pm_row avail[PM_ROWS];
	int k, m = 0;

	for (k = 0; k < n && k < PM_ROWS; k++)
		/* ScreenScraper only in a build with its developer pair */
		if (!(rg_menu_no_update && ids[k] == PM_UPDATE) && !(ids[k] == PM_SS && !u->ss_have))
			avail[m++] = ids[k];
	return page_rows(u, rg_menu_page, avail, m, ids);
}

void rg_menu_row(const sys_ui *u, int id, menu_row *r)
{
	int g;

	(void)u;
	for (g = 0; g < NGROUPS; g++)
		if (GROUPS[g].id == id) {
			*r = (menu_row){ GROUPS[g].name, ">", true };
			return;
		}
	if (id == RG_SHELVES) {
		*r = (menu_row){ "Shelf Order", rg_shelves_name ? rg_shelves_name() : "Release Date",
		                 true };
		return;
	}
	if (id == RG_EDITION) {
		*r = (menu_row){ "Cores", rg_edition_name ? rg_edition_name() : "Legacy Cores", true };
		return;
	}
	switch (id) {
	/* Beside ScreenScraper under Accounts, named by its service the same way */
	case PM_ACHIEVEMENTS: r->label = "RetroAchievements"; break;
	/* A page you read, not a setting: what each button does */
	case PM_CONTROLS:     r->label = "Button Guide"; break;
	/* Under User Interface, which already says "UI" */
	case PM_THEME:        r->label = "Theme"; break;
	case PM_DIR:          r->label = "Direction"; break;
	default: break;
	}
}

const char *rg_menu_heading(void)
{
	int g;

	for (g = 0; g < NGROUPS; g++)
		if (GROUPS[g].id == rg_menu_page) return GROUPS[g].name;
	return "TortOS";
}

/* ---- the system menu --------------------------------------------------- */

int rg_system_rows(const sys_ui *u, sm_row *ids, int n)
{
	static const sm_row order[] = { SM_SORT, SM_DISPLAY, RG_SM_PADS, SM_BOXART, SM_RESCAN, SM_GAMES };
	sm_row in[SM_ROWS];
	int i, k, m = 0;

	for (i = 0; i < n && i < SM_ROWS; i++) in[i] = ids[i];
	/* Upstream's rows the device has, in this order, ours after Display where
	 * the system has it; Core goes, into the quiet line */
	for (k = 0; k < (int)(sizeof order / sizeof order[0]); k++) {
		if (order[k] == RG_SM_PADS) {
			if (u->rg_pads) ids[m++] = RG_SM_PADS;
			continue;
		}
		for (i = 0; i < n; i++)
			if (in[i] == order[k]) { ids[m++] = order[k]; break; }
	}
	return m;
}

const char *rg_core_name(const char *id)
{
	static const struct { const char *id, *name; } names[] = {
		{ "nestopia", "Nestopia" },           { "snes9x", "Snes9x" },
		{ "gambatte", "Gambatte" },           { "mgba", "mGBA" },
		{ "genesis_plus_gx", "Genesis Plus GX" }, { "picodrive", "PicoDrive" },
		{ "mednafen_supergrafx", "Beetle SuperGrafx" },
		{ "mednafen_ngp", "Beetle NeoPop" },  { "pcsx_rearmed", "PCSX ReARMed" },
		{ "fbneo", "FinalBurn Neo" },         { "yabanjin", "Yabanjin" },
		{ "yabanjin_stv", "Yabanjin ST-V" },
		{ "armnes", "armNES" },               { "armsnes", "armSNES" },
		{ "armgba", "armGBA" },               { "armpsx", "armPSX" },
	};
	size_t i;

	if (!id) return "";
	for (i = 0; i < sizeof names / sizeof names[0]; i++)
		if (!strcmp(names[i].id, id)) return names[i].name;
	return id;
}

void rg_system_row(const sys_ui *u, int id, menu_row *r, menu_bufs *b)
{
	if (id == SM_DISPLAY) {
		*r = (menu_row){ "Display", ">", true };
	} else if (id == (int)RG_SM_PADS) {
		*r = (menu_row){ "Controllers", ">", true };
	} else if (id == SM_GAMES) {
		snprintf(b->d, sizeof b->d, "%d %s  \xc2\xb7  %s", u->game_count,
		         u->game_count == 1 ? "game" : "games", rg_core_name(u->sys_core));
		*r = (menu_row){ b->d, NULL, false };
	}
}

int rg_system_sort_row(void) { return 0; }
