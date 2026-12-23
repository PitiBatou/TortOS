/* RikuGame: the Arcade shelf's boards (src/rikugame_arcade.h). */

#include "rikugame_arcade.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BOARDS_MAX 48
#define KEY_BACK   0          /* the card numbers in a board card's name */
#define KEY_ALL    1
#define KEY_BOARD0 2

typedef struct {
	const char *set;          /* lower case, no extension */
	int board;                /* index into g.board, or RG_ARC_ALL for none */
} row;

typedef struct {
	char name[64];
	char card[64];
} board;

static struct {
	bool tried, ok;
	char *text;               /* shelves.txt, cut into its rows' strings */
	row *rows;
	int nrows;
	board board[BOARDS_MAX];
	int nboards;
	int fallback;             /* the board of a set the table doesn't list */
	game_list sets;           /* the shelf's sets, whatever level shows */
	int level;
} g = { .level = RG_ARC_BOARDS };

static int by_set(const void *a, const void *b)
{
	return strcmp(((const row *)a)->set, ((const row *)b)->set);
}

static int board_named(const char *name)
{
	for (int i = 0; i < g.nboards; i++)
		if (!strcmp(g.board[i].name, name)) return i;
	return -1;
}

static char *slurp(const char *path, long *size)
{
	FILE *f = fopen(path, "rb");
	char *t = NULL;

	if (!f) return NULL;
	if (fseek(f, 0, SEEK_END) == 0 && (*size = ftell(f)) > 0 &&
	    fseek(f, 0, SEEK_SET) == 0 && (t = malloc((size_t)*size + 1)) &&
	    fread(t, 1, (size_t)*size, f) == (size_t)*size)
		t[*size] = '\0';
	else {
		free(t);
		t = NULL;
	}
	fclose(f);
	return t;
}

/* The next line of `*p`, cut at its end; NULL after the last */
static char *next_line(char **p)
{
	char *line = *p, *end;

	if (!line || !*line) return NULL;
	end = strchr(line, '\n');
	*p = end ? end + 1 : line + strlen(line);
	if (end) *end = '\0';
	if (end && end > line && end[-1] == '\r') end[-1] = '\0';
	return line;
}

static void load(const char *root)
{
	char path[512], *text, *p, *line;
	long size;
	int cap = 0;

	g.tried = true;
	snprintf(path, sizeof path, "%s/res/arcade/boards.txt", root);
	if (!(text = slurp(path, &size))) return;
	for (p = text; (line = next_line(&p));) {
		char *tab = strchr(line, '\t'), *tab2;

		if (*line == '#' || !tab || g.nboards == BOARDS_MAX) continue;
		*tab = '\0';
		if ((tab2 = strchr(tab + 1, '\t'))) *tab2 = '\0';
		snprintf(g.board[g.nboards].name, sizeof g.board[0].name, "%s", line);
		snprintf(g.board[g.nboards].card, sizeof g.board[0].card, "%s", tab + 1);
		g.nboards++;
	}
	free(text);

	snprintf(path, sizeof path, "%s/res/arcade/shelves.txt", root);
	if (!g.nboards || !(g.text = slurp(path, &size))) return;
	g.fallback = RG_ARC_ALL;
	for (p = g.text; (line = next_line(&p));) {
		char *tab = strchr(line, '\t');
		int b;

		if (*line == '#' || !tab) continue;
		*tab = '\0';
		b = strcmp(tab + 1, "-") ? board_named(tab + 1) : RG_ARC_ALL;
		if (b == -1) b = RG_ARC_ALL;            /* a board the list lacks */
		if (!strcmp(line, "*")) { g.fallback = b; continue; }
		if (g.nrows == cap) {
			row *more = realloc(g.rows, (size_t)(cap ? cap * 2 : 1024) * sizeof *more);

			if (!more) break;
			g.rows = more;
			cap = cap ? cap * 2 : 1024;
		}
		for (char *c = line; *c; c++) *c = (char)tolower((unsigned char)*c);
		g.rows[g.nrows].set = line;
		g.rows[g.nrows].board = b;
		g.nrows++;
	}
	qsort(g.rows, (size_t)g.nrows, sizeof *g.rows, by_set);
	g.ok = g.nrows > 0;
	fprintf(stderr, "arcade: %d sets on %d boards\n", g.nrows, g.nboards);
}

bool rg_arcade_is(const char *root, const system_cfg *s)
{
	if (!s || strcmp(s->tag, "ARC")) return false;
	if (!g.tried) load(root);
	return g.ok;
}

