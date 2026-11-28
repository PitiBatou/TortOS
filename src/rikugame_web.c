/* Over The Hare's Play Activity and Performance: src/rikugame_web.h */
#include "rikugame_web.h"

#include <dirent.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "cheevos.h"
#include "config.h"
#include "db.h"
#include "library.h"
#include "platform.h"
#include "xfer.h"

/* ---------- JSON into a growing buffer ---------------------------------------- */

typedef struct { char *p; size_t n, cap; bool oom; } jbuf;

static void jb_putn(jbuf *b, const char *s, size_t n)
{
	if (b->oom) return;
	if (b->n + n + 1 > b->cap) {
		size_t cap = b->cap ? b->cap : 4096;
		char *p;

		while (b->n + n + 1 > cap) cap *= 2;
		if (!(p = realloc(b->p, cap))) { b->oom = true; return; }
		b->p = p;
		b->cap = cap;
	}
	memcpy(b->p + b->n, s, n);
	b->n += n;
	b->p[b->n] = '\0';
}

static void jb_puts(jbuf *b, const char *s) { jb_putn(b, s, strlen(s)); }

static void jb_printf(jbuf *b, const char *fmt, ...)
{
	char tmp[256];
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = vsnprintf(tmp, sizeof tmp, fmt, ap);
	va_end(ap);
	if (n > 0) jb_putn(b, tmp, (size_t)n < sizeof tmp ? (size_t)n : sizeof tmp - 1);
}

/* A JSON string: quotes, backslashes and control characters escaped; other
 * bytes, UTF-8 included, as they are */
static void jb_str(jbuf *b, const char *s)
{
	jb_putn(b, "\"", 1);
	for (; *s; s++) {
		unsigned char c = (unsigned char)*s;

		if (c == '"' || c == '\\') { jb_putn(b, "\\", 1); jb_putn(b, s, 1); }
		else if (c < 0x20)         jb_printf(b, "\\u%04x", c);
		else                       jb_putn(b, s, 1);
	}
	jb_putn(b, "\"", 1);
}

static void reply_json(httpd_req *r, jbuf *b)
{
	if (b->oom || !b->p) { httpd_reply_status(r, 500, "out of memory"); return; }
	httpd_reply(r, 200, "application/json", b->p, b->n, "Cache-Control: no-store\r\n");
}

/* ---------- the shelves: systems.cfg ----------------------------------------- */

/* The shelves as TortOS reads them; NULL when the card has none */
static systems_cfg *sys_load(void)
{
	char path[512];
	systems_cfg *c = calloc(1, sizeof *c);

	snprintf(path, sizeof path, "%s/systems.cfg", P_ROOT);
	if (c && !cfg_load_systems(path, c)) { free(c); c = NULL; }
	return c;
}

static const system_cfg *sys_of(const systems_cfg *c, const char *tag)
{
	int i;

	for (i = 0; c && i < c->count; i++)
		if (!strcmp(c->systems[i].tag, tag)) return &c->systems[i];
	return NULL;
}

/* A file name without its folders and extension */
static void stem_of(const char *file, char *out, size_t n)
{
	const char *base = strrchr(file, '/'), *dot;
	size_t len;

	base = base ? base + 1 : file;
	dot = strrchr(base, '.');
	len = dot && dot != base ? (size_t)(dot - base) : strlen(base);
	if (len >= n) len = n - 1;
	memcpy(out, base, len);
	out[len] = '\0';
}

/* A query's value as one visible file name: decoded, then held to Hare's own
 * rule for a name (no separators, no dot entries), and not hidden */
static bool query_name(httpd_req *r, const char *key, char *out, size_t n)
{
	char raw[1024];

	httpd_query(r, key, raw, sizeof raw);
	return xfer_decode(raw, out, n) && xfer_name_ok(out) && out[0] != '.';
}

/* ---------- play sessions ------------------------------------------------------ */

typedef struct { long start; int secs; char tag[16]; char stem[LIB_NAME]; } rg_sess;
typedef struct { rg_sess *v; int n, cap; } rg_sessions;

