/* A recording asked to be replayed (src/rikugame_replay.h):
 *
 *     make check-replay
 *
 * The request is taken once and its file removed; the recording's header
 * gives the core, the game and the shelf, in diatom's format; a request for
 * no recording, for a file that isn't one, for a header short of a field or
 * with a path as its core, starts nothing. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "rikugame_replay.h"

static int failures;
#define CHECK(c, ...) do { if (!(c)) { printf("  FAIL: " __VA_ARGS__); printf("\n        at line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static char g_dir[256];

static void put(const char *name, const char *text)
{
	char path[600];
	FILE *f;

	snprintf(path, sizeof path, "%s/%s", g_dir, name);
	if ((f = fopen(path, "w"))) { fputs(text, f); fclose(f); }
}

static bool ask(const char *base, rg_replay_req *rq)
{
	char req[600], line[700];

	snprintf(req, sizeof req, "%s/request", g_dir);
	snprintf(line, sizeof line, "%s/%s\n", g_dir, base);
	put("request", line);
	return rg_replay_take(req, rq);
}

int main(void)
{
	char req[600], cmd[600], name[64];
	rg_replay_req rq;

	snprintf(g_dir, sizeof g_dir, "/tmp/tortos-replay-check-%ld", (long)getpid());
	snprintf(cmd, sizeof cmd, "mkdir -p '%s'", g_dir);
	if (system(cmd) != 0) return 1;
	snprintf(req, sizeof req, "%s/request", g_dir);

	put("2026-11-27_10-00-00 SAT Game (Japan).input",
	    "diatom-input 1\ncore yabanjin_libretro.so\ncorename Yabanjin\ncoreversion 0.5.2\n"
	    "rom /mnt/SDCARD/Roms/Saturn/Game (Japan).m3u\ntag SAT\nfps 59.826000\nclock 1795000000\n"
	    "port 0 1\nopt yabanjin_x on\nbegin\ni 0 0 0 0008\ncore not_this.so\ne 600\n");
	CHECK(!rg_replay_take(req, &rq), "a request with no file");
	CHECK(ask("2026-11-27_10-00-00 SAT Game (Japan)", &rq), "a recording's request refused");
	CHECK(!strcmp(rq.core, "yabanjin_libretro.so") && !strcmp(rq.tag, "SAT") &&
	      !strcmp(rq.rom, "/mnt/SDCARD/Roms/Saturn/Game (Japan).m3u"),
	      "the header read as core '%s', shelf '%s', game '%s'", rq.core, rq.tag, rq.rom);
	CHECK(strstr(rq.base, "/2026-11-27_10-00-00 SAT Game (Japan)") && !strstr(rq.base, ".input"), "the base: %s", rq.base);
	CHECK(access(req, F_OK) != 0, "the request left behind");
	CHECK(!rg_replay_take(req, &rq), "a request taken twice");
	rg_replay_core_name(&rq, name, sizeof name);
	CHECK(!strcmp(name, "yabanjin"), "the core's short name: %s", name);

	CHECK(!ask("none", &rq) && access(req, F_OK) != 0, "a request for no recording, or left behind");
	put("other.input", "t_ms,fps\n0,60\n");
	CHECK(!ask("other", &rq), "a file that is no recording");
	put("short.input", "diatom-input 1\ncore yabanjin_libretro.so\ntag SAT\nbegin\n");
	CHECK(!ask("short", &rq), "a header with no game");
	put("path.input", "diatom-input 1\ncore ../../bin/sh\nrom /r\ntag SAT\nbegin\n");
	CHECK(!ask("path", &rq), "a core that is a path");
	put("request", "\n");
	CHECK(!rg_replay_take(req, &rq) && access(req, F_OK) != 0, "an empty request, or left behind");

	snprintf(cmd, sizeof cmd, "rm -r '%s'", g_dir);
	if (system(cmd) != 0) failures++;
	if (failures) { printf("%d check(s) FAILED\n", failures); return 1; }
	printf("ok: a replay's request is taken once and its recording's header read\n");
	return 0;
}
