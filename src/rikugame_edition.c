/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "rikugame_edition.h"

#include <stdio.h>
#include <string.h>

#include "db.h"

static bool g_arm;

void rg_edition_load(void)
{
	char v[16];

	db_get_str(db_dev(), "edition", v, sizeof v, "legacy");
	g_arm = !strcmp(v, "armulator");
}

bool rg_edition_arm(void)
{
	return g_arm;
}

const char *rg_edition_name(void)
{
	return g_arm ? "Armulator" : "Legacy Cores";
}

void rg_edition_step(void)
{
	g_arm = !g_arm;
	db_set_str(db_dev(), "edition", g_arm ? "armulator" : "legacy");
}

void rg_edition_restart(void)
{
	FILE *f = fopen("/tmp/tortos_restart", "w");

	if (f) fclose(f);
}

const char *rg_edition_premap(const systems_cfg *s)
{
	static char out[900];
	size_t n = 0;
	int i, j;

	out[0] = '\0';
	for (i = 0; i < s->count; i++) {
		const char *core = s->systems[i].core;

		if (!core[0]) continue;   /* Favorites and Muse have none */
		for (j = 0; j < i; j++)
			if (!strcmp(s->systems[j].core, core)) break;
		if (j < i || n + strlen(core) + 8 >= sizeof out) continue;
		n += (size_t)snprintf(out + n, sizeof out - n, "%s%s", n ? "," : "\tcores=", core);
	}
	return out;
}

void rg_edition_core(char *core)
{
	char *comma = strchr(core, ',');

	if (!comma) return;
	if (g_arm) memmove(core, comma + 1, strlen(comma + 1) + 1);
	else *comma = '\0';
}
