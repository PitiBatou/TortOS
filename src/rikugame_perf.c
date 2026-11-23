/* The performance overlay's choices: src/rikugame_perf.h */
#include "rikugame_perf.h"

#include <stdio.h>
#include <string.h>

#include "db.h"
#include "notice.h"
#include "platform.h"

static const char *const NAMES[RG_PERF_LEVELS] = { "Off", "FPS", "Graph", "Full" };

int rg_perf_level(void)
{
	int v = db_get_int(db_dev(), "perf.level", 0);

	return v >= 0 && v < RG_PERF_LEVELS ? v : 0;
}

void rg_perf_level_set(int level)
{
	db_set_int(db_dev(), "perf.level", (level % RG_PERF_LEVELS + RG_PERF_LEVELS) % RG_PERF_LEVELS);
	plat_perf_changed();
}

const char *rg_perf_level_name(int level)
{
	return level >= 0 && level < RG_PERF_LEVELS ? NAMES[level] : NAMES[0];
}

bool rg_perf_record(void)
{
	return db_get_int(db_dev(), "perf.record", 0) != 0;
}

void rg_perf_record_set(bool on)
{
	db_set_int(db_dev(), "perf.record", on ? 1 : 0);
	plat_perf_changed();
}

/* Up from Full and down from Off stay put: a step past either end would
 * wrap round to the far one */
void rg_perf_line(const char *l)
{
	int was = rg_perf_level(), now = was;
	char p[1100];

	if (!strncmp(l, "HOTKEY\tkey=perf_more", 20))      now = was < RG_PERF_LEVELS - 1 ? was + 1 : was;
	else if (!strncmp(l, "HOTKEY\tkey=perf_less", 20)) now = was > 0 ? was - 1 : was;
	else return;
	if (now != was) rg_perf_level_set(now);
	snprintf(p, sizeof p, "%s/notice.dtov", P_USERDATA);
	if (notice_render("Performance", rg_perf_level_name(now), p))
		plat_resident_line("OVERLAY\tpath=%s\tms=1200", p);
}
