/* Games on several discs: src/rikugame_discs.h */
#include "rikugame_discs.h"

#include <ctype.h>
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "db.h"
#include "platform.h"

#define NAME_MAX_ 512
#define DISCS_MAX 512   /* discs in one folder that are looked at */
#define DISC_DIGITS 3   /* in a disc's number */
#define DISC_TOP 1000   /* over the highest number that many digits make */

/* A disc's image types, the best first: the one a playlist names when a disc
 * is there twice (a .chd beside its .cue) */
static const char *RANK[] = { "chd", "cue", "ccd", "toc", "mds", "iso", "img", "pbp", NULL };

static const char *ext_of(const char *name)
{
	const char *dot = strrchr(name, '.');
	return dot && dot != name ? dot + 1 : "";
}

static int rank_of(const char *name)
{
	int i;

	for (i = 0; RANK[i]; i++)
		if (!strcasecmp(ext_of(name), RANK[i])) return i;
	return -1;
}

/* An extension in a shelf's list (comma or space separated, empty is all) */
static bool ext_in(const char *ext, const char *list)
{
	size_t n = strlen(ext);
	const char *p = list;

	if (!list || !*list) return true;
	while (*p) {
		size_t k = strcspn(p, ", ");

		if (k == n && !strncasecmp(p, ext, n)) return true;
		p += k;
		while (*p == ',' || *p == ' ') p++;
	}
	return false;
}

bool rg_discs_parse(const char *name, char *key, size_t kn, int *disc)
{
	const char *p, *dot = strrchr(name, '.');
	size_t end = dot && dot != name ? (size_t)(dot - name) : strlen(name);

	for (p = name; (size_t)(p - name) + 7 <= end; p++) {
		const char *q = p + 7;
		int n = 0;

		if (strncasecmp(p, " (Disc ", 7) || !isdigit((unsigned char)*q)) continue;
		/* Three digits at most: a longer number is no disc's */
		while ((size_t)(q - name) < end && isdigit((unsigned char)*q) && q - p < 7 + DISC_DIGITS + 1)
			n = n * 10 + (*q++ - '0');
		if (q - p > 7 + DISC_DIGITS) continue;
		/* TOSEC's "(Disc 1 of 2)" as well as Redump's "(Disc 1)" */
		if (!strncasecmp(q, " of ", 4)) {
			q += 4;
			while ((size_t)(q - name) < end && isdigit((unsigned char)*q)) q++;
		}
		if ((size_t)(q - name) >= end || *q != ')' || n < 1) continue;
		q++;
		snprintf(key, kn, "%.*s%.*s", (int)(p - name), name, (int)(end - (size_t)(q - name)), q);
		*disc = n;
		return true;
	}
	return false;
}

/* ---- what a folder's playlists list ----------------------------------------- */

static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static char  g_dir[1024];
static char **g_listed;
static int    g_nlisted, g_cap;
static bool   g_valid;

static void listed_add(const char *name)
{
	char **v;

	if (g_nlisted == g_cap) {
		int cap = g_cap ? g_cap * 2 : 32;

		if (!(v = realloc(g_listed, (size_t)cap * sizeof *v))) return;
		g_listed = v;
		g_cap = cap;
	}
	if ((g_listed[g_nlisted] = strdup(name))) g_nlisted++;
}

/* One line of a playlist as the file it names: quotes and a CR off, nothing
 * for a comment, a blank or a path into another folder */
static bool m3u_entry(char *line)
{
	size_t n;

	line[strcspn(line, "\r\n")] = '\0';
	if (line[0] == '"') memmove(line, line + 1, strlen(line));
	n = strlen(line);
	if (n && line[n - 1] == '"') line[--n] = '\0';
	return n && line[0] != '#' && !strchr(line, '/') && !strchr(line, '\\');
}

