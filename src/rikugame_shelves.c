/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "rikugame_shelves.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include "db.h"
#include "stats.h"

typedef enum { ORDER_RELEASE, ORDER_AZ, ORDER_MAKER, ORDER_PLAYED, ORDER_RECENT,
               ORDER_COUNT } order;

static const struct { const char *id, *name; } ORDERS[ORDER_COUNT] = {
	{ "release", "Release Date" },
	{ "az",      "A to Z" },
	{ "maker",   "By Maker" },
	{ "played",  "Most Played" },
	{ "recent",  "Recently Played" },
};

static order g_order;

/* The makers, by the tags the ARC-S's systems.cfg uses. The makers sort by
 * name; Arcade, many makers' boards in one shelf, comes after them. */
static const struct { const char *tag, *maker; } MAKERS[] = {
	{ "NES", "Nintendo" }, { "FDS", "Nintendo" }, { "SFC", "Nintendo" },
	{ "GB", "Nintendo" }, { "GBC", "Nintendo" }, { "GBA", "Nintendo" },
	{ "SMS", "Sega" }, { "MD", "Sega" }, { "GG", "Sega" }, { "SCD", "Sega" },
	{ "32X", "Sega" }, { "SAT", "Sega" }, { "STV", "Sega" },
	{ "PCE", "NEC" }, { "PCECD", "NEC" },
	{ "NGP", "SNK" }, { "NGPC", "SNK" },
	{ "PS", "Sony" },
	{ "ARC", "Arcade" },
};

const char *rg_shelves_maker(const char *tag)
{
	size_t i;

	for (i = 0; i < sizeof MAKERS / sizeof MAKERS[0]; i++)
		if (!strcmp(MAKERS[i].tag, tag)) return MAKERS[i].maker;
	return "Other";
}

void rg_shelves_load(void)
{
	char v[32];
	int i;

	db_get_str(db_dev(), "shelf_order", v, sizeof v, ORDERS[ORDER_RELEASE].id);
	g_order = ORDER_RELEASE;
	for (i = 0; i < ORDER_COUNT; i++)
		if (!strcmp(v, ORDERS[i].id)) g_order = (order)i;
}

const char *rg_shelves_name(void)
{
	return ORDERS[g_order].name;
}

void rg_shelves_step(int d)
{
	g_order = (order)(((int)g_order + (d < 0 ? -1 : 1) + ORDER_COUNT) % ORDER_COUNT);
	db_set_str(db_dev(), "shelf_order", ORDERS[g_order].id);
}

/* What one system sorts by, beside its place in systems.cfg */
typedef struct {
	int  at;          /* its place in systems.cfg, for ties */
	long seconds;     /* played, all time */
	long last;        /* when it was last started, 0 for never */
	const char *name, *maker;
} key;

static int maker_rank(const char *m)
{
	/* Arcade and anything unlisted after the makers */
	return !strcmp(m, "Arcade") ? 1 : !strcmp(m, "Other") ? 2 : 0;
}

static int cmp(const void *pa, const void *pb)
{
	const key *a = pa, *b = pb;
	int c = 0;

	switch (g_order) {
	case ORDER_AZ:
		c = strcasecmp(a->name, b->name);
		break;
	case ORDER_MAKER:
		c = maker_rank(a->maker) - maker_rank(b->maker);
		if (!c) c = strcasecmp(a->maker, b->maker);
		break;
	case ORDER_PLAYED:
		c = (b->seconds > a->seconds) - (b->seconds < a->seconds);
		break;
	case ORDER_RECENT:
		c = (b->last > a->last) - (b->last < a->last);
		break;
	default:
		break;
	}
	return c ? c : a->at - b->at;
}

void rg_shelves_sort(systems_cfg *s)
{
	key *k;
	system_cfg *was;
	int i, j, n = s->count;

	if (g_order == ORDER_RELEASE || n < 2) return;
	k = calloc((size_t)n, sizeof *k);
	was = malloc((size_t)n * sizeof *was);
	if (!k || !was) { free(k); free(was); return; }

	for (i = 0; i < n; i++) {
		k[i].at = i;
		k[i].name = s->systems[i].name;
		k[i].maker = rg_shelves_maker(s->systems[i].tag);
	}
	if (g_order == ORDER_PLAYED || g_order == ORDER_RECENT) {
		int rows = stats_summarize(STATS_ALL, true, (long)time(NULL));

		for (j = 0; j < rows; j++) {
			const char *tag, *file;
			long seconds, longest, last;
			int launches, lost;

			if (!stats_at(j, &tag, &file, &seconds, &launches) ||
			    !stats_extra(j, &longest, &last, &lost))
				continue;
			for (i = 0; i < n; i++)
				if (!strcmp(s->systems[i].tag, tag)) {
					k[i].seconds = seconds;
					k[i].last = last;
				}
		}
	}
	qsort(k, (size_t)n, sizeof *k, cmp);

	memcpy(was, s->systems, (size_t)n * sizeof *was);
	for (i = 0; i < n; i++) s->systems[i] = was[k[i].at];
	free(k);
	free(was);
}