/* "sess.<start>.<clock>.<tag>\t<file>" = "<seconds>\t<how it ended>" (stats.h) */
static bool sess_row(const char *key, const char *value, void *ctx)
{
	rg_sessions *S = ctx;
	const char *tab = strchr(key, '\t'), *dot;
	long start;
	rg_sess *s;

	if (!tab || sscanf(key, "sess.%ld.", &start) != 1) return true;
	dot = tab;
	while (dot > key && dot[-1] != '.') dot--;
	if (S->n == S->cap) {
		int cap = S->cap ? S->cap * 2 : 256;
		rg_sess *v = realloc(S->v, (size_t)cap * sizeof *v);

		if (!v) return false;
		S->v = v;
		S->cap = cap;
	}
	s = &S->v[S->n++];
	s->start = start;
	s->secs = atoi(value);
	snprintf(s->tag, sizeof s->tag, "%.*s", (int)(tab - dot), dot);
	stem_of(tab + 1, s->stem, sizeof s->stem);
	return true;
}

/* ---------- RetroAchievements: what was earned, and when ----------------------- */

typedef struct { int game, id; char state; long at; } rg_earned;
typedef struct { rg_earned *v; int n, cap; } rg_earneds;

static rg_earned *earned_at(rg_earneds *E, int game, int id, bool add)
{
	int i;

	for (i = 0; i < E->n; i++)
		if (E->v[i].game == game && E->v[i].id == id) return &E->v[i];
	if (!add) return NULL;
	if (E->n == E->cap) {
		int cap = E->cap ? E->cap * 2 : 128;
		rg_earned *v = realloc(E->v, (size_t)cap * sizeof *v);

		if (!v) return NULL;
		E->v = v;
		E->cap = cap;
	}
	E->v[E->n] = (rg_earned){ game, id, 0, 0 };
	return &E->v[E->n++];
}

/* TortOS's "chv.<game>.<id>" = "s" synced to the account, "p" pending */
static bool chv_row(const char *key, const char *value, void *ctx)
{
	int game, id;
	rg_earned *e;

	if (sscanf(key, "chv.%d.%d", &game, &id) == 2 && (e = earned_at(ctx, game, id, true)))
		e->state = value[0] == 's' ? 's' : 'p';
	return true;
}

/* Ours, "rgchv.<game>.<id>" = the unlock's unix time */
static bool chv_time_row(const char *key, const char *value, void *ctx)
{
	int game, id;
	rg_earned *e;

	if (sscanf(key, "rgchv.%d.%d", &game, &id) == 2 && (e = earned_at(ctx, game, id, true)))
		e->at = atol(value);
	return true;
}

void rg_web_unlocked(int game, int id)
{
	char key[48];

	if (game <= 0 || id <= 0) return;
	snprintf(key, sizeof key, "rgchv.%d.%d", game, id);
	db_set_int(db_lib(), key, (int)time(NULL));
}

/* A set file's achievements as JSON: "#!" its game, "#:" each achievement,
 * "#b" its badge (rafetch.c); `{}` with no set. Only the first "#!" counts,
 * and the list it opens is closed whatever game it names. */
#define SET_BADGES 1024
static void set_json(jbuf *b, const char *path, rg_earneds *E)
{
	char line[1024];
	FILE *f = fopen(path, "r");
	int game = 0, first = 1;
	bool open = false;
	struct { int id; char badge[32]; } badges[SET_BADGES];
	int nb = 0;

	if (!f) { jb_puts(b, "null"); return; }
	/* Badges first, as they follow their achievements */
	while (fgets(line, sizeof line, f))
		if (!strncmp(line, "#b\t", 3) && nb < SET_BADGES) {
			char *t = strchr(line + 3, '\t');

			if (!t) continue;
			badges[nb].id = atoi(line + 3);
			snprintf(badges[nb].badge, sizeof badges[nb].badge, "%.*s", (int)strcspn(t + 1, "\r\n"), t + 1);
			nb++;
		}
	rewind(f);
	jb_puts(b, "{");
	while (fgets(line, sizeof line, f)) {
		line[strcspn(line, "\r\n")] = '\0';
		if (!strncmp(line, "#!", 2)) {
			const char *g = strstr(line, "game="), *t = strstr(line, "title=");

			if (open) continue;
			open = true;
			game = g ? atoi(g + 5) : 0;
			jb_printf(b, "\"game\":%d,\"title\":", game);
			jb_str(b, t ? t + 6 : "");
			jb_puts(b, ",\"ach\":[");
		} else if (!strncmp(line, "#:\t", 3) && game) {
			char *fld[5], *save = NULL, *p;
			int k = 0, id, i;
			rg_earned *e;
			const char *badge = "";

			for (p = strtok_r(line, "\t", &save); p && k < 5; p = strtok_r(NULL, "\t", &save)) fld[k++] = p;
			if (k < 4) continue;
			id = atoi(fld[1]);
			e = earned_at(E, game, id, false);
			for (i = 0; i < nb; i++) if (badges[i].id == id) badge = badges[i].badge;
			jb_printf(b, "%s[%d,%d,", first ? "" : ",", id, atoi(fld[2]));
			jb_str(b, fld[3]);
			jb_puts(b, ",");
			jb_str(b, k > 4 ? fld[4] : "");
			jb_printf(b, ",\"%s\",%ld,", e && e->state ? (e->state == 's' ? "s" : "p") : "", e ? e->at : 0L);
			jb_str(b, badge);
			jb_puts(b, "]");
			first = 0;
		}
	}
	fclose(f);
	jb_puts(b, open ? "]}" : "}");
}

