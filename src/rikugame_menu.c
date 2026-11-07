/* RikuGame: the TortOS menu in groups. See src/rikugame_menu.h. */
#include <stddef.h>

#include "rikugame_menu.h"

bool rg_menu_on = true;
int  rg_menu_page;

#define END (-1)

/* Each page, in order. Group rows sit on the top level only. */
static const int PAGE_TOP[] = {
	PM_XFER, PM_WIFI, PM_BT,
	RG_SOUND, RG_UI, RG_ACCOUNTS, RG_LIBRARY, RG_SETTINGS, RG_ABOUT, END
};
static const int PAGE_SOUND[]    = { PM_AUDIO, PM_CHANNELS, END };
static const int PAGE_UI[]       = { PM_THEME, PM_DIR, END };
static const int PAGE_ACCOUNTS[] = { PM_ACHIEVEMENTS, PM_SS, END };
static const int PAGE_LIBRARY[]  = { PM_SCRAPE, PM_STATS, END };
static const int PAGE_SETTINGS[] = { PM_CLOCK, PM_SLEEP, PM_HDMI, END };
static const int PAGE_ABOUT[]    = { PM_ABOUT, PM_CONTROLS, END };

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

/* A page's rows that the device has. A group with one row shows that row in
 * its place, and none, nothing. Settings also takes any upstream row the
 * table doesn't place, so a new row is never lost. */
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
		} else if (has(avail, na, *list)) {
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
	int k;

	for (k = 0; k < n && k < PM_ROWS; k++) avail[k] = ids[k];
	return page_rows(u, rg_menu_page, avail, k, ids);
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
