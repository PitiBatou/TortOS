/* RikuGame: decide what each frame of the Controllers page does and what it
 * shows, apart from main.c's controllers_screen, which reads input and draws.
 * Without SDL or the app, tools/controllers-check.c can run it on made-up
 * frames.
 *
 * The page lists each player and their controller, unjoined pads, the
 * 4-Player Adapter and Ext. Cont. Joins As where the device has them, and
 * Reassign, which asks each player's controller for Start in turn: the
 * device's own Start keeps player 1 to it alone, and a second Start from a
 * controller already given a player ends it. Opened for a lost controller
 * (`lost`, bit 0 for player 1), it shows a red line until the controller
 * returns and Continue first. When every lost controller is back, or
 * Reassign ends, it counts down 3 seconds and resumes. On the shelf
 * (`shelf`) it shows only the next-launch settings. */
#ifndef RIKUGAME_CONTROLLERS_H
#define RIKUGAME_CONTROLLERS_H

#include <stdbool.h>

#include "menu.h"

/* platform.h's PLAT_PLAYER_KEY and PLAT_PLAYER_TEXT (main.c checks) */
#define RG_CTL_KEY   96
#define RG_CTL_TEXT  64
#define RG_CTL_OPTS  4
#define RG_CTL_ROWS  24

typedef struct {
	int lost;              /* players whose controller went, when it opened */
	bool shelf;            /* from the system menu: the adapter alone */
	int nopt;              /* the adapter's options, up to RG_CTL_OPTS */
	int first;             /* Ext. Cont. Joins As: 1, 2, or 0: no row */
	int step;              /* the player asked for, or -1: not reassigning */
	int act;               /* the row chosen, of the ones that do something */
	unsigned shown_at;     /* counting down since, or 0 */
	char keys[4][RG_CTL_KEY], names[4][RG_CTL_TEXT];  /* Reassign's answers */
	/* the rows' text, kept for as long as the rows point at it */
	char notes[4][RG_CTL_TEXT], val[4][RG_CTL_TEXT], label[4][RG_CTL_TEXT], count[32];
	char first_val[16];
} rg_ctl;

/* One frame's input, as the screen read it */
typedef struct {
	unsigned now;          /* ms */
	int off;               /* players whose controller is gone now */
	int connected;         /* controllers connected, the device's own not counted */
	bool accept;           /* A, pressed this frame */
	bool start;            /* the device's own Start, pressed this frame */
	const char *pad_key;   /* a controller's Start this frame: its key, or NULL */
	const char *pad_name;
} rg_ctl_in;

/* What reading has effects of its own, asked only when the page needs it,
 * as the screen always did: a held direction (its repeat timer moves), Back
 * or MENU closing the menus (MENU closes them all), and the screen changed
 * (said once in the log). */
enum { RG_CTL_UP, RG_CTL_DOWN, RG_CTL_LEFT, RG_CTL_RIGHT };
typedef struct {
	void *ctx;
	bool (*repeat)(void *ctx, int dir);
	bool (*leaving)(void *ctx);
	bool (*screen_moved)(void *ctx);   /* Back sent because the screen changed */
} rg_ctl_io;

typedef enum {
	RG_CTL_STAY,           /* nothing more to do this frame */
	RG_CTL_RESUME,         /* the game is to resume: the page closes */
	RG_CTL_LEAVE,          /* back to the menu: the page closes */
	RG_CTL_OPTION,         /* step adapter option `opt` by `dir` */
	RG_CTL_ASSIGN,         /* hand keys[0..count-1] over as the players */
	RG_CTL_FIRST,          /* Ext. Cont. Joins As is now `first` */
} rg_ctl_do;

typedef struct {
	rg_ctl_do what;
	int opt, dir, count;
	bool clear_pressed;    /* this frame's presses are consumed and cleared */
} rg_ctl_result;

void rg_ctl_open(rg_ctl *c, int lost, bool shelf, int nopt, int first);
rg_ctl_result rg_ctl_update(rg_ctl *c, const rg_ctl_in *in, const rg_ctl_io *io);

/* The page's rows into rows (RG_CTL_ROWS), their colours (0: the default)
 * into colors; how many, and the selected row into *sel (-1: none).
 * players, n: plat_players' rows (read only when not reassigning, and not on
 * the shelf); unjoined, u: plat_pads_unjoined's (read only while choosing,
 * not on the shelf); opt_label and opt_value: the adapter's options. */
int rg_ctl_rows(rg_ctl *c, int off, unsigned now,
                char (*players)[2][RG_CTL_TEXT], int n,
                char (*unjoined)[RG_CTL_TEXT], int u,
                const char *const *opt_label, const char *const *opt_value,
                menu_row *rows, unsigned *colors, int *sel);

#endif
