/* Play Activity and Performance's routes (src/rikugame_web.h), on a real
 * server and socket against a made-up card in /tmp:
 *
 *     make check-web
 *
 * Every /api/rg/ route needs the PIN; /api/rg/play is JSON with the sessions,
 * the shelf's names, box art, the set's achievements, which were earned, when
 * and their badges; the art and the recordings are served from their own
 * folders only, whatever name is asked for. */
#include <dirent.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>

#include "../src/db.h"
#include "../src/hare.h"
#include "../src/rikugame_web.h"

/* platform.c's paths, which the routes read; this check has no platform */
const char *P_ROOT, *P_CARD, *P_ROMS, *P_USERDATA, *P_SHARED, *P_WEB, *P_FONT;

static int failures;

#define CHECK(cond, ...)                                                      \
	do {                                                                      \
		if (!(cond)) {                                                        \
			printf("  FAIL: ");                                               \
			printf(__VA_ARGS__);                                              \
			printf("\n        at %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
			failures++;                                                       \
		}                                                                     \
	} while (0)

static char g_root[64], g_card[96], g_roms[128], g_tortos[128], g_user[128],
            g_shared[128], g_web[160], g_cookie[128];

/* ---- the server on its own thread ------------------------------------ */

static pthread_t    g_thread;
static volatile int g_stop;

static void *server_loop(void *u)
{
	(void)u;
	while (!g_stop) { hare_poll(); usleep(200); }
	return NULL;
}

/* ---- a client --------------------------------------------------------- */

static bool complete(const char *out, size_t got)
{
	const char *blank = strstr(out, "\r\n\r\n"), *cl;

	if (!blank || !(cl = strstr(out, "Content-Length: ")) || cl > blank) return false;
	return (size_t)(blank + 4 - out) + (size_t)strtol(cl + 16, NULL, 10) <= got;
}

/* One request, one answer: the status, and the body copied out */
static int req(const char *method, const char *path, const char *cookie,
               const char *body, char *out, size_t outn)
{
	struct sockaddr_in a;
	struct timeval tv = { 3, 0 };
	static char resp[262144];
	char head[1024];
	size_t got = 0, blen = body ? strlen(body) : 0;
	int fd = socket(AF_INET, SOCK_STREAM, 0), n, status = 0;

	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	a.sin_port = htons((unsigned short)hare_port());
	if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0) {
		printf("  FAIL: connect: %s\n", strerror(errno));
		failures++;
		close(fd);
		return -1;
	}
	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
	n = snprintf(head, sizeof head,
	             "%s %s HTTP/1.1\r\nHost: x\r\n%s%s%sContent-Length: %zu\r\n"
	             "Connection: close\r\n\r\n", method, path,
	             cookie ? "Cookie: hare=" : "", cookie ? cookie : "", cookie ? "\r\n" : "", blen);
	if (write(fd, head, (size_t)n) != n || (blen && write(fd, body, blen) != (ssize_t)blen)) {
		close(fd);
		return -1;
	}
	while (got + 1 < sizeof resp) {
		ssize_t r = recv(fd, resp + got, sizeof resp - got - 1, 0);

		if (r <= 0) break;
		got += (size_t)r;
		resp[got] = '\0';
		if (complete(resp, got)) break;
	}
	resp[got] = '\0';
	close(fd);
	sscanf(resp, "HTTP/1.1 %d", &status);
	if (out) {
		const char *b = strstr(resp, "\r\n\r\n");

		snprintf(out, outn, "%s", b ? b + 4 : "");
	}
	{
		const char *sc = strstr(resp, "Set-Cookie: hare=");

		if (sc) snprintf(g_cookie, sizeof g_cookie, "%.*s", (int)strcspn(sc + 17, ";\r\n"), sc + 17);
	}
	return status;
}

/* JSON, structurally: brackets and braces balanced and in order outside
 * strings, and no raw control character inside one */
static bool json_ok(const char *s)
{
	int depth = 0;
	bool instr = false;

	if (!s || (*s != '{' && *s != '[')) return false;
	for (; *s; s++) {
		if (instr) {
			if ((unsigned char)*s < 0x20) return false;
			if (*s == '\\' && s[1]) s++;
			else if (*s == '"') instr = false;
			continue;
		}
		if (*s == '"') { instr = true; continue; }
		if (*s == '{' || *s == '[') depth++;
		else if ((*s == '}' || *s == ']') && --depth < 0) return false;
	}
	return depth == 0 && !instr;
}

/* ---- the made-up card ------------------------------------------------- */

static void mkfile(const char *dir, const char *name, const char *text)
{
	char p[512];
	FILE *f;

	snprintf(p, sizeof p, "%s/%s", dir, name);
	if ((f = fopen(p, "wb"))) { fputs(text, f); fclose(f); }
}

