/* RikuGame: the core options sent at launch (src/platform.c): every row the
 * database holds reaches the list, however many systems have options (a
 * fixed 48 for all of them together cut the rest off), globals before a
 * system's own, and a change is read again after plat_coreopts_changed.
 * Links the real platform.c against a stand-in database. */
#include <stdio.h>
#include <string.h>

#include "../src/db.h"
#include "../src/platform.h"

const char *P_ROOT = "/tmp", *P_CARD = "/tmp", *P_ROMS = "/tmp", *P_USERDATA = "/tmp",
           *P_SHARED = "/tmp", *P_WEB = "/tmp", *P_FONT = "/tmp";
bool device_power_pressed(void) { return false; }

/* The stand-in library.db: 30 systems, 4 options each (120 rows), and one
 * global option given a per-system value on the last system */
static int g_gen;   /* bumped to change a value */
db *db_lib(void) { return NULL; }
void db_each_prefix(db *d, const char *prefix, db_each_fn fn, void *ctx)
{
	char key[64], val[32];
	int t, o;

	(void)d;
	if (strcmp(prefix, "coreopt.")) return;
	if (!fn("coreopt..shared_opt", "global", ctx)) return;
	for (t = 0; t < 30; t++)
		for (o = 0; o < 4; o++) {
			snprintf(key, sizeof key, "coreopt.T%02d.opt%d", t, o);
			snprintf(val, sizeof val, "v%d_%d_%d", t, o, g_gen);
			if (!fn(key, val, ctx)) return;
		}
	if (!fn("coreopt.T29.shared_opt", "own", ctx)) return;
}

static int fails;
static void ck(int cond, const char *what) { if (!cond) { printf("  FAIL %s\n", what); fails++; } }

int main(void)
{
	int n, i, last = -1, first = -1;
	char want[32];

	n = plat_coreopt_count("T29");
	ck(n == 6, "the last system gets the global and all five of its own");
	for (i = 0; i < n; i++) {
		const char *kv = plat_coreopt("T29", i);

		if (!strncmp(kv, "shared_opt=", 11)) { if (first < 0) first = i; last = i; }
	}
	ck(first == 0 && !strcmp(plat_coreopt("T29", 0), "shared_opt=global"), "the global first");
	ck(last == n - 1 && !strcmp(plat_coreopt("T29", n - 1), "shared_opt=own"),
	   "the system's own value after it, so it wins");
	ck(!strcmp(plat_coreopt("T29", 4), "opt3=v29_3_0"), "a late system's last option is there");
	ck(plat_coreopt_count("T00") == 5, "the first system too");
	ck(plat_coreopt_count("NONE") == 1, "a system with none gets the global alone");

	g_gen = 1;
	ck(!strcmp(plat_coreopt("T05", 1), "opt0=v5_0_0"), "cached until told of a change");
	plat_coreopts_changed();
	snprintf(want, sizeof want, "opt0=v5_0_1");
	ck(!strcmp(plat_coreopt("T05", 1), want), "read again after plat_coreopts_changed");

	if (fails) { printf("\n%d core option check(s) failed\n", fails); return 1; }
	printf("ok: 121 options over 30 systems, all sent, globals first\n");
	return 0;
}
