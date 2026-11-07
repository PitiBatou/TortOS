/* RikuGame: what src/rikugame_names.c makes of the lists. Writes two small
 * lists under build-native/names-check.d and reads them as a shelf would. */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "../src/rikugame_names.h"

static int fails;

static void ck(int cond, const char *what)
{
	if (!cond) { printf("  FAIL %s\n", what); fails++; }
}

static void put(const char *path, const char *text)
{
	FILE *f = fopen(path, "w");

	if (f) { fputs(text, f); fclose(f); }
}

static game_entry game(const char *name)
{
	game_entry g;

	memset(&g, 0, sizeof g);
	snprintf(g.name, sizeof g.name, "%s", name);
	lib_title(g.name, g.title, sizeof g.title);
	return g;
}

int main(void)
{
	const char *d = "build-native/names-check.d";
	char main_t[256];
	game_entry g;

	mkdir(d, 0755);
	mkdir("build-native/names-check.d/ARC", 0755);
	put("build-native/names-check.d/ARC.txt",
	    "# a comment\n"
	    "sf2.zip\tStreet Fighter II: The World Warrior (World 910522)\n"
	    "neogeo.zip\t.Neo Geo\n"
	    "mslug.zip\tMetal Slug - Super Vehicle-001\n");
	put("build-native/names-check.d/ARC/map.txt",
	    "mslug.zip\tMetal Slug\r\n"
	    "kof98.7z\tThe King of Fighters '98\n");

	printf("names lists:\n");
	rg_names_load(d, d, "ARC", "ARC");
	g = game("sf2");
	ck(rg_names_apply(&g, "sf2.zip") &&
	   !strcmp(g.title, "Street Fighter II: The World Warrior (World 910522)"),
	   "the shipped list names a set, brackets kept");
	g = game("neogeo");
	ck(!rg_names_apply(&g, "neogeo.zip"), "a dot hides a BIOS");
	g = game("mslug");
	ck(rg_names_apply(&g, "mslug.zip") && !strcmp(g.title, "Metal Slug"),
	   "map.txt wins over the shipped list, and a CR is dropped");
	g = game("kof98");
	ck(rg_names_apply(&g, "kof98.zip") && !strcmp(g.title, "The King of Fighters '98"),
	   "matched by the name without its extension");
	g = game("pacman");
	ck(rg_names_apply(&g, "pacman.zip") && !strcmp(g.title, "pacman"),
	   "an unlisted set keeps its own name");
	g = game("sf2");
	rg_names_apply(&g, "sf2.zip");
	ck(rg_sort_key(&g) == g.title, "a listed game sorts by its name");
	g = game("Contra (USA)");
	ck(rg_sort_key(&g) == g.name, "any other by its file, as upstream");

	printf("box art names:\n");
	{
		char art[256];

		rg_names_reload(d, "ARC", "ARC");
		ck(rg_names_art("sf2", art, sizeof art) &&
		   !strcmp(art, "Street Fighter II_ The World Warrior (World 910522)"),
		   "a cover is asked for by the listed name, ':' as libretro files it");
		ck(rg_names_art("mslug", art, sizeof art) && !strcmp(art, "Metal Slug"),
		   "map.txt's name steers the art too");
		ck(!rg_names_art("neogeo", art, sizeof art), "a hidden set has none");
		ck(rg_names_hidden("neogeo") && !rg_names_hidden("sf2") && !rg_names_hidden("pacman"),
		   "a hidden set is left out of the art, a listed or unlisted one isn't");
		ck(!rg_names_art("pacman", art, sizeof art), "an unlisted one keeps its own");
		ck(!rg_names_art("sf2", art, 10), "a name cut short is never asked for");
	}

	rg_names_load(d, d, "NES", "NES");
	g = game("sf2");
	ck(rg_names_apply(&g, "sf2.zip") && !strcmp(g.title, "sf2"),
	   "another shelf has no shipped list and no map.txt");

	printf("the card's split:\n");
	ck(!strcmp(rg_title_split("1941: Counter Attack (World 900227)", main_t, sizeof main_t),
	           "(World 900227)") && !strcmp(main_t, "1941: Counter Attack"),
	   "name and bracketed part");
	ck(!rg_title_split("Metal Slug", main_t, sizeof main_t) &&
	   !strcmp(main_t, "Metal Slug"), "no brackets, no split");
	ck(!rg_title_split("(Bios) x", main_t, sizeof main_t), "a bracket first is no split");

	if (fails) { printf("\n%d names check(s) failed\n", fails); return 1; }
	printf("\nok: names lists read as they should\n");
	return 0;
}
