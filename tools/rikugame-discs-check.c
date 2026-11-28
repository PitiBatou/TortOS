/* Games on several discs (src/rikugame_discs.h), on a made-up shelf in /tmp:
 *
 *     make check-discs
 *
 * "(Disc N)" read from a name; a playlist written for each game of two discs
 * or more, at the top and in a game's folder, the best image a disc, never
 * over one that is there and never for discs a playlist already has; the
 * lowest disc's save and cover under the playlist's name; every disc of a
 * game with a playlist hidden from the shelf; nothing on a shelf without
 * .m3u; a later disc joining a playlist still as written; the disc last in
 * kept and sent at the next start, not a replay's; the Disc row. */
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/db.h"
#include "../src/rikugame_discs.h"

/* platform.c's, which this check does without */
const char *P_CARD;
static char g_sent[4][300];
static int  g_nsent;

bool plat_resident_line(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	if (g_nsent < 4) vsnprintf(g_sent[g_nsent++], sizeof g_sent[0], fmt, ap);
	va_end(ap);
	return true;
}

static int failures;
#define CHECK(c, ...) do { if (!(c)) { printf("  FAIL: " __VA_ARGS__); printf("\n        at line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static char g_root[64], g_card[96], g_shelf[160];

static void put(const char *dir, const char *name, const char *text)
{
	char p[600];
	FILE *f;

	snprintf(p, sizeof p, "%s/%s", dir, name);
	if ((f = fopen(p, "w"))) { fputs(text, f); fclose(f); }
}

static const char *get(const char *dir, const char *name)
{
	static char buf[1024];
	char p[600];
	FILE *f;
	size_t n;

	snprintf(p, sizeof p, "%s/%s", dir, name);
	buf[0] = '\0';
	if (!(f = fopen(p, "r"))) return NULL;
	n = fread(buf, 1, sizeof buf - 1, f);
	buf[n] = '\0';
	fclose(f);
	return buf;
}

static void rmtree(const char *dir)
{
	DIR *d = opendir(dir);
	struct dirent *e;

	if (!d) return;
	while ((e = readdir(d))) {
		char full[600];
		struct stat st;

		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		snprintf(full, sizeof full, "%s/%s", dir, e->d_name);
		if (lstat(full, &st) == 0 && S_ISDIR(st.st_mode)) rmtree(full);
		else remove(full);
	}
	closedir(d);
	rmdir(dir);
}

static void parse_cases(void)
{
	char key[256];
	int n = 0;

	CHECK(rg_discs_parse("Deep Fear (Europe) (Disc 1).cue", key, sizeof key, &n) &&
	      !strcmp(key, "Deep Fear (Europe)") && n == 1, "Redump's: %s %d", key, n);
	CHECK(rg_discs_parse("Grandia (Japan) (Disc 2) (4M).chd", key, sizeof key, &n) &&
	      !strcmp(key, "Grandia (Japan) (4M)") && n == 2, "a tag after the disc: %s %d", key, n);
	CHECK(rg_discs_parse("Lunar (Disc 1 of 2).iso", key, sizeof key, &n) &&
	      !strcmp(key, "Lunar") && n == 1, "TOSEC's: %s %d", key, n);
	CHECK(rg_discs_parse("Game (disc 12).chd", key, sizeof key, &n) && n == 12, "lower case, two digits");
	CHECK(!rg_discs_parse("Discworld (Japan).chd", key, sizeof key, &n), "Discworld is one game");
	CHECK(!rg_discs_parse("Game (Disc A).chd", key, sizeof key, &n), "a letter is no number");
	CHECK(!rg_discs_parse("Game (Disc 0).chd", key, sizeof key, &n), "there is no disc 0");
	CHECK(!rg_discs_parse("Game (Disc 1.chd", key, sizeof key, &n), "unclosed");
	CHECK(rg_discs_parse("Game (Disc 999).chd", key, sizeof key, &n) && n == 999, "three digits");
	CHECK(!rg_discs_parse("Game (Disc 1000).chd", key, sizeof key, &n), "four digits are no disc");
	CHECK(!rg_discs_parse("Game (Disc 99999999999999999999).chd", key, sizeof key, &n), "a number too long to hold");
}