/* Locked by the caller */
static void listed_load(const char *dir)
{
	DIR *d;
	struct dirent *e;
	int i;

	for (i = 0; i < g_nlisted; i++) free(g_listed[i]);
	g_nlisted = 0;
	snprintf(g_dir, sizeof g_dir, "%s", dir);
	g_valid = true;
	if (!(d = opendir(dir))) return;
	while ((e = readdir(d))) {
		char path[1600], line[NAME_MAX_ + 8];
		FILE *f;

		if (e->d_name[0] == '.' || strcasecmp(ext_of(e->d_name), "m3u")) continue;
		/* Its name too, as "<name>.m3u": every "<name> (Disc N)" is its
		 * game's, a .cue beside the .chd it names included */
		snprintf(line, sizeof line, "%s", e->d_name);
		*strrchr(line, '.') = '\0';
		snprintf(path, sizeof path, "\x01%s", line);
		listed_add(path);
		snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
		if (!(f = fopen(path, "r"))) continue;
		while (fgets(line, sizeof line, f))
			if (m3u_entry(line)) listed_add(line);
		fclose(f);
	}
	closedir(d);
}

bool rg_discs_listed(const char *dir, const char *name)
{
	char key[NAME_MAX_ + 1];
	bool hit = false, disc = false;
	int i, n;

	if (rank_of(name) >= 0 && rg_discs_parse(name, key + 1, sizeof key - 1, &n)) {
		key[0] = '\x01';   /* a playlist's own name, as listed_load keeps it */
		disc = true;
	}
	pthread_mutex_lock(&g_mx);
	if (!g_valid || strcmp(g_dir, dir)) listed_load(dir);
	for (i = 0; i < g_nlisted && !hit; i++)
		hit = !strcasecmp(g_listed[i], name) || (disc && !strcasecmp(g_listed[i], key));
	pthread_mutex_unlock(&g_mx);
	return hit;
}

/* ---- writing playlists ------------------------------------------------------- */

/* `named`: a playlist has this disc's game's name */
typedef struct { char key[NAME_MAX_]; char name[NAME_MAX_]; int disc, rank; bool named; } loose;

static int loose_cmp(const void *a, const void *b)
{
	const loose *x = a, *y = b;
	int c = strcmp(x->key, y->key);

	if (c) return c;
	if (x->disc != y->disc) return x->disc - y->disc;
	return x->rank - y->rank;
}

static bool exists(const char *path)
{
	struct stat st;
	return stat(path, &st) == 0;
}

/* A copy through a hidden temporary file, so a half-written one never has
 * the name; false when there is nothing to copy */
static bool copy_file(const char *from, const char *to)
{
	char tmp[2100], buf[65536];
	const char *slash = strrchr(to, '/');
	FILE *in, *out;
	size_t n;
	bool ok = true;

	if (!(in = fopen(from, "rb"))) return false;
	snprintf(tmp, sizeof tmp, "%.*s/.%s.tmp", slash ? (int)(slash - to) : 1, slash ? to : ".",
	         slash ? slash + 1 : to);
	if (!(out = fopen(tmp, "wb"))) { fclose(in); return false; }
	while ((n = fread(buf, 1, sizeof buf, in)) > 0)
		if (fwrite(buf, 1, n, out) != n) { ok = false; break; }
	fclose(in);
	if (fclose(out) != 0) ok = false;
	if (ok && rename(tmp, to) != 0) ok = false;
	if (!ok) remove(tmp);
	return ok;
}

static void stem_of(const char *name, char *out, size_t n)
{
	const char *dot = strrchr(name, '.');
	int len = dot && dot != name ? (int)(dot - name) : (int)strlen(name);

	snprintf(out, n, "%.*s", len, name);
}

/* The playlist for discs g[0..n) of one game in `dir`; on its first writing,
 * the lowest disc's battery save and cover under its name. `top` is whether
 * `dir` is the shelf itself, where covers are named after files. */
