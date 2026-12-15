/* Quick saves (src/rikugame_quicksave.h), on made-up slots in /tmp:
 *
 *     make check-quick
 *
 * The slots' names taken from the menu's own paths for slots 1 and 2, so a
 * quick save writes the file the menu's slot strip shows; quick saves off
 * when those paths have another shape; the current slot the newest state's;
 * Same Slot and Next Slot; a load from an empty slot refused; the replies
 * read; nothing in a game begun without slots (a replay). */
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

#include "../src/db.h"
#include "../src/game_menu.h"
#include "../src/rikugame_quicksave.h"

/* platform.c's and notice.c's, which this check does without */
const char *P_USERDATA;
static char g_sent[8][400], g_note[8][64];
static int  g_nsent, g_nnote;

bool plat_resident_line(const char *fmt, ...)
{
	va_list ap;

	if (!strncmp(fmt, "OVERLAY", 7)) return true;   /* a notice, counted by notice_render */
	va_start(ap, fmt);
	if (g_nsent < 8) vsnprintf(g_sent[g_nsent++], sizeof g_sent[0], fmt, ap);
	va_end(ap);
	return true;
}

bool notice_render(const char *heading, const char *body, const char *path)
{
	(void)path;
	if (g_nnote < 8) snprintf(g_note[g_nnote++], sizeof g_note[0], "%s|%s", heading, body);
	return true;
}

static int failures;
#define CHECK(c, ...) do { if (!(c)) { printf("  FAIL: " __VA_ARGS__); printf("\n        at line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static char g_root[64];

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

/* The menu's path for a slot, as main.c's slot_state_path makes it */
static void menu_slot(int slot, char *out, size_t n)
{
	snprintf(out, n, "%s/.tortos/SNES/Game (USA).sfc.%d.state", g_root, slot);
}

static void state(int slot, time_t when)
{
	char p[300];
	struct utimbuf t = { when, when };
	FILE *f;

	menu_slot(slot, p, sizeof p);
	if ((f = fopen(p, "w"))) { fputs("state", f); fclose(f); }
	utime(p, &t);
}

static void clear(void) { g_nsent = g_nnote = 0; }

int main(void)
{
	char p[300], q[300], want[700];

	printf("quick saves: the menu's slots by hotkey\n");
	snprintf(g_root, sizeof g_root, "/tmp/tortos-quick-%ld", (long)getpid());
	mkdir(g_root, 0755);
	snprintf(p, sizeof p, "%s/.tortos", g_root); mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/.tortos/SNES", g_root); mkdir(p, 0755);
	P_USERDATA = g_root;
	snprintf(p, sizeof p, "%s/dev.db", g_root);
	snprintf(q, sizeof q, "%s/lib.db", g_root);
	CHECK(db_init(p, q, NULL), "no databases");

	/* Slot 3 holds the newest state: the current slot. Same Slot saves there,
	 * into the file the menu names for slot 3, its picture beside it. */
	state(1, 1000); state(3, 2000);
	menu_slot(1, p, sizeof p); menu_slot(2, q, sizeof q);
	rg_quick_begin_slots(p, q);
	rg_quick_next_set(false);
	clear();
	rg_quick_line("HOTKEY\tkey=save");
	menu_slot(3, p, sizeof p);
	snprintf(want, sizeof want, "SAVE\tpath=%s\tpreview=%.*sbmp", p, (int)strlen(p) - 5, p);
	CHECK(g_nsent == 1 && !strcmp(g_sent[0], want), "Same Slot's save: %s", g_sent[0]);
	snprintf(want, sizeof want, "SAVED\tpath=%s", p);
	rg_quick_line(want);
	CHECK(g_nnote == 1 && !strcmp(g_note[0], "Saved|Slot 3"), "its notice: %s", g_note[0]);

	/* Next Slot: after a slot that holds a state, wrapping after the last */
	rg_quick_next_set(true);
	clear();
	rg_quick_line("HOTKEY\tkey=save");
	menu_slot(4, p, sizeof p);
	CHECK(g_nsent == 1 && strstr(g_sent[0], p), "Next Slot's save: %s", g_sent[0]);
	rg_quick_used(GM_SLOTS);
	state(GM_SLOTS, 3000);
	clear();
	rg_quick_line("HOTKEY\tkey=save");
	menu_slot(1, p, sizeof p);
	CHECK(g_nsent == 1 && strstr(g_sent[0], p), "Next Slot past the last: %s", g_sent[0]);

	/* diatom moved another core's states aside: the slot is the newest of what
	 * is left, and slot 1 when nothing is */
	rg_quick_used(5);
	rg_quick_line("STATES");
	clear();
	rg_quick_next_set(false);
	rg_quick_line("HOTKEY\tkey=save");
	menu_slot(GM_SLOTS, q, sizeof q);
	CHECK(g_nsent == 1 && strstr(g_sent[0], q), "STATES: the newest state's slot: %s", g_sent[0]);
	rg_quick_next_set(true);
	rg_quick_used(1);

	/* A load: the current slot's, refused when it is empty; a failure said */
	clear();
	rg_quick_line("HOTKEY\tkey=load");
	snprintf(want, sizeof want, "LOAD\tpath=%s", p);
	CHECK(g_nsent == 1 && !strcmp(g_sent[0], want), "a load: %s", g_sent[0]);
	snprintf(want, sizeof want, "ERROR\tcode=state_rejected\tmsg=%s", p);
	rg_quick_line(want);
	CHECK(g_nnote == 1 && !strcmp(g_note[0], "Load failed|Slot 1"), "a failed load: %s", g_note[0]);
	clear();
	rg_quick_line("HOTKEY\tkey=slot_next");
	rg_quick_line("HOTKEY\tkey=load");
	CHECK(g_nsent == 0 && g_nnote == 2 && !strcmp(g_note[0], "Slot 2|Empty") &&
	      !strcmp(g_note[1], "Nothing to load|Slot 2"), "an empty slot loaded: %s / %s", g_note[0], g_note[1]);

	/* Paths in another shape: off, and nothing sent */
	clear();
	rg_quick_begin_slots("/x/Game.state1", "/x/Game.state2");
	rg_quick_line("HOTKEY\tkey=save");
	rg_quick_begin_slots("/x/Game.auto.state", "/x/Game.auto.state");
	rg_quick_line("HOTKEY\tkey=save");
	rg_quick_begin_slots("/x/Game.a.state", "/x/Game.b.state");
	rg_quick_line("HOTKEY\tkey=save");
	CHECK(g_nsent == 0, "a quick save to a slot the menu doesn't have: %s", g_sent[0]);

	/* A replay: no slots */
	rg_quick_begin("");
	rg_quick_line("HOTKEY\tkey=save");
	rg_quick_line("HOTKEY\tkey=load");
	CHECK(g_nsent == 0 && g_nnote == 0, "a quick save in a game without slots");

	db_shutdown();
	rmtree(g_root);
	if (failures) { printf("%d failed\n", failures); return 1; }
	printf("ok: the menu's slot files, Same Slot and Next Slot, loads, and off for other names\n");
	return 0;
}