int main(void)
{
	char sub[300], media[300], saves[200], p[600];
	const char *t;

	printf("discs: playlists for games on several discs\n");
	parse_cases();

	snprintf(g_root, sizeof g_root, "/tmp/tortos-discs-%ld", (long)getpid());
	snprintf(g_card, sizeof g_card, "%s/card", g_root);
	snprintf(g_shelf, sizeof g_shelf, "%s/Roms/Saturn", g_card);
	snprintf(sub, sizeof sub, "%s/Policenauts (Japan)", g_shelf);
	snprintf(media, sizeof media, "%s/.media", g_shelf);
	snprintf(saves, sizeof saves, "%s/Saves", g_card);
	mkdir(g_root, 0755); mkdir(g_card, 0755); mkdir(saves, 0755);
	snprintf(p, sizeof p, "%s/Roms", g_card); mkdir(p, 0755);
	mkdir(g_shelf, 0755); mkdir(sub, 0755); mkdir(media, 0755);
	P_CARD = g_card;

	/* Deep Fear: two discs, the second as a .cue and a .chd; a save for disc 2 only */
	put(g_shelf, "Deep Fear (Europe) (Disc 1).cue", "cue");
	put(g_shelf, "Deep Fear (Europe) (Disc 1) (Track 1).bin", "bin");
	put(g_shelf, "Deep Fear (Europe) (Disc 2).cue", "cue");
	put(g_shelf, "Deep Fear (Europe) (Disc 2).chd", "chd");
	put(media, "Deep Fear (Europe) (Disc 1).png", "cover 1");
	put(saves, "Deep Fear (Europe) (Disc 2).srm", "save 2");
	/* Grandia: a tag after the disc; saves for both, the first wins */
	put(g_shelf, "Grandia (Japan) (Disc 1) (4M).cue", "cue");
	put(g_shelf, "Grandia (Japan) (Disc 2) (4M).cue", "cue");
	put(saves, "Grandia (Japan) (Disc 1) (4M).srm", "save G1");
	put(saves, "Grandia (Japan) (Disc 2) (4M).srm", "save G2");
	/* Two games that only look like one, and a game on one disc */
	put(g_shelf, "Dungeons & Dragons Collection (Japan) (Disc 1) (Tower of Doom).chd", "chd");
	put(g_shelf, "Dungeons & Dragons Collection (Japan) (Disc 2) (Shadow over Mystara).chd", "chd");
	put(g_shelf, "Panzer Dragoon Saga (USA) (Disc 1).chd", "chd");
	/* The player's own playlist, under another name */
	put(g_shelf, "Lunar (Japan) (Disc 1).chd", "chd");
	put(g_shelf, "Lunar (Japan) (Disc 2).chd", "chd");
	put(g_shelf, "My Lunar.m3u", "# mine\r\n\"Lunar (Japan) (Disc 1).chd\"\r\n\r\nLunar (Japan) (Disc 2).chd\r\n");
	/* A game in its own folder */
	put(sub, "Policenauts (Japan) (Disc 1).chd", "chd");
	put(sub, "Policenauts (Japan) (Disc 3).chd", "chd");
	put(sub, "Policenauts (Japan) (Disc 2).chd", "chd");

	/* A shelf without .m3u: nothing written */
	rg_discs_prepare(g_card, "Roms/Saturn", "cue,chd");
	CHECK(!get(g_shelf, "Deep Fear (Europe).m3u"), "a playlist on a shelf that takes none");

	rg_discs_prepare(g_card, "Roms/Saturn", "cue,chd,iso,m3u");
	t = get(g_shelf, "Deep Fear (Europe).m3u");
	CHECK(t && !strcmp(t, "Deep Fear (Europe) (Disc 1).cue\nDeep Fear (Europe) (Disc 2).chd\n"),
	      "Deep Fear's playlist: %s", t ? t : "(none)");
	t = get(g_shelf, "Grandia (Japan) (4M).m3u");
	CHECK(t && !strcmp(t, "Grandia (Japan) (Disc 1) (4M).cue\nGrandia (Japan) (Disc 2) (4M).cue\n"),
	      "Grandia's playlist: %s", t ? t : "(none)");
	CHECK(!get(g_shelf, "Dungeons & Dragons Collection (Japan) (Tower of Doom).m3u") &&
	      !get(g_shelf, "Dungeons & Dragons Collection (Japan) (Shadow over Mystara).m3u"),
	      "a playlist for two games");
	CHECK(!get(g_shelf, "Panzer Dragoon Saga (USA).m3u"), "a playlist for one disc");
	CHECK(!get(g_shelf, "Lunar (Japan).m3u"), "a second playlist beside the player's");
	t = get(sub, "Policenauts (Japan).m3u");
	CHECK(t && !strcmp(t, "Policenauts (Japan) (Disc 1).chd\nPolicenauts (Japan) (Disc 2).chd\n"
	                      "Policenauts (Japan) (Disc 3).chd\n"), "the folder's playlist: %s", t ? t : "(none)");

	/* The save and the cover came along */
	t = get(saves, "Deep Fear (Europe).srm");
	CHECK(t && !strcmp(t, "save 2"), "Deep Fear's save, from disc 2: %s", t ? t : "(none)");
	t = get(saves, "Grandia (Japan) (4M).srm");
	CHECK(t && !strcmp(t, "save G1"), "Grandia's save, from disc 1: %s", t ? t : "(none)");
	t = get(media, "Deep Fear (Europe).png");
	CHECK(t && !strcmp(t, "cover 1"), "Deep Fear's cover");
	t = get(saves, "Deep Fear (Europe) (Disc 2).srm");
	CHECK(t && !strcmp(t, "save 2"), "the disc's own save not kept beside the copy");

	/* Nothing hidden left behind */
	{
		DIR *d = opendir(g_shelf);
		struct dirent *e;
		int tmp = 0;

		while (d && (e = readdir(d))) tmp += strstr(e->d_name, ".tmp") != NULL;
		if (d) closedir(d);
		CHECK(!tmp, "a temporary file left in the shelf");
	}

	/* The shelf: discs hidden behind their playlists, the rest games */
	CHECK(rg_discs_listed(g_shelf, "Deep Fear (Europe) (Disc 1).cue") &&
	      rg_discs_listed(g_shelf, "Deep Fear (Europe) (Disc 2).chd"), "Deep Fear's discs on the shelf");
	CHECK(rg_discs_listed(g_shelf, "Deep Fear (Europe) (Disc 2).cue"), "the .cue beside the .chd it lists");
	CHECK(rg_discs_listed(g_shelf, "Lunar (Japan) (Disc 1).chd") &&
	      rg_discs_listed(g_shelf, "Lunar (Japan) (Disc 2).chd"), "the player's playlist hides nothing");
	CHECK(!rg_discs_listed(g_shelf, "Panzer Dragoon Saga (USA) (Disc 1).chd"), "a lone disc hidden");
	CHECK(!rg_discs_listed(g_shelf, "Dungeons & Dragons Collection (Japan) (Disc 1) (Tower of Doom).chd"),
	      "Tower of Doom hidden");
	CHECK(!rg_discs_listed(g_shelf, "Deep Fear (Europe).m3u"), "the playlist hidden");

	/* Written once: a playlist the player made their own is left as it is */
	put(g_shelf, "Deep Fear (Europe).m3u", "# the second half only\nDeep Fear (Europe) (Disc 2).chd\n");
	rg_discs_prepare(g_card, "Roms/Saturn", "cue,chd,iso,m3u");
	t = get(g_shelf, "Deep Fear (Europe).m3u");
	CHECK(t && !strcmp(t, "# the second half only\nDeep Fear (Europe) (Disc 2).chd\n"),
	      "a playlist written over: %s", t ? t : "");
	CHECK(rg_discs_listed(g_shelf, "Deep Fear (Europe) (Disc 1).cue"), "disc 1 back on the shelf");

	/* A disc that comes after its game's playlist joins it, at the top and
	 * in a game's folder, while the playlist is as it was written */
	put(g_shelf, "Grandia (Japan) (Disc 3) (4M).chd", "chd");
	put(sub, "Policenauts (Japan) (Disc 4).chd", "chd");
	rg_discs_prepare(g_card, "Roms/Saturn", "cue,chd,iso,m3u");
	t = get(g_shelf, "Grandia (Japan) (4M).m3u");
	CHECK(t && !strcmp(t, "Grandia (Japan) (Disc 1) (4M).cue\nGrandia (Japan) (Disc 2) (4M).cue\n"
	                      "Grandia (Japan) (Disc 3) (4M).chd\n"), "Grandia's third disc: %s", t ? t : "(none)");
	t = get(sub, "Policenauts (Japan).m3u");
	CHECK(t && strstr(t, "(Disc 3).chd\nPolicenauts (Japan) (Disc 4).chd\n"), "Policenauts' fourth: %s", t ? t : "(none)");
	CHECK(rg_discs_listed(g_shelf, "Grandia (Japan) (Disc 3) (4M).chd"), "the new disc on the shelf");
	/* A better image of a disc it has changes nothing */
	put(g_shelf, "Grandia (Japan) (Disc 1) (4M).chd", "chd");
	rg_discs_prepare(g_card, "Roms/Saturn", "cue,chd,iso,m3u");
	t = get(g_shelf, "Grandia (Japan) (4M).m3u");
	CHECK(t && !strncmp(t, "Grandia (Japan) (Disc 1) (4M).cue\n", 34), "a listed disc's image swapped: %s", t ? t : "");
	/* One that names anything else is the player's: the new disc stays out */
	put(g_shelf, "Lunar (Japan).m3u", "Lunar (Japan) (Disc 1).chd\nBonus.chd\n");
	put(g_shelf, "Lunar (Japan) (Disc 3).chd", "chd");
	rg_discs_prepare(g_card, "Roms/Saturn", "cue,chd,iso,m3u");
	t = get(g_shelf, "Lunar (Japan).m3u");
	CHECK(t && !strcmp(t, "Lunar (Japan) (Disc 1).chd\nBonus.chd\n"), "the player's playlist completed: %s", t ? t : "");

	/* In a game: the disc in kept, sent at the next start */
	snprintf(p, sizeof p, "%s/lib.db", g_root);
	{
		char dev[600];

		snprintf(dev, sizeof dev, "%s/dev.db", g_root);
		CHECK(db_init(dev, p, NULL), "no databases");
	}
	g_nsent = 0;
	rg_discs_starting("SAT", "/r/Saturn/Deep Fear (Europe).m3u");
	CHECK(g_nsent == 0, "a disc sent for a game never played: %s", g_sent[0]);
	CHECK(rg_discs_count(NULL, NULL) == 0, "discs before diatom said");
	rg_discs_line("DISCS\tcount=2\tindex=1\tpath=/r/Saturn/Deep Fear (Europe) (Disc 2).chd");
	{
		int cur, want, n = rg_discs_count(&cur, &want);

		CHECK(n == 2 && cur == 1 && want == 1, "DISCS read as %d %d %d", n, cur, want);
	}
	CHECK(!strcmp(rg_discs_label(), "2 of 2"), "label: %s", rg_discs_label());
	rg_discs_starting("SAT", "/r/Saturn/Deep Fear (Europe).m3u");
	CHECK(g_nsent == 1 && !strcmp(g_sent[0], "SETDISC\tindex=1\tpath=/r/Saturn/Deep Fear (Europe) (Disc 2).chd"),
	      "the next start: %s", g_sent[0]);
	CHECK(rg_discs_count(NULL, NULL) == 0, "the last game's discs kept at a start");

	/* The Disc row */
	rg_discs_line("DISCS\tcount=3\tindex=0\tpath=/r/x (Disc 1).chd");
	g_nsent = 0;
	CHECK(rg_discs_key(+1) && !strcmp(rg_discs_label(), "Insert 2 of 3"), "right: %s", rg_discs_label());
	CHECK(rg_discs_key(-1) && rg_discs_key(-1) && !strcmp(rg_discs_label(), "Insert 3 of 3"),
	      "left, round: %s", rg_discs_label());
	CHECK(g_nsent == 0, "a disc put in by choosing");
	CHECK(rg_discs_key(0) && g_nsent == 1 && !strcmp(g_sent[0], "SETDISC\tindex=2") &&
	      !strcmp(rg_discs_label(), "3 of 3"), "A: %s / %s", g_sent[0], rg_discs_label());
	CHECK(rg_discs_key(0) && g_nsent == 1 && !strcmp(rg_discs_label(), "Insert 1 of 3"),
	      "A on the disc in chooses the next: %s", rg_discs_label());
	rg_discs_line("DISCS\tcount=0");
	CHECK(rg_discs_count(NULL, NULL) == 0 && !rg_discs_key(0), "a game on one disc has a Disc row");

	/* A replay: the disc it runs on is kept for no game */
	rg_discs_starting("SAT", "/r/Saturn/Deep Fear (Europe).m3u");
	rg_discs_line("DISCS\tcount=2\tindex=1\tpath=/r/Saturn/Deep Fear (Europe) (Disc 2).chd");
	rg_discs_starting("SAT", "/r/Saturn/Deep Fear (Europe).m3u");
	rg_discs_forget();
	rg_discs_line("DISCS\tcount=2\tindex=0\tpath=/r/Saturn/Deep Fear (Europe) (Disc 1).cue");
	g_nsent = 0;
	rg_discs_starting("SAT", "/r/Saturn/Deep Fear (Europe).m3u");
	CHECK(g_nsent == 1 && strstr(g_sent[0], "index=1\tpath=/r/Saturn/Deep Fear (Europe) (Disc 2).chd"),
	      "a replay's disc kept as the player's: %s", g_sent[0]);

	db_shutdown();
	rmtree(g_root);
	if (failures) { printf("%d failed\n", failures); return 1; }
	printf("ok: playlists written once, discs behind them, the disc in kept and chosen\n");
	return 0;
}
