/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shelves' order (src/rikugame_shelves.c): each order on a small set of
 * systems, the sessions written as Play Activity writes them, and the order
 * kept in the device database. */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "../src/db.h"
#include "../src/rikugame_shelves.h"

static int fails;
static void ck(int cond, const char *what)
{
	if (!cond) { printf("  FAIL %s\n", what); fails++; }
}

#define DEV "/tmp/rikugame-shelves-dev.db"
#define LIB "/tmp/rikugame-shelves-lib.db"

static void scrub(void)
{
	const char *base[] = { DEV, LIB };
	const char *suf[] = { "", "-wal", "-shm" };
	char p[160];
	unsigned i, j;

	db_shutdown();
	for (i = 0; i < 2; i++)
		for (j = 0; j < 3; j++) {
			snprintf(p, sizeof p, "%s%s", base[i], suf[j]);
			unlink(p);
		}
	db_init(DEV, LIB, NULL);
}

/* systems.cfg's order: NES, MD, PCE, SAT, ARC, PS */
static void load(systems_cfg *s)
{
	static const char *const sys[][2] = {
		{ "NES", "NES" }, { "MD", "Genesis" }, { "PCE", "TurboGrafx-16" },
		{ "SAT", "Saturn" }, { "ARC", "Arcade" }, { "PS", "PlayStation" },
	};
	int i;

	memset(s, 0, sizeof *s);
	for (i = 0; i < 6; i++) {
		snprintf(s->systems[i].tag, sizeof s->systems[i].tag, "%s", sys[i][0]);
		snprintf(s->systems[i].name, sizeof s->systems[i].name, "%s", sys[i][1]);
	}
	s->count = 6;
}

static void order_is(const char *want, const char *what)
{
	systems_cfg s;
	char got[64] = "";
	int i;

	load(&s);
	rg_shelves_sort(&s);
	for (i = 0; i < s.count; i++)
		snprintf(got + strlen(got), sizeof got - strlen(got), "%s%s", i ? " " : "",
		         s.systems[i].tag);
	if (strcmp(got, want)) printf("  got  %s\n  want %s\n", got, want);
	ck(!strcmp(got, want), what);
}

static void session(long start, const char *tag, long seconds)
{
	char k[128], v[32];

	snprintf(k, sizeof k, "sess.%ld.0.%s\tgame.zip", start, tag);
	snprintf(v, sizeof v, "%ld\tquit", seconds);
	db_set_str(db_lib(), k, v);
}

/* The order as the menu steps it, from Release Date */
static void set_order(const char *name)
{
	int k;

	db_set_str(db_dev(), "shelf_order", "release");
	rg_shelves_load();
	for (k = 0; k < 5 && strcmp(rg_shelves_name(), name); k++) rg_shelves_step(1);
}

int main(void)
{
	long now = (long)time(NULL);

	scrub();
	printf("the shelves' order:\n");

	rg_shelves_load();
	ck(!strcmp(rg_shelves_name(), "Release Date"), "Release Date by default");
	order_is("NES MD PCE SAT ARC PS", "Release Date is systems.cfg's order");

	set_order("A to Z");
	order_is("ARC MD NES PS SAT PCE", "A to Z by the shelf's name");

	set_order("By Maker");
	order_is("PCE NES MD SAT PS ARC", "By Maker: NEC, Nintendo, Sega, Sony, then Arcade");

	set_order("Most Played");
	order_is("NES MD PCE SAT ARC PS", "Most Played with no sessions keeps the release order");
	session(now - 300, "SAT", 600);
	session(now - 200, "PS", 1200);
	session(now - 100, "SAT", 900);
	session(now - 50, "MD", 60);
	order_is("SAT PS MD NES PCE ARC", "Most Played by time, unplayed after in release order");

	set_order("Recently Played");
	order_is("MD SAT PS NES PCE ARC", "Recently Played by the last session's start");

	rg_shelves_step(1);
	ck(!strcmp(rg_shelves_name(), "Release Date"), "the step goes round to Release Date");
	rg_shelves_step(-1);
	rg_shelves_load();
	ck(!strcmp(rg_shelves_name(), "Recently Played"), "the order is kept in the device database");
	db_set_str(db_dev(), "shelf_order", "nonsense");
	rg_shelves_load();
	ck(!strcmp(rg_shelves_name(), "Release Date"), "an unknown order is Release Date");

	ck(!strcmp(rg_shelves_maker("STV"), "Sega"), "the ST-V is Sega's");
	ck(!strcmp(rg_shelves_maker("XYZ"), "Other"), "an unknown tag is Other");

	db_shutdown();
	if (fails) { printf("%d failed\n", fails); return 1; }
	printf("ok: every order, kept and stepped round\n");
	return 0;
}