static void write_playlist(const char *dir, const loose *g, int n, bool top)
{
	char path[1600], tmp[1700], from[2100], to[2100], stem[NAME_MAX_];
	FILE *f;
	int i;

	snprintf(path, sizeof path, "%s/%s.m3u", dir, g[0].key);
	if (exists(path)) return;
	snprintf(tmp, sizeof tmp, "%s/.%s.m3u.tmp", dir, g[0].key);
	if (!(f = fopen(tmp, "w"))) return;
	for (i = 0; i < n; i++)
		if (i == 0 || g[i].disc != g[i - 1].disc) fprintf(f, "%s\n", g[i].name);
	if (fclose(f) != 0 || rename(tmp, path) != 0) { remove(tmp); return; }
	fprintf(stderr, "discs: wrote %s.m3u\n", g[0].key);

	/* The playlist is a new game to the core, whose battery save is named
	 * after the file it loads: the lowest disc's comes along */
	snprintf(to, sizeof to, "%s/Saves/%s.srm", P_CARD, g[0].key);
	for (i = 0; i < n && !exists(to); i++) {
		stem_of(g[i].name, stem, sizeof stem);
		snprintf(from, sizeof from, "%s/Saves/%s.srm", P_CARD, stem);
		if (copy_file(from, to)) fprintf(stderr, "discs: %s.srm from disc %d\n", g[0].key, g[i].disc);
	}
	if (!top) return;
	snprintf(to, sizeof to, "%s/.media/%s.png", dir, g[0].key);
	for (i = 0; i < n && !exists(to); i++) {
		stem_of(g[i].name, stem, sizeof stem);
		snprintf(from, sizeof from, "%s/.media/%s.png", dir, stem);
		copy_file(from, to);
	}
}

/* The playlist of discs g[0..n)'s game, written here before, when a disc has
 * come since: written again with every disc. One in another shape (a comment,
 * a quoted name, a path, a file that is no disc of this game) is the
 * player's and stays as it is. */
static void complete_playlist(const char *dir, const loose *g, int n)
{
	char path[1600], tmp[1700], line[NAME_MAX_ + 8], key[NAME_MAX_];
	bool have[DISC_TOP] = { false }, missing = false;
	FILE *f;
	int i, d, discs = 0;

	snprintf(path, sizeof path, "%s/%s.m3u", dir, g[0].key);
	if (!(f = fopen(path, "r"))) return;
	while (fgets(line, sizeof line, f)) {
		line[strcspn(line, "\r\n")] = '\0';
		if (!line[0]) continue;
		if (rank_of(line) < 0 || !rg_discs_parse(line, key, sizeof key, &d) ||
		    strcmp(key, g[0].key) || d >= DISC_TOP) {
			fclose(f);
			return;
		}
		have[d] = true;
	}
	fclose(f);
	for (i = 0; i < n; i++)
		if (!have[g[i].disc]) missing = true;
	if (!missing) return;
	snprintf(tmp, sizeof tmp, "%s/.%s.m3u.tmp", dir, g[0].key);
	if (!(f = fopen(tmp, "w"))) return;
	for (i = 0; i < n; i++)
		if (i == 0 || g[i].disc != g[i - 1].disc) { fprintf(f, "%s\n", g[i].name); discs++; }
	if (fclose(f) != 0 || rename(tmp, path) != 0) { remove(tmp); return; }
	fprintf(stderr, "discs: %s.m3u now has %d discs\n", g[0].key, discs);
}

/* Every game of two discs or more among the loose discs of `dir`, and the
 * discs that came after their game's playlist */
static void playlists_in(const char *dir, const char *exts, bool top)
{
	loose *v = malloc(DISCS_MAX * sizeof *v);
	DIR *d;
	struct dirent *e;
	int n = 0, i, j;

	if (!v || !(d = opendir(dir))) { free(v); return; }
	pthread_mutex_lock(&g_mx);
	listed_load(dir);
	while ((e = readdir(d)) && n < DISCS_MAX) {
		int r = rank_of(e->d_name), k;
		bool taken = false, named = false;

		if (e->d_name[0] == '.' || r < 0 || !ext_in(ext_of(e->d_name), exts)) continue;
		if (!rg_discs_parse(e->d_name, v[n].key, sizeof v[n].key, &v[n].disc)) continue;
		for (k = 0; k < g_nlisted; k++) {
			if (!strcasecmp(g_listed[k], e->d_name)) taken = true;
			if (g_listed[k][0] == '\x01' && !strcasecmp(g_listed[k] + 1, v[n].key)) named = true;
		}
		/* A playlist of another name lists it: that playlist's, as it is */
		if (taken && !named) continue;
		v[n].named = named;
		snprintf(v[n].name, sizeof v[n].name, "%s", e->d_name);
		v[n].rank = r;
		n++;
	}
	closedir(d);
	g_valid = false;   /* read again after the writing */
	pthread_mutex_unlock(&g_mx);

	qsort(v, (size_t)n, sizeof *v, loose_cmp);
	for (i = 0; i < n; i = j) {
		int discs = 1;

		for (j = i + 1; j < n && !strcmp(v[j].key, v[i].key); j++)
			if (v[j].disc != v[j - 1].disc) discs++;
		if (v[i].named) complete_playlist(dir, &v[i], j - i);
		else if (discs >= 2) write_playlist(dir, &v[i], j - i, top);
	}
	free(v);
}