static void mkdirs(const char *fmt, const char *a, const char *b)
{
	char p[512], *s;

	snprintf(p, sizeof p, fmt, a, b);
	for (s = p + 1; *s; s++)
		if (*s == '/') { *s = '\0'; mkdir(p, 0755); *s = '/'; }
	mkdir(p, 0755);
}

#define REC "2026-11-24_10-00-00 NES Contra (USA)"

static void build_card(void)
{
	char p[512], dir[256];

	snprintf(g_root, sizeof g_root, "/tmp/tortos-rgweb-%ld", (long)getpid());
	snprintf(g_card, sizeof g_card, "%s/card", g_root);
	snprintf(g_roms, sizeof g_roms, "%s/Roms", g_card);
	snprintf(g_tortos, sizeof g_tortos, "%s/TortOS", g_card);
	snprintf(g_user, sizeof g_user, "%s/.userdata/arcs", g_card);
	snprintf(g_shared, sizeof g_shared, "%s/.userdata/shared", g_card);
	snprintf(g_web, sizeof g_web, "%s/res/web", g_tortos);
	mkdirs("%s/%s", g_roms, "NES/.media");
	mkdirs("%s/%s", g_roms, "NES/.cheevos");
	mkdirs("%s/%s", g_roms, "Arcade");
	mkdirs("%s/%s", g_tortos, "res/names");
	mkdirs("%s/%s", g_tortos, "res/web");
	mkdirs("%s/%s", g_user, "perf");
	mkdirs("%s%s", g_shared, "");

	mkfile(g_tortos, "systems.cfg",
	       "sys|NES|NES|nestopia|NES|NES.png|C4443A|nes,zip\n"
	       "sys|Arcade|Arcade|fbneo|ARC|ARC.png|D0A020|zip\n");
	mkfile(g_tortos, "res/names/ARC.txt", "# a comment\n1944.zip\t1944: The Loop Master\nsf2.zip\tStreet Fighter II\n");
	mkfile(g_roms, "Arcade/map.txt", "sf2.zip\tSF2 Mine\n");
	mkfile(g_web, "index.html", "<!doctype html>");
	snprintf(dir, sizeof dir, "%s/NES", g_roms);
	mkfile(dir, "Contra (USA).nes", "rom");
	mkfile(dir, "map.txt", "Super C (USA).nes\tSuper Contra\n");
	mkfile(dir, ".media/Contra (USA).png", "\x89PNG art");
	mkfile(dir, ".cheevos/Contra (USA).set",
	       "#! tortos-cheevos 1\tgame=1446\tconsole=7\ttitle=Contra\n"
	       "#:\t101\t5\tFirst Blood\tBeat stage 1\n"
	       "101\t0xH0030=1\n"
	       "#b\t101\t12345\n"
	       "#:\t102\t10\tSecond \"Quoted\"\tA back\\slash\n"
	       "102\t0xH0031=1\n");
	snprintf(p, sizeof p, "%s/perf", g_user);
	mkfile(p, REC ".system.csv", "t_ms,fps\n0,60\n");
	mkfile(p, REC ".frames.csv", "t_ms,frame_ms\n0,16.6\n");
	mkfile(p, REC ".summary", "start=1795000000\nfps=59.9\nfull=1\nbad\"key=3\n");
	mkfile(p, REC " (replay).system.csv", "t_ms,fps\n0,60\n");
	mkfile(p, REC " (replay).summary", "fps=60\nreplay=1\nreplay_of=" REC "\nreplay_compared=12\ndesync_frame=none\n");
	/* Files nothing here writes: a summary with no number, sets with no game or two heads */
	mkfile(p, "2026-11-25_10-00-00 NES Odd.system.csv", "t_ms,fps\n");
	mkfile(p, "2026-11-25_10-00-00 NES Odd.summary", "fps=nan\nsecs=inf\nfull=1\n");
	mkfile(dir, ".cheevos/Zero (USA).set", "#! tortos-cheevos 1\tgame=0\tconsole=7\ttitle=Zero\n#:\t1\t5\tA\tB\n");
	mkfile(dir, ".cheevos/Twice (USA).set",
	       "#! tortos-cheevos 1\tgame=7\tconsole=7\ttitle=Twice\n#! tortos-cheevos 1\tgame=7\tconsole=7\ttitle=Twice\n"
	       "#:\t1\t5\tA\tB\n");
	mkfile(g_user, "secret.db", "not for the page");

	P_ROOT = g_tortos;
	P_CARD = g_card;
	P_ROMS = g_roms;
	P_USERDATA = g_user;
	P_SHARED = g_shared;
	P_WEB = g_web;
	P_FONT = "";
}

