/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The colours a UI theme draws the launcher in. A theme is a card set
 * (src/cards.h) with a palette: the palette follows the set by its id, and a
 * set without one of its own draws in TortOS's colours.
 *
 * ui.h's colour names (UI_BG_*, UI_TEXT*, UI_CYAN_*) and main.c's
 * MENU_ACCENT read the palette in use, so every screen follows the theme
 * without knowing about it. */
#ifndef RIKUGAME_THEMES_H
#define RIKUGAME_THEMES_H

#include <SDL.h>
#include <stdbool.h>

typedef struct {
	const char *cards;           /* the card set's id in CARD_SETS */
	Uint8       bg[3];           /* the background behind everything */
	SDL_Color   text, soft, dim; /* UI_TEXT, UI_TEXT_SOFT and UI_TEXT_DIM */
	Uint8       cyan[3];         /* UI_CYAN: earned achievements, the mark */
	unsigned    menu;            /* MENU_ACCENT: the menus' frame, 0xRRGGBB */
	Uint8       panel[3];        /* a menu panel's fill */
	SDL_Color   plate;           /* the selected row's plate */
	/* The generated card's gradient: a grey from v0 at the top to v0 - dv at
	 * the foot, each channel scaled by its tint */
	Uint8       card_v0, card_dv;
	float       card_tint[3];
	/* The menus' frame as a gradient, left to right through these colours
	 * (0xRRGGBB); none when frame_n is 0, and the frame is `menu` */
	const unsigned *frame;
	int         frame_n;
	/* The rule under a menu's heading and the arrows where its list carries
	 * on. A rule of 0 is the menu's own colour at rule_a. */
	unsigned    rule;
	Uint8       rule_a;
	SDL_Color   arrow;
	/* The shelf's depth. TortOS fades a card toward the background as it
	 * moves off centre. A theme with side_shade under 255 draws side cards
	 * opaque, shaded toward that grey instead, and shadow (an alpha) lays a
	 * soft shadow under every card. */
	Uint8       side_shade;
	Uint8       shadow;
	/* A menu value that reads "on", in this colour on every row; none when
	 * its alpha is 0, and it is grey until its row is selected */
	SDL_Color   on;
	/* A slider's empty track */
	SDL_Color   track;
	/* ChaOS Pixel Cards: the shelf's cards are drawn, each system's name in
	 * the ChaOS logo's pixel letters on a ground from ground_top to
	 * ground_bot (pixname.c), instead of loaded */
	bool        pixel;
	SDL_Color   ground_top, ground_bot, ink;   /* ink: a name's letters but the last word's */
} rg_palette;

/* The palette in use. Never NULL: TortOS's colours until a theme is set. */
extern const rg_palette *rg_pal;

/* The palette of the card set `cards`, or TortOS's for one without its own. */
void rg_theme_apply(const char *cards);

/* A menu panel's frame (ui_panel's outer rounded rectangle) in the theme's
 * gradient. False when the theme has none, and the caller draws its own. */
bool rg_theme_frame(SDL_Renderer *r, const SDL_Rect *q, int radius);

/* A card's colour on the shelf at closeness c (1 centred, 0 a step or more
 * off), from the alpha the shelf would fade it to. */
SDL_Color rg_theme_card(float c, Uint8 alpha);

/* The theme's shadow under a card whose box on screen is (x, y, w, h) */
void rg_theme_card_shadow(SDL_Renderer *r, float x, float y, float w, float h, float c);

/* Frees the textures the theme drew (the frame, the shadow, the pixel
 * cards' ground). With the renderer they were made for, at ui_quit. */
void rg_theme_release(void);

/* A system's card for a pixel theme: `*held` drawn again if its pixels have
 * moved, or a new one. Its size is PN_W x PN_H. */
SDL_Texture *rg_theme_pixel_card(SDL_Renderer *r, SDL_Texture **held, const char *name,
                                 unsigned accent, bool focused, int *w, int *h);

/* Whether a pixel card is still forming or scattering: the shelf keeps
 * drawing while one is. */
bool rg_theme_pixel_moving(void);

#endif
