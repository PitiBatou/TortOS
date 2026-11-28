/* A recording replayed.
 *
 * Diatom records a game's input beside a performance recording
 * (`<base>.input`, its format in diatom's src/rikugame_replay.h) and plays
 * it again when RUN names it (`replay=<base>`). A replay is asked for from
 * outside, by a benchmark: REPLAY_REQUEST_FILE (device/arcs_shared.h) holds
 * the recording's path without an extension, on one line. At the shelf the
 * launcher takes the request, removes the file, reads the recording's
 * header for its core, game and shelf, and starts that game as a replay.
 *
 * A replay is no play of the player's: it gets no state to resume and none
 * to leave, no picture, no achievements, no quick saves, no disc kept as
 * the one last in and no Play Activity session. MENU ends it. */
#ifndef RIKUGAME_REPLAY_H
#define RIKUGAME_REPLAY_H

#include <stdbool.h>
#include <stddef.h>

typedef struct rg_replay_req {
	char base[1024];   /* the recording, without an extension */
	char core[128];    /* the core's file, as in TortOS/cores */
	char rom[1024];    /* the game's path */
	char tag[64];      /* its shelf */
} rg_replay_req;

/* The header of `<base>.input`. False when it isn't a recording, or names no
 * core, game or shelf, or a core that isn't a plain file name. */
bool rg_replay_header(const char *base, rg_replay_req *rq);

/* The request waiting in `file`, taken: the file is removed whatever it
 * holds. False when there is none or its recording can't be read. */
bool rg_replay_take(const char *file, rg_replay_req *rq);

/* The core's short name ("yabanjin" from "yabanjin_libretro.so") */
void rg_replay_core_name(const rg_replay_req *rq, char *out, size_t n);

#endif
