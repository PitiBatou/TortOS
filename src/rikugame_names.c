/* RikuGame: a game's name from a list. See src/rikugame_names.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "rikugame_names.h"

typedef struct { const char *stem; const char *title; } entry;

typedef struct {
	char  *buf;     /* the file, its lines cut in place */
	entry *e;
	int    n;
} names_list;

static names_list g_user, g_shipped;
static char g_shipped_dir[512];

/* A file's name without its extension, when it has one: "sf2.zip" is "sf2",
 * and "Dr. Mario" stays whole (no extension has a space or is that long). */
static void stem_of(const char *file, char *out, size_t n)
{
	const char *dot = strrchr(file, '.');

	if (dot && dot != file && strlen(dot) <= 5 && !strchr(dot, ' '))
		snprintf(out, n, "%.*s", (int)(dot - file), file);
	else
		snprintf(out, n, "%s", file);
}

static int by_stem(const void *a, const void *b)
{
	return strcasecmp(((const entry *)a)->stem, ((const entry *)b)->stem);
}

static void list_free(names_list *l)
{
	free(l->buf);
	free(l->e);
	memset(l, 0, sizeof *l);
}

static void list_load(names_list *l, const char *path)
{
	FILE *f = fopen(path, "rb");
	long size;
	char *p, *line;
	int cap = 0;

	list_free(l);
	if (!f) return;
	if (fseek(f, 0, SEEK_END) || (size = ftell(f)) <= 0 || size > (8L << 20) ||
	    fseek(f, 0, SEEK_SET) || !(l->buf = malloc((size_t)size + 1))) {
		fclose(f);
		return;
	}
	size = (long)fread(l->buf, 1, (size_t)size, f);
	fclose(f);
	l->buf[size] = '\0';

	for (p = l->buf; p && *p; ) {
		char *tab, *end, *nl = strchr(p, '\n');

		line = p;
		if (nl) *nl = '\0';
		p = nl ? nl + 1 : NULL;
		if ((end = strchr(line, '\r'))) *end = '\0';
		if (line[0] == '#' || !(tab = strchr(line, '\t'))) continue;
		*tab = '\0';
		while (tab[1] == '\t') tab++;
		if (!line[0] || !tab[1]) continue;
		if (l->n == cap) {
			entry *more = realloc(l->e, (size_t)(cap ? cap * 2 : 256) * sizeof *more);

			if (!more) break;
			l->e = more;
			cap = cap ? cap * 2 : 256;
		}
		/* The key cut to its stem in place: the dot becomes the end */
		{
			char *dot = strrchr(line, '.');

			if (dot && dot != line && strlen(dot) <= 5 && !strchr(dot, ' '))
				*dot = '\0';
		}
		l->e[l->n++] = (entry){ line, tab + 1 };
	}
	if (l->n) qsort(l->e, (size_t)l->n, sizeof *l->e, by_stem);
}

void rg_names_load(const char *shipped_dir, const char *roms_root,
                   const char *folder, const char *tag)
{
	char path[1024];

	if (shipped_dir != g_shipped_dir)
		snprintf(g_shipped_dir, sizeof g_shipped_dir, "%s", shipped_dir);
	snprintf(path, sizeof path, "%s/%s/map.txt", roms_root, folder);
	list_load(&g_user, path);
	snprintf(path, sizeof path, "%s/%s.txt", shipped_dir, tag);
	list_load(&g_shipped, path);
}

static const char *find(const names_list *l, const char *stem)
{
	entry key = { stem, NULL }, *hit;

	if (!l->n) return NULL;
	hit = bsearch(&key, l->e, (size_t)l->n, sizeof *l->e, by_stem);
	return hit ? hit->title : NULL;
}

bool rg_names_apply(game_entry *g, const char *file)
{
	char stem[LIB_NAME];
	const char *t;

	if (!g_user.n && !g_shipped.n) return true;
	stem_of(file, stem, sizeof stem);
	if (!(t = find(&g_user, stem)) && !(t = find(&g_shipped, stem)))
		return true;
	if (t[0] == '.') return false;
	snprintf(g->title, sizeof g->title, "%s", t);
	return true;
}

void rg_names_reload(const char *roms_root, const char *folder, const char *tag)
{
	rg_names_load(g_shipped_dir, roms_root, folder, tag);
}

bool rg_names_art(const char *stem, char *out, size_t n)
{
	const char *t;
	size_t o = 0;

	if (!n || (!(t = find(&g_user, stem)) && !(t = find(&g_shipped, stem))) ||
	    t[0] == '.')
		return false;
	for (; *t && o + 1 < n; t++)
		out[o++] = strchr("&*/:`<>?\\|\"", *t) ? '_' : *t;
	out[o] = '\0';
	return !*t;     /* cut short is a different name: not asked for */
}

bool rg_names_hidden(const char *stem)
{
	const char *t = find(&g_user, stem);

	if (!t) t = find(&g_shipped, stem);
	return t && t[0] == '.';
}

const char *rg_title_split(const char *title, char *main, size_t n)
{
	const char *p = strstr(title, " (");
	size_t len;

	if (!p || p == title) { snprintf(main, n, "%s", title); return NULL; }
	len = (size_t)(p - title);
	while (len && title[len - 1] == ' ') len--;
	snprintf(main, n, "%.*s", (int)len, title);
	return p + 1;
}