static void rmtree(const char *dir)
{
	DIR *d = opendir(dir);
	struct dirent *e;

	if (!d) return;
	while ((e = readdir(d))) {
		char full[512];
		struct stat st;

		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		snprintf(full, sizeof full, "%s/%s", dir, e->d_name);
		if (lstat(full, &st) == 0 && S_ISDIR(st.st_mode)) rmtree(full);
		else remove(full);
	}
	closedir(d);
	rmdir(dir);
}

int main(void)
{
	static char body[262144];
	char p[512];
	const char *routes[] = { "/api/rg/play", "/api/rg/perf", "/api/rg/art?t=NES&f=Contra%20(USA)",
	                         "/api/rg/perf/file?n=" "2026-11-24_10-00-00%20NES%20Contra%20(USA).system.csv" };
	size_t i;

	build_card();
	printf("rikugame web: Play Activity and Performance's routes\n");
	snprintf(p, sizeof p, "%s/dev.db", g_root);
	{
		char lib[512];

		snprintf(lib, sizeof lib, "%s/lib.db", g_root);
		if (!db_init(p, lib, NULL)) { printf("  FAIL: no databases\n"); rmtree(g_root); return 1; }
	}
	db_set_str(db_dev(), "ra.user", "tester");
	db_set_str(db_lib(), "sess.1795000000.42.NES\tContra (USA).nes", "754\tquit");
	db_set_str(db_lib(), "sess.1795003600.43.NES\tContra (USA).nes", "61\tlost");
	db_set_str(db_lib(), "sess.1795007200.44.ARC\t1944.zip", "300\tquit");
	db_set_str(db_lib(), "sess.1795010800.45.ARC\tsf2.zip", "120\tquit");
	db_set_str(db_lib(), "sess.1795014400.46.NES\tSuper C (USA).nes", "90\tquit");
	db_set_str(db_lib(), "sess.1795018000.47.XX\tgone.bin", "90\tquit");
	db_set_str(db_lib(), "sess.1795020000.48.NES\tZero (USA).nes", "90\tquit");
	db_set_str(db_lib(), "sess.1795021000.49.NES\tTwice (USA).nes", "90\tquit");
	db_set_str(db_lib(), "chv.1446.101", "s");
	db_set_str(db_lib(), "chv.1446.102", "p");
	rg_web_unlocked(1446, 101);

	if (!hare_start(g_roms, g_card, g_shared, g_web)) {
		printf("  FAIL: the server did not start\n");
		rmtree(g_root);
		return 1;
	}
	pthread_create(&g_thread, NULL, server_loop, NULL);

	for (i = 0; i < sizeof routes / sizeof *routes; i++)
		CHECK(req("GET", routes[i], NULL, NULL, NULL, 0) == 401, "%s answered without the PIN", routes[i]);
	CHECK(req("POST", "/api/auth", NULL, hare_pin(), NULL, 0) == 200 && g_cookie[0], "no session from the PIN");
	for (i = 0; i < sizeof routes / sizeof *routes; i++)
		CHECK(req("GET", routes[i], g_cookie, NULL, NULL, 0) == 200, "%s refused with the PIN", routes[i]);

	/* Play */
	CHECK(req("GET", "/api/rg/play", g_cookie, NULL, body, sizeof body) == 200, "play refused");
	CHECK(json_ok(body), "play is not JSON: %.300s", body);
	CHECK(strstr(body, "\"user\":\"tester\""), "no account name");
	CHECK(strstr(body, "\"NES\":[\"NES\",\"#C4443A\"]"), "no NES shelf: %.200s", body);
	CHECK(strstr(body, "[1795000000,754,\"NES\",\"Contra (USA)\"]"), "no first session");
	CHECK(strstr(body, "[1795007200,300,\"ARC\",\"1944\"]"), "no arcade session");
	CHECK(strstr(body, "\"NES\\u0009Contra (USA)\":{\"title\":\"Contra\",\"art\":1"), "no Contra with its art: %.600s", body);
	CHECK(strstr(body, "\"ARC\\u00091944\":{\"title\":\"1944: The Loop Master\",\"art\":0,\"set\":null}"), "no arcade name");
	CHECK(strstr(body, "\"ARC\\u0009sf2\":{\"title\":\"SF2 Mine\""), "map.txt not over the shipped list");
	CHECK(strstr(body, "\"NES\\u0009Super C (USA)\":{\"title\":\"Super Contra\""), "map.txt not on NES");
	/* A shelf since removed: its time still counts, with no game entry */
	CHECK(strstr(body, "[1795018000,90,\"XX\",\"gone\"]"), "a session of a removed shelf dropped");
	CHECK(!strstr(body, "\"XX\\u0009gone\""), "a game of no shelf listed as a game");
	CHECK(strstr(body, "\"game\":1446,\"title\":\"Contra\""), "no set");
	CHECK(strstr(body, "[101,5,\"First Blood\",\"Beat stage 1\",\"s\",") && strstr(body, ",\"12345\"]"),
	      "101 not earned, synced, with its badge");
	CHECK(!strstr(body, "\"s\",0,\"12345\""), "101's unlock time missing");
	CHECK(strstr(body, "[102,10,\"Second \\\"Quoted\\\"\",\"A back\\\\slash\",\"p\",0,\"\"]"),
	      "102 not pending, or its words not escaped");
	CHECK(strstr(body, "\"set\":{\"game\":0,\"title\":\"Zero\",\"ach\":[]}"), "a set of no game: %.200s",
	      strstr(body, "Zero") ? strstr(body, "Zero") : body);
	CHECK(strstr(body, "\"set\":{\"game\":7,\"title\":\"Twice\",\"ach\":[[1,5,\"A\",\"B\",\"\",0,\"\"]]}"),
	      "a set with two heads: %.200s", strstr(body, "Twice") ? strstr(body, "Twice") : body);
	CHECK(req("POST", "/api/rg/play", g_cookie, NULL, NULL, 0) == 405, "play took a POST");
	CHECK(req("GET", "/api/rg/nothing", g_cookie, NULL, NULL, 0) == 404, "an unknown route answered");

	/* Art: by shelf and stem, from that shelf's .media only */
	CHECK(req("GET", "/api/rg/art?t=NES&f=Contra%20(USA)", g_cookie, NULL, body, sizeof body) == 200 &&
	      !strncmp(body, "\x89PNG", 4), "no art");
	CHECK(req("GET", "/api/rg/art?t=XX&f=Contra%20(USA)", g_cookie, NULL, NULL, 0) == 404, "art for no shelf");
	CHECK(req("GET", "/api/rg/art?t=NES&f=..%2F..%2F.userdata%2Farcs%2Fsecret", g_cookie, NULL, NULL, 0) == 404,
	      "art climbed out of .media");
	CHECK(req("GET", "/api/rg/art?t=NES&f=.hidden", g_cookie, NULL, NULL, 0) == 404, "a hidden name for art");

	/* Recordings: listed with their summaries, files from perf only */
	CHECK(req("GET", "/api/rg/perf", g_cookie, NULL, body, sizeof body) == 200, "perf refused");
	CHECK(body[0] == '[' && json_ok(body), "perf is not JSON: %.300s", body);
	CHECK(strstr(body, "{\"name\":\"" REC "\",\"frames\":21,\"system\":14,\"summary\":{\"start\":1795000000,\"fps\":59.9,\"full\":1}}"),
	      "no recording, or its summary wrong: %.300s", body);
	CHECK(strstr(body, "\"summary\":{\"fps\":60,\"replay\":1,\"replay_of\":\"" REC "\",\"replay_compared\":12}"),
	      "no replay, or its summary wrong: %.400s", body);
	CHECK(strstr(body, "\"name\":\"2026-11-25_10-00-00 NES Odd\"") && strstr(body, "\"summary\":{\"full\":1}"),
	      "nan and inf not left out of a summary: %.200s", body);
	CHECK(req("GET", "/api/rg/perf/file?n=2026-11-24_10-00-00%20NES%20Contra%20(USA).frames.csv", g_cookie, NULL,
	          body, sizeof body) == 200 && !strncmp(body, "t_ms,frame_ms", 13), "no frames.csv");
	CHECK(req("GET", "/api/rg/perf/file?n=..%2Fsecret.db", g_cookie, NULL, NULL, 0) == 404, "a file outside perf");
	CHECK(req("GET", "/api/rg/perf/file?n=..%2F..%2Farcs%2Fperf%2F" "x.system.csv", g_cookie, NULL, NULL, 0) == 404,
	      "a path, even back into perf");
	CHECK(req("GET", "/api/rg/perf/file?n=secret.db", g_cookie, NULL, NULL, 0) == 404, "a name that is no recording");
	CHECK(req("GET", "/api/rg/perf/file?n=.system.csv", g_cookie, NULL, NULL, 0) == 404, "a hidden name");

	g_stop = 1;
	pthread_join(g_thread, NULL);
	hare_stop();
	db_shutdown();
	rmtree(g_root);
	if (failures) { printf("%d failed\n", failures); return 1; }
	printf("ok: behind the PIN, JSON, names escaped, art and recordings from their folders only\n");
	return 0;
}