void rg_discs_prepare(const char *roms_root, const char *folder, const char *exts)
{
	char dir[1024];
	DIR *d;
	struct dirent *e;

	if (!ext_in("m3u", exts)) return;
	snprintf(dir, sizeof dir, "%s/%s", roms_root, folder);
	playlists_in(dir, exts, true);
	/* A game's own folder of discs: its playlist goes inside, where the shelf
	 * already prefers an .m3u to a disc (library.c's folder_launch_file) */
	if (!(d = opendir(dir))) return;
	while ((e = readdir(d))) {
		char sub[1600];

		if (e->d_name[0] == '.') continue;
		/* Folders only, without a stat for every game: on exFAT readdir says
		 * no type, so a name a game or a track would have is passed over and
		 * the rest are tried as folders (opendir fails at once on a file) */
		if (e->d_type != DT_DIR && e->d_type != DT_UNKNOWN) continue;
		if (e->d_type == DT_UNKNOWN &&
		    (ext_in(ext_of(e->d_name), exts) || rank_of(e->d_name) >= 0 ||
		     !strcasecmp(ext_of(e->d_name), "bin") || !strcasecmp(ext_of(e->d_name), "m3u")))
			continue;
		snprintf(sub, sizeof sub, "%s/%s", dir, e->d_name);
		playlists_in(sub, exts, false);
	}
	closedir(d);
}

/* ---- the game's discs ------------------------------------------------------- */

static char g_key[600];          /* rgdisc.<tag><TAB><file> */
static int  g_count, g_cur, g_want;
static char g_label[32];

void rg_discs_starting(const char *tag, const char *rom)
{
	const char *base = strrchr(rom, '/');
	char v[1200] = "";
	int index;

	base = base ? base + 1 : rom;
	snprintf(g_key, sizeof g_key, "rgdisc.%s\t%s", tag, base);
	g_count = g_cur = g_want = 0;
	if (!db_get_str(db_lib(), g_key, v, sizeof v, "") || !v[0]) return;
	index = atoi(v);
	if (index > 0 && strchr(v, '\t') && strchr(v, '\t')[1])
		plat_resident_line("SETDISC\tindex=%d\tpath=%s", index, strchr(v, '\t') + 1);
}

void rg_discs_forget(void)
{
	g_key[0] = '\0';
	g_count = g_cur = g_want = 0;
}

void rg_discs_line(const char *line)
{
	const char *c, *i, *p;
	char v[1200];

	if (strncmp(line, "DISCS\t", 6)) return;
	c = strstr(line, "count=");
	i = strstr(line, "\tindex=");
	p = strstr(line, "\tpath=");
	g_count = c ? atoi(c + 6) : 0;
	if (g_count < 2) { g_count = 0; return; }
	g_cur = g_want = i ? atoi(i + 7) : 0;
	if (!g_key[0]) return;
	snprintf(v, sizeof v, "%d\t%.*s", g_cur, p ? (int)strcspn(p + 6, "\r\n") : 0, p ? p + 6 : "");
	db_set_str(db_lib(), g_key, v);
}

int rg_discs_count(int *cur, int *want)
{
	if (cur) *cur = g_cur;
	if (want) *want = g_want;
	return g_count;
}

bool rg_discs_key(int step)
{
	if (g_count < 2) return false;
	if (step) {
		g_want = (g_want + (step > 0 ? 1 : g_count - 1)) % g_count;
		return true;
	}
	if (g_want == g_cur) {
		g_want = (g_cur + 1) % g_count;
		return true;
	}
	if (!plat_resident_line("SETDISC\tindex=%d", g_want)) return false;
	g_cur = g_want;
	return true;
}

const char *rg_discs_label(void)
{
	if (g_want == g_cur) snprintf(g_label, sizeof g_label, "%d of %d", g_cur + 1, g_count);
	else snprintf(g_label, sizeof g_label, "Insert %d of %d", g_want + 1, g_count);
	return g_label;
}