/* ---------- the games' names ------------------------------------------------- */

/* One game, as the page names it */
typedef struct { const char *tag, *stem; const system_cfg *sys; char title[LIB_NAME]; bool listed; } rg_game;

/* A name list's "file<TAB>name" lines into the games of that shelf, as
 * rikugame_names.c reads them: the file cut to its stem when its extension
 * is short, a leading dot on the name hiding it from the shelf (not from
 * here, where it was played) */
static void names_pass(const char *path, rg_game *g, int n, const char *tag)
{
	char line[1024];
	FILE *f = fopen(path, "r");

	if (!f) return;
	while (fgets(line, sizeof line, f)) {
		char *tab, *dot, *name;
		int i;

		line[strcspn(line, "\r\n")] = '\0';
		if (line[0] == '#' || !(tab = strchr(line, '\t'))) continue;
		*tab = '\0';
		for (name = tab + 1; *name == '\t'; name++) ;
		if (!line[0] || !*name) continue;
		if ((dot = strrchr(line, '.')) && dot != line && strlen(dot) <= 5 && !strchr(dot, ' ')) *dot = '\0';
		if (*name == '.') name++;
		for (i = 0; i < n; i++)
			if (!strcmp(g[i].tag, tag) && !strcmp(g[i].stem, line)) {
				snprintf(g[i].title, sizeof g[i].title, "%s", name);
				g[i].listed = true;
			}
	}
	fclose(f);
}

/* The played games once each, named as the shelf names them: the shipped
 * list (res/names/<TAG>.txt), then the folder's map.txt over it, else the
 * file's title */
static int games_of(const rg_sessions *S, const systems_cfg *sys, rg_game **out)
{
	rg_game *g = calloc((size_t)(S->n ? S->n : 1), sizeof *g);
	int n = 0, i, k;

	if (!(*out = g)) return 0;
	for (i = 0; i < S->n; i++) {
		const system_cfg *sy = sys_of(sys, S->v[i].tag);

		for (k = 0; k < n && (strcmp(g[k].tag, S->v[i].tag) || strcmp(g[k].stem, S->v[i].stem)); k++) ;
		if (k < n || !sy) continue;
		g[n++] = (rg_game){ .tag = S->v[i].tag, .stem = S->v[i].stem, .sys = sy };
	}
	for (i = 0; i < n; i++) {
		char path[1024];

		for (k = 0; k < i && strcmp(g[k].tag, g[i].tag); k++) ;
		if (k < i) continue;   /* that shelf's lists are read */
		snprintf(path, sizeof path, "%s/res/names/%s.txt", P_ROOT, g[i].tag);
		names_pass(path, g, n, g[i].tag);
		snprintf(path, sizeof path, "%s/%s/map.txt", P_ROMS, g[i].sys->folder);
		names_pass(path, g, n, g[i].tag);
	}
	for (i = 0; i < n; i++)
		if (!g[i].listed) lib_title(g[i].stem, g[i].title, sizeof g[i].title);
	return n;
}

/* ---------- /api/rg/play -------------------------------------------------------- */

