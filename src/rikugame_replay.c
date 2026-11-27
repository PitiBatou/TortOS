/* A recording replayed: src/rikugame_replay.h */
#include "rikugame_replay.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* `line` without its line end; the text after `key` and a space, or NULL */
static const char *field(char *line, const char *key)
{
	size_t n = strlen(key);

	line[strcspn(line, "\r\n")] = '\0';
	return !strncmp(line, key, n) && line[n] == ' ' ? line + n + 1 : NULL;
}

bool rg_replay_header(const char *base, rg_replay_req *rq)
{
	char path[1100], line[1200];
	const char *v;
	FILE *f;

	memset(rq, 0, sizeof *rq);
	if (snprintf(rq->base, sizeof rq->base, "%s", base) >= (int)sizeof rq->base) return false;
	snprintf(path, sizeof path, "%s.input", base);
	if (!(f = fopen(path, "r"))) return false;
	if (!fgets(line, sizeof line, f) || strncmp(line, "diatom-input 1", 14)) {
		fclose(f);
		return false;
	}
	while (fgets(line, sizeof line, f)) {
		if (!strncmp(line, "begin", 5)) break;
		if ((v = field(line, "core")))      snprintf(rq->core, sizeof rq->core, "%s", v);
		else if ((v = field(line, "rom")))  snprintf(rq->rom, sizeof rq->rom, "%s", v);
		else if ((v = field(line, "tag")))  snprintf(rq->tag, sizeof rq->tag, "%s", v);
	}
	fclose(f);
	return rq->core[0] && rq->rom[0] && rq->tag[0] && !strchr(rq->core, '/') && rq->core[0] != '.';
}

bool rg_replay_take(const char *file, rg_replay_req *rq)
{
	char base[1024] = "";
	FILE *f = fopen(file, "r");

	if (!f) return false;
	if (!fgets(base, sizeof base, f)) base[0] = '\0';
	fclose(f);
	unlink(file);
	base[strcspn(base, "\r\n")] = '\0';
	if (!base[0]) return false;
	if (!rg_replay_header(base, rq)) {
		fprintf(stderr, "replay: no recording at %s\n", base);
		return false;
	}
	return true;
}

void rg_replay_core_name(const rg_replay_req *rq, char *out, size_t n)
{
	const char *end = strstr(rq->core, "_libretro");

	snprintf(out, n, "%.*s", (int)(end ? (size_t)(end - rq->core) : strlen(rq->core)), rq->core);
}
