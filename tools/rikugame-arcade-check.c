/* RikuGame: the Arcade shelf's boards (src/rikugame_arcade.h), checked
 * against the shipped tables and the card sets.
 *
 * - every board shelves.txt names is in boards.txt;
 * - every card set with an Arcade card has every board's card, or none has
 *   it and the board shows its name card;
 * - a scanned list becomes the boards' row, and each level holds what it
 *   should, with the board cards in front after a sort. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/rikugame_arcade.h"

static int fails;

#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static int boards_named(char names[][64], char cards[][64], int max)
{
	FILE *f = fopen("res/arcade/boards.txt", "r");
	char line[256];
	int n = 0;

	if (!f) return 0;
	while (fgets(line, sizeof line, f) && n < max) {
		char *t1 = strchr(line, '\t'), *t2;

		if (line[0] == '#' || !t1) continue;
		*t1 = '\0';
		if ((t2 = strchr(t1 + 1, '\t'))) *t2 = '\0';
		snprintf(names[n], 64, "%s", line);
		snprintf(cards[n], 64, "%s", t1 + 1);
		n++;
	}
	fclose(f);
	return n;
}

static void tables(void)
{
	static char names[64][64], cards[64][64];
	int n = boards_named(names, cards, 64), unknown = 0, sets = 0;
	FILE *f = fopen("res/arcade/shelves.txt", "r");
	char line[256];

	CHECK(n > 0, "res/arcade/boards.txt has no boards");
	CHECK(f, "no res/arcade/shelves.txt");
	if (!f) return;
	while (fgets(line, sizeof line, f)) {
		char *t = strchr(line, '\t'), *nl;
		int k;

		if (line[0] == '#' || line[0] == '*' || !t) continue;
		if ((nl = strchr(t, '\n'))) *nl = '\0';
		sets++;
		if (!strcmp(t + 1, "-")) continue;
		for (k = 0; k < n && strcmp(names[k], t + 1); k++)
			;
		if (k == n && unknown++ < 5) printf("FAIL: %s's board \"%s\" is not in boards.txt\n", line, t + 1);
	}
	fclose(f);
	fails += unknown;
	CHECK(sets > 1000, "shelves.txt lists %d sets", sets);

	DIR *d = opendir("res/cards");
	struct dirent *e;
	int checked = 0, have[64] = { 0 };

	CHECK(d, "no res/cards");
	while (d && (e = readdir(d))) {
		char p[512];

		if (e->d_name[0] == '.') continue;
		snprintf(p, sizeof p, "res/cards/%s/ARC.png", e->d_name);
		if (access(p, F_OK)) continue;
		checked++;
		for (int k = 0; k < n; k++) {
			snprintf(p, sizeof p, "res/cards/%s/%s", e->d_name, cards[k]);
			have[k] += !access(p, F_OK);
		}
	}
	if (d) closedir(d);
	CHECK(checked > 0, "no card set has an Arcade card");
	for (int k = 0; k < n; k++) {
		CHECK(have[k] == 0 || have[k] == checked, "%s is in %d of %d card sets",
		      cards[k], have[k], checked);
		if (!have[k]) printf("arcade: %s shows its name card\n", names[k]);
	}
	printf("arcade: %d sets, %d boards, %d card sets checked\n", sets, n, checked);
}

static void entry(game_entry *e, const char *file)
{
	memset(e, 0, sizeof *e);
	snprintf(e->file, sizeof e->file, "/Roms/Arcade/%s", file);
	snprintf(e->name, sizeof e->name, "%.*s", (int)(strchr(file, '.') - file), file);
	snprintf(e->title, sizeof e->title, "%s", e->name);
}

static int level_of(const game_list *l, int i)
{
	int level = 99;

	return rg_arcade_card_opens(&l->items[i], &level) ? level : 99;
}

static void levels(void)
{
	static const char *files[] = { "sf2.zip", "MSLUG.ZIP", "neogeo.zip", "zzznotaset.zip", "kof98.zip" };
	system_cfg arc = { 0 }, md = { 0 };
	game_list l = { 0 };
	char card[64];
	int n = (int)(sizeof files / sizeof files[0]), cursor, cps, neo;

	snprintf(arc.tag, sizeof arc.tag, "ARC");
	snprintf(md.tag, sizeof md.tag, "MD");
	CHECK(rg_arcade_is(".", &arc), "the ARC shelf has no boards");
	CHECK(!rg_arcade_is(".", &md), "the MD shelf has boards");

	cps = rg_arcade_board_of("/x/sf2.zip");
	neo = rg_arcade_board_of("mslug.zip");
	CHECK(cps >= 0 && neo >= 0 && cps != neo, "sf2 on %d, mslug on %d", cps, neo);
	CHECK(rg_arcade_board_of("KOF98.ZIP") == neo, "a name in capitals finds its board");
	CHECK(rg_arcade_board_of("neogeo.zip") == RG_ARC_ALL, "the Neo Geo BIOS is on a board");
	CHECK(rg_arcade_board_of("zzznotaset.zip") >= 0, "an unknown set has no fallback board");

	l.items = calloc((size_t)n, sizeof *l.items);
	l.count = n;
	for (int i = 0; i < n; i++) entry(&l.items[i], files[i]);
	rg_arcade_take(&l);
	CHECK(rg_arcade_sets()->count == n, "the shelf keeps %d sets, not %d", rg_arcade_sets()->count, n);
	CHECK(rg_arcade_level() == RG_ARC_BOARDS, "the shelf opens on its boards");
	/* All, then CPS, Neo Geo and the fallback, in boards.txt's order */
	CHECK(l.count == 4, "the boards' row has %d cards, not 4", l.count);
	CHECK(l.count > 0 && level_of(&l, 0) == RG_ARC_ALL, "the row starts with All");
	for (int i = 2; i < l.count; i++)
		CHECK(level_of(&l, i - 1) < level_of(&l, i), "the boards are out of order at %d", i);
	CHECK(rg_arcade_card_file(l.items[1].name, card, sizeof card) && !strcmp(card, "ARC-CPS.png"),
	      "the CPS card is %s", card);
	CHECK(rg_arcade_card_file(l.items[0].name, card, sizeof card) && !strcmp(card, "ARC.png"),
	      "the All card is %s", card);
	CHECK(!rg_arcade_card_file("sf2", card, sizeof card), "a set has a board card");

	free(l.items);
	CHECK(rg_arcade_fill(&l, neo, &cursor), "no Neo Geo level");
	CHECK(l.count == 3 && level_of(&l, 0) == RG_ARC_BOARDS && cursor == 1,
	      "the Neo Geo level has %d entries, cursor %d", l.count, cursor);

	/* A sort that puts the back card last; the pin brings it to the front */
	game_entry back = l.items[0];
	l.items[0] = l.items[2];
	l.items[2] = back;
	rg_arcade_pin(&l);
	CHECK(level_of(&l, 0) == RG_ARC_BOARDS && level_of(&l, 1) == 99 && level_of(&l, 2) == 99,
	      "the back card is not in front after a sort");

	free(l.items);
	CHECK(rg_arcade_fill(&l, RG_ARC_ALL, &cursor) && l.count == n + 1, "All has %d entries", l.count);
	free(l.items);
	CHECK(rg_arcade_fill(&l, RG_ARC_BOARDS, &cursor) && level_of(&l, cursor) == RG_ARC_ALL,
	      "back from All, the cursor is on card %d", cursor);
	free(l.items);
	rg_arcade_fill(&l, cps, &cursor);
	free(l.items);
	CHECK(rg_arcade_fill(&l, RG_ARC_BOARDS, &cursor) && level_of(&l, cursor) == cps,
	      "back from CPS, the cursor is on card %d", cursor);
	free(l.items);
}

int main(void)
{
	tables();
	levels();
	if (fails) {
		printf("%d failure(s)\n", fails);
		return 1;
	}
	printf("ok: the Arcade shelf's boards\n");
	return 0;
}