static void route_play(httpd_req *r)
{
	systems_cfg *sys = sys_load();
	int i, ng;
	rg_sessions S = { 0 };
	rg_earneds E = { 0 };
	rg_game *g = NULL;
	jbuf b = { 0 };
	char user[64] = "";

	db_each_prefix(db_lib(), "sess.", sess_row, &S);
	db_each_prefix(db_lib(), "chv.", chv_row, &E);
	db_each_prefix(db_lib(), "rgchv.", chv_time_row, &E);
	db_get_str(db_dev(), "ra.user", user, sizeof user, "");
	ng = games_of(&S, sys, &g);

	jb_printf(&b, "{\"now\":%ld,\"user\":", (long)time(NULL));
	jb_str(&b, user);
	jb_puts(&b, ",\"systems\":{");
	for (i = 0; sys && i < sys->count; i++) {
		jb_puts(&b, i ? "," : "");
		jb_str(&b, sys->systems[i].tag);
		jb_puts(&b, ":[");
		jb_str(&b, sys->systems[i].name);
		jb_printf(&b, ",\"#%06X\"]", sys->systems[i].accent & 0xFFFFFF);
	}
	jb_puts(&b, "},\"sessions\":[");
	for (i = 0; i < S.n; i++) {
		jb_printf(&b, "%s[%ld,%d,", i ? "," : "", S.v[i].start, S.v[i].secs);
		jb_str(&b, S.v[i].tag);
		jb_puts(&b, ",");
		jb_str(&b, S.v[i].stem);
		jb_puts(&b, "]");
	}
	/* Each game once: its name, its art, its set */
	jb_puts(&b, "],\"games\":{");
	for (i = 0; i < ng; i++) {
		char key[LIB_NAME + 20], path[1024];
		struct stat st;

		snprintf(key, sizeof key, "%s\t%s", g[i].tag, g[i].stem);
		jb_puts(&b, i ? "," : "");
		jb_str(&b, key);
		jb_puts(&b, ":{\"title\":");
		jb_str(&b, g[i].title);
		snprintf(path, sizeof path, "%s/%s/.media/%s.png", P_ROMS, g[i].sys->folder, g[i].stem);
		jb_printf(&b, ",\"art\":%d,\"set\":", stat(path, &st) == 0 && st.st_size > 0);
		chv_path(P_ROMS, g[i].sys->folder, g[i].stem, path, sizeof path);
		set_json(&b, path, &E);
		jb_puts(&b, "}");
	}
	jb_puts(&b, "}}");
	reply_json(r, &b);
	free(b.p);
	free(g);
	free(S.v);
	free(E.v);
	free(sys);
}

/* ---------- /api/rg/art --------------------------------------------------------- */

static void route_art(httpd_req *r)
{
	systems_cfg *sys = sys_load();
	char tag[16], stem[LIB_NAME], path[1024];
	const system_cfg *sy;

	if (!query_name(r, "t", tag, sizeof tag) || !(sy = sys_of(sys, tag)) ||
	    !query_name(r, "f", stem, sizeof stem)) {
		httpd_reply_status(r, 404, "no such game");
	} else {
		snprintf(path, sizeof path, "%s/%s/.media/%s.png", P_ROMS, sy->folder, stem);
		httpd_reply_file(r, path, "image/png", "Cache-Control: max-age=3600\r\n");
	}
	free(sys);
}

/* ---------- /api/rg/perf -------------------------------------------------------- */

#define PERF_SUFFIX ".system.csv"

static void perf_dir(char *out, size_t n)
{
	snprintf(out, n, "%s/perf", P_USERDATA);
}

static int name_cmp_desc(const void *a, const void *b)
{
	return strcmp(*(char *const *)b, *(char *const *)a);
}

/* A recording's summary, "key=value" lines diatom writes at its end, as a
 * JSON object of numbers, and of the recording a replay replayed
 * (replay_of) as a string; null when there is none (a recording cut short).
 * A value JSON has no number for (nan, inf) is left out. */
static void summary_json(jbuf *b, const char *path)
{
	char line[256];
	FILE *f = fopen(path, "r");
	int first = 1;

	if (!f) { jb_puts(b, "null"); return; }
	jb_puts(b, "{");
	while (fgets(line, sizeof line, f)) {
		char *eq = strchr(line, '='), *end;
		double v;

		if (!eq) continue;
		*eq = '\0';
		if (!strcmp(line, "replay_of")) {
			eq[1 + strcspn(eq + 1, "\r\n")] = '\0';
			jb_puts(b, first ? "\"replay_of\":" : ",\"replay_of\":");
			jb_str(b, eq + 1);
			first = 0;
			continue;
		}
		v = strtod(eq + 1, &end);
		if (end == eq + 1 || !isfinite(v) || !line[0] || strpbrk(line, "\"\\")) continue;
		jb_printf(b, "%s\"%s\":%.15g", first ? "" : ",", line, v);
		first = 0;
	}
	fclose(f);
	jb_puts(b, "}");
}

