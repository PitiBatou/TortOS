/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "rikugame_premap.h"

#include <stdio.h>
#include <string.h>

const char *rg_premap(const systems_cfg *s)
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
