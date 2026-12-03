/* Quick saves: src/rikugame_quicksave.h */
#include "rikugame_quicksave.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "db.h"
#include "game_menu.h"
#include "notice.h"
#include "platform.h"

#define NOTICE_MS 1500

static char g_prefix[1024];
static int  g_slot = 1;
static char g_pending[1100];    /* the quick save or load waiting on its reply */
static bool g_pending_save;

static void slot_file(int slot, const char *ext, char *out, size_t n)
{
	snprintf(out, n, "%s%d.%s", g_prefix, slot, ext);
}

/* When the slot's state was written; 0 when it holds none */
static time_t slot_time(int slot)
{
	char p[1100];
	struct stat st;

	slot_file(slot, "state", p, sizeof p);
	return stat(p, &st) == 0 && st.st_size > 0 ? st.st_mtime : 0;
}

static void notice(const char *heading, const char *body)
{
	char p[1100];

	snprintf(p, sizeof p, "%s/notice.dtov", P_USERDATA);
	if (notice_render(heading, body, p))
		plat_resident_line("OVERLAY\tpath=%s\tms=%d", p, NOTICE_MS);
}

static void notice_slot(const char *heading)
{
	char body[16];

	snprintf(body, sizeof body, "Slot %d", g_slot);
	notice(heading, body);
}

void rg_quick_begin(const char *prefix)
{
	time_t newest = 0, t;
	int s;

	snprintf(g_prefix, sizeof g_prefix, "%s", prefix);
	g_pending[0] = '\0';
	g_slot = 1;
	for (s = 1; s <= GM_SLOTS; s++)
		if ((t = slot_time(s)) > newest) { newest = t; g_slot = s; }
}

void rg_quick_begin_slots(const char *slot1, const char *slot2)
{
	char prefix[sizeof g_prefix];
	size_t k = 0;

	while (slot1[k] && slot1[k] == slot2[k]) k++;
	if (k == 0 || k >= sizeof prefix || slot1[k] != '1' || slot2[k] != '2' ||
	    strcmp(slot1 + k + 1, ".state") || strcmp(slot2 + k + 1, ".state")) {
		fprintf(stderr, "quick saves: off, the slots are not named <name>N.state (%s)\n", slot1);
		rg_quick_begin("");
		return;
	}
	memcpy(prefix, slot1, k);
	prefix[k] = '\0';
	rg_quick_begin(prefix);
}

void rg_quick_used(int slot)
{
	if (slot >= 1 && slot <= GM_SLOTS) g_slot = slot;
}

bool rg_quick_next(void)
{
	return db_get_int(db_dev(), "quick.next", 0) != 0;
}

void rg_quick_next_set(bool on)
{
	db_set_int(db_dev(), "quick.next", on ? 1 : 0);
}

const char *rg_quick_label(void)
{
	return rg_quick_next() ? "Next Slot" : "Same Slot";
}

static void quick_save(void)
{
	char bmp[1100];

	if (rg_quick_next() && slot_time(g_slot)) g_slot = g_slot % GM_SLOTS + 1;
	slot_file(g_slot, "state", g_pending, sizeof g_pending);
	slot_file(g_slot, "bmp", bmp, sizeof bmp);
	g_pending_save = true;
	plat_resident_line("SAVE\tpath=%s\tpreview=%s", g_pending, bmp);
}

static void quick_load(void)
{
	if (!slot_time(g_slot)) {
		notice_slot("Nothing to load");
		return;
	}
	slot_file(g_slot, "state", g_pending, sizeof g_pending);
	g_pending_save = false;
	plat_resident_line("LOAD\tpath=%s", g_pending);
}

/* The slot moved: its number, and when it was saved or that it is empty */
static void slot_moved(int by)
{
	char head[16], body[40];
	time_t t;

	g_slot = (g_slot - 1 + by + GM_SLOTS) % GM_SLOTS + 1;
	snprintf(head, sizeof head, "Slot %d", g_slot);
	t = slot_time(g_slot);
	if (t) strftime(body, sizeof body, "%d %b, %H:%M", localtime(&t));
	else   snprintf(body, sizeof body, "Empty");
	notice(head, body);
}

/* Whether `line`'s field after `key` is the pending path */
static bool is_pending(const char *line, const char *key)
{
	const char *v = strstr(line, key);
	size_t n;

	if (!g_pending[0] || !v) return false;
	v += strlen(key);
	n = strcspn(v, "\t\r\n");
	return n == strlen(g_pending) && !strncmp(v, g_pending, n);
}

void rg_quick_line(const char *l)
{
	/* diatom put the other cores' states aside and this one's back: the slot
	 * is the newest of what is there now */
	if (!strncmp(l, "STATES", 6)) {
		char prefix[sizeof g_prefix];

		snprintf(prefix, sizeof prefix, "%s", g_prefix);
		if (prefix[0]) rg_quick_begin(prefix);
		return;
	}
	if (!g_prefix[0]) return;
	if (!strncmp(l, "HOTKEY\tkey=", 11)) {
		const char *k = l + 11;

		if      (!strncmp(k, "save", 4))      quick_save();
		else if (!strncmp(k, "load", 4))      quick_load();
		else if (!strncmp(k, "slot_prev", 9)) slot_moved(-1);
		else if (!strncmp(k, "slot_next", 9)) slot_moved(1);
	} else if (!strncmp(l, "SAVED\t", 6) && g_pending_save && is_pending(l, "path=")) {
		g_pending[0] = '\0';
		notice_slot("Saved");
	} else if (!strncmp(l, "LOADED\t", 7) && !g_pending_save && is_pending(l, "path=")) {
		g_pending[0] = '\0';
		notice_slot("Loaded");
	} else if (!strncmp(l, "ERROR\t", 6) && is_pending(l, "msg=")) {
		notice_slot(g_pending_save ? "Save failed" : "Load failed");
		g_pending[0] = '\0';
	}
}