int rg_arcade_board_of(const char *file)
{
	const char *base = strrchr(file, '/'), *dot;
	char stem[64];
	row key, *r;
	size_t n;

	base = base ? base + 1 : file;
	dot = strrchr(base, '.');
	n = dot && dot != base ? (size_t)(dot - base) : strlen(base);
	if (n >= sizeof stem) return g.fallback;
	for (size_t i = 0; i < n; i++) stem[i] = (char)tolower((unsigned char)base[i]);
	stem[n] = '\0';
	key.set = stem;
	r = g.nrows ? bsearch(&key, g.rows, (size_t)g.nrows, sizeof *g.rows, by_set) : NULL;
	return r ? r->board : g.fallback;
}

static void card(game_entry *e, int key, const char *title)
{
	memset(e, 0, sizeof *e);
	snprintf(e->name, sizeof e->name, "%c%03d", RG_ARC_MARK, key);
	snprintf(e->file, sizeof e->file, "%s", e->name);
	snprintf(e->title, sizeof e->title, "%s", title);
}

static int key_of(const game_entry *e)
{
	return e->name[0] == RG_ARC_MARK ? atoi(e->name + 1) : -1;
}

bool rg_arcade_fill(game_list *l, int level, int *cursor)
{
	int count[BOARDS_MAX] = { 0 }, n = 0, from = g.level;

	*cursor = 0;
	for (int i = 0; i < g.sets.count; i++) {
		int b = rg_arcade_board_of(g.sets.items[i].file);

		if (b >= 0) count[b]++;
	}
	l->items = malloc((size_t)(g.sets.count + g.nboards + 2) * sizeof *l->items);
	l->count = 0;
	if (!l->items) return false;

	if (level == RG_ARC_BOARDS) {
		card(&l->items[n++], KEY_ALL, "All games");
		for (int b = 0; b < g.nboards; b++) {
			if (!count[b]) continue;
			if (b == from) *cursor = n;
			card(&l->items[n++], KEY_BOARD0 + b, g.board[b].name);
		}
	} else {
		card(&l->items[n++], KEY_BACK, "Boards");
		for (int i = 0; i < g.sets.count; i++)
			if (level == RG_ARC_ALL || rg_arcade_board_of(g.sets.items[i].file) == level)
				l->items[n++] = g.sets.items[i];
		if (n > 1) *cursor = 1;
	}
	l->count = n;
	l->scanned = true;
	g.level = level;
	return true;
}

void rg_arcade_take(game_list *l)
{
	int cursor;

	free(g.sets.items);
	g.sets = *l;
	l->items = NULL;
	l->count = 0;              /* the skip counts stay, for the scan's log */
	g.level = RG_ARC_BOARDS;
	if (g.sets.count > 0 && !rg_arcade_fill(l, RG_ARC_BOARDS, &cursor))
		fprintf(stderr, "arcade: no memory for the boards' row\n");
	fprintf(stderr, "arcade: %d sets, %d cards in the boards' row\n", g.sets.count, l->count);
}

int rg_arcade_level(void)
{
	return g.level;
}

bool rg_arcade_card_opens(const game_entry *e, int *level)
{
	int k = key_of(e);

	if (k < 0) return false;
	*level = k == KEY_BACK ? RG_ARC_BOARDS : k == KEY_ALL ? RG_ARC_ALL : k - KEY_BOARD0;
	return true;
}

const game_list *rg_arcade_sets(void)
{
	return &g.sets;
}

bool rg_arcade_card_file(const char *name, char *out, size_t n)
{
	int k;

	if (name[0] != RG_ARC_MARK) return false;
	k = atoi(name + 1) - KEY_BOARD0;
	snprintf(out, n, "%s", k >= 0 && k < g.nboards ? g.board[k].card : "ARC.png");
	return true;
}

static int by_key(const void *a, const void *b)
{
	return key_of(a) - key_of(b);
}

void rg_arcade_pin(game_list *l)
{
	int cards = 0;

	for (int i = 0; i < l->count; i++)
		if (key_of(&l->items[i]) >= 0) {
			game_entry e = l->items[i];

			memmove(&l->items[cards + 1], &l->items[cards],
			        (size_t)(i - cards) * sizeof e);
			l->items[cards++] = e;
		}
	if (cards > 1) qsort(l->items, (size_t)cards, sizeof *l->items, by_key);
}