static void route_perf(httpd_req *r)
{
	char dir[512], path[1024];
	DIR *d;
	struct dirent *e;
	char **names = NULL;
	int n = 0, cap = 0, i;
	jbuf b = { 0 };

	perf_dir(dir, sizeof dir);
	if ((d = opendir(dir))) {
		while ((e = readdir(d))) {
			size_t len = strlen(e->d_name), sl = strlen(PERF_SUFFIX);

			if (len <= sl || strcmp(e->d_name + len - sl, PERF_SUFFIX)) continue;
			if (n == cap) {
				char **v = realloc(names, (size_t)(cap = cap ? cap * 2 : 64) * sizeof *v);

				if (!v) break;
				names = v;
			}
			if ((names[n] = strndup(e->d_name, len - sl))) n++;
		}
		closedir(d);
	}
	qsort(names, (size_t)n, sizeof *names, name_cmp_desc);
	jb_puts(&b, "[");
	for (i = 0; i < n; i++) {
		struct stat st;
		long fs = 0, ss = 0;

		snprintf(path, sizeof path, "%s/%s.frames.csv", dir, names[i]);
		if (stat(path, &st) == 0) fs = (long)st.st_size;
		snprintf(path, sizeof path, "%s/%s" PERF_SUFFIX, dir, names[i]);
		if (stat(path, &st) == 0) ss = (long)st.st_size;
		jb_puts(&b, i ? ",{\"name\":" : "{\"name\":");
		jb_str(&b, names[i]);
		jb_printf(&b, ",\"frames\":%ld,\"system\":%ld,\"summary\":", fs, ss);
		snprintf(path, sizeof path, "%s/%s.summary", dir, names[i]);
		summary_json(&b, path);
		jb_puts(&b, "}");
		free(names[i]);
	}
	free(names);
	jb_puts(&b, "]");
	reply_json(r, &b);
	free(b.p);
}

/* One recording file, as a download: only those names, only in that folder */
static void route_perf_file(httpd_req *r)
{
	char dir[512], name[400], path[1024], disp[600];
	size_t len;

	if (!query_name(r, "n", name, sizeof name)) {
		httpd_reply_status(r, 404, "no such recording");
		return;
	}
	len = strlen(name);
	if (
	    !((len > 11 && !strcmp(name + len - 11, ".frames.csv")) ||
	      (len > 11 && !strcmp(name + len - 11, PERF_SUFFIX)) ||
	      (len > 8 && !strcmp(name + len - 8, ".summary")))) {
		httpd_reply_status(r, 404, "no such recording");
		return;
	}
	perf_dir(dir, sizeof dir);
	snprintf(path, sizeof path, "%s/%s", dir, name);
	snprintf(disp, sizeof disp, "Content-Disposition: attachment; filename=\"%s\"\r\n", name);
	if (strchr(name, '"')) snprintf(disp, sizeof disp, "Content-Disposition: attachment\r\n");
	httpd_reply_file(r, path, len > 8 && !strcmp(name + len - 8, ".summary") ? "text/plain" : "text/csv", disp);
}

bool rg_web_route(httpd_req *r, bool done)
{
	const char *path = httpd_path(r);

	if (strncmp(path, "/api/rg/", 8)) return false;
	if (!done) {
		httpd_want_body(r, HTTPD_BODY_NONE, NULL);
		if (httpd_content_len(r) > 0) return true;   /* answered when done */
	}
	if (strcmp(httpd_method(r), "GET")) { httpd_reply_status(r, 405, "GET only"); return true; }
	if (!strcmp(path, "/api/rg/play"))           route_play(r);
	else if (!strcmp(path, "/api/rg/art"))       route_art(r);
	else if (!strcmp(path, "/api/rg/perf"))      route_perf(r);
	else if (!strcmp(path, "/api/rg/perf/file")) route_perf_file(r);
	else httpd_reply_status(r, 404, "no such page");
	return true;
}
