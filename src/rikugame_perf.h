/* The performance overlay's choices: its level (Off, FPS, Graph, Full, as
 * the Steam Deck's) and whether a game's readings are recorded, kept on the
 * device. The in-game Info page sets them, and so do diatom's MENU+Up and
 * MENU+Down (HOTKEY key=perf_more, perf_less) while a game runs; the device
 * passes them to its emulator (plat_perf_changed). */
#ifndef RIKUGAME_PERF_H
#define RIKUGAME_PERF_H

#include <stdbool.h>

#define RG_PERF_LEVELS 4

int         rg_perf_level(void);
void        rg_perf_level_set(int level);
const char *rg_perf_level_name(int level);
bool        rg_perf_record(void);
void        rg_perf_record_set(bool on);

/* A HOTKEY line from diatom: perf_more and perf_less step the level and say so */
void rg_perf_line(const char *line);

#endif
