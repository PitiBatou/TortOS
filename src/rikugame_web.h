/* Over The Hare's two pages of ours, Play Activity and Performance
 * (res/web/rikugame.js): what they read from the device, under /api/rg/.
 *
 *   GET /api/rg/play          play sessions, each game's name, whether it has
 *                             box art, its RetroAchievements set (earned,
 *                             synced or pending, when, the badge) and the
 *                             account's name, as JSON
 *   GET /api/rg/art?t=&f=     a game's box art, by shelf tag and file name
 *   GET /api/rg/perf          the performance recordings in
 *                             .userdata/arcs/perf, with their summaries
 *   GET /api/rg/perf/file?n=  one of a recording's files, to download
 *
 * hare.c hands every /api/rg/ request here once the PIN is accepted. */
#ifndef RIKUGAME_WEB_H
#define RIKUGAME_WEB_H

#include <stdbool.h>

#include "httpd.h"

/* True when the request was ours (and answered) */
bool rg_web_route(httpd_req *r, bool done);

/* An achievement unlocked now: its time, kept beside TortOS's own record */
void rg_web_unlocked(int game, int id);

#endif
