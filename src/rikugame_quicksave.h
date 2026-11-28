/* Quick saves: diatom's hotkeys (HOTKEY key=save, load, slot_prev,
 * slot_next) on the in-game menu's numbered slots. The current slot is the
 * newest state's when a game starts (slot 1 when there is none), and moves
 * with MENU+Left/Right and with a save or load from the menu. Quick Save
 * "Next Slot" saves into the slot after the current one when the current one
 * holds a state, wrapping after the last, so a quick load takes the newest
 * back; "Same Slot" saves over the current one. Each save writes the frame
 * beside its state, as the menu's do, so the slot strip shows it. */
#ifndef RIKUGAME_QUICKSAVE_H
#define RIKUGAME_QUICKSAVE_H

#include <stdbool.h>

/* A game starts: slot N is `<prefix>N.state` with `<prefix>N.bmp`. An empty
 * prefix is a game with no quick saves. */
void rg_quick_begin(const char *prefix);

/* The same from the menu's own paths for slots 1 and 2, which must be
 * `<prefix>1.state` and `<prefix>2.state`. In any other shape quick saves
 * are off for the game, and the log says so, as their files would be none
 * the menu's slots show. */
void rg_quick_begin_slots(const char *slot1, const char *slot2);

/* The menu saved to or loaded from a numbered slot */
void rg_quick_used(int slot);

/* Quick Save: Next Slot (true) or Same Slot, kept on the device */
bool        rg_quick_next(void);
void        rg_quick_next_set(bool on);
const char *rg_quick_label(void);

/* A line from diatom: a HOTKEY, or the reply to a quick save or load */
void rg_quick_line(const char *line);

#endif
