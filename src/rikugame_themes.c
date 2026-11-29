/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "rikugame_themes.h"
#include "pixname.h"

#include <math.h>
#include <string.h>

/* TortOS's own colours: the values ui.h and main.c name. The Console Logos
 * sets draw in them. */
static const rg_palette TORTOS = {
	.cards     = "",
	.bg        = { 7, 8, 12 },
	.text      = { 237, 237, 242, 255 },
	.soft      = { 198, 201, 214, 255 },
	.dim       = { 148, 153, 172, 255 },
	.cyan      = { 61, 214, 255 },
	.menu      = 0x3DD6FFu,
	.panel     = { 22, 24, 32 },
	.plate     = { 255, 255, 255, 34 },
	.card_v0   = 38,
	.card_dv   = 18,
	.card_tint = { 0.86f, 0.92f, 1.20f },
	.rule_a    = 70,
	.arrow     = { 138, 143, 163, 200 },
	.side_shade = 255,
	.track     = { 255, 255, 255, 34 },
};

/* Segata White: the white Sega Saturn's light grey, and its Japanese pad. The
 * A, B and C buttons (green, yellow, blue) are the menus' frame. Start's and
 * the shoulders' magenta marks what is selected or on; X, Y and Z's grey is
 * the rest. One palette for the three regions' card sets. */
static const unsigned SEGATA_FRAME[] = { 0x01936Bu, 0xFDCF01u, 0x035AC8u };
#define SEGATA(id) { \
	.cards     = id, \
	.bg        = { 222, 223, 228 }, \
	.text      = { 28, 28, 30, 255 }, \
	.soft      = { 62, 62, 66, 255 }, \
	.dim       = { 112, 112, 116, 255 }, \
	.cyan      = { 0x97, 0x3B, 0x60 }, \
	.menu      = 0x973B60u, \
	.panel     = { 245, 245, 246 }, \
	.plate     = { 0x97, 0x3B, 0x60, 44 }, \
	.card_v0   = 246, \
	.card_dv   = 34, \
	.card_tint = { 1.0f, 1.0f, 1.01f }, \
	.frame     = SEGATA_FRAME, \
	.frame_n   = 3, \
	.rule      = 0x973B60u, \
	.rule_a    = 200, \
	.arrow     = { 0x97, 0x3B, 0x60, 230 }, \
	.side_shade = 196, \
	.shadow    = 70, \
	.on        = { 0x97, 0x3B, 0x60, 255 }, \
	.track     = { 0xB6, 0xB6, 0xB6, 140 }, \
}
static const rg_palette SEGATA_JP = SEGATA("segata-white-jp");
static const rg_palette SEGATA_EU = SEGATA("segata-white-eu");
static const rg_palette SEGATA_US = SEGATA("segata-white-us");

/* ChaOS Pixel Cards: SkyWalker541's ChaOS theme (pixname.c). Each system's
 * name in the ChaOS logo's pixel letters; the ground and menus in ChaOS's
 * colours, the logo's orange on the menus. */
static const rg_palette CHAOS = {
	.cards      = "chaos-pixel",
	.bg         = { 0x17, 0x15, 0x1C },
	.text       = { 237, 237, 242, 255 },
	.soft       = { 198, 201, 214, 255 },
	.dim        = { 148, 153, 172, 255 },
	.cyan       = { 0x39, 0xC5, 0xD6 },
	.menu       = 0xFF7A2Fu,
	.panel      = { 22, 24, 32 },
	.plate      = { 255, 255, 255, 34 },
	.card_v0    = 38,
	.card_dv    = 18,
	.card_tint  = { 0.86f, 0.92f, 1.20f },
	.rule_a     = 70,
	.arrow      = { 138, 143, 163, 200 },
	.side_shade = 255,
	.track      = { 255, 255, 255, 34 },
	.pixel      = true,
	.ground_top = { 34, 38, 51, 255 },
	.ground_bot = { 25, 28, 38, 255 },
	.ink        = { 0xF4, 0xEA, 0xD5, 255 },
};

/* Its light version: the ChaOS logo's cream as the ground, its dark outline
 * colour as the ink, its orange and cyan kept */
static const rg_palette CHAOS_LIGHT = {
	.cards      = "chaos-pixel-light",
	.bg         = { 0xF4, 0xEA, 0xD5 },
	.text       = { 26, 24, 32, 255 },
	.soft       = { 58, 54, 70, 255 },
	.dim        = { 110, 104, 120, 255 },
	.cyan       = { 0x39, 0xC5, 0xD6 },
	.menu       = 0xFF7A2Fu,
	.panel      = { 251, 246, 236 },
	.plate      = { 58, 52, 70, 40 },
	.card_v0    = 240,
	.card_dv    = 24,
	.card_tint  = { 1.0f, 0.98f, 0.93f },
	.rule_a     = 120,
	.arrow      = { 0x3A, 0x34, 0x46, 200 },
	.side_shade = 205,
	.shadow     = 60,
	.track      = { 58, 52, 70, 40 },
	.pixel      = true,
	.ground_top = { 0xF6, 0xF0, 0xE2, 255 },
	.ground_bot = { 0xE4, 0xD9, 0xC1, 255 },
	.ink        = { 0x3A, 0x34, 0x46, 255 },
};

/* The themes with colours of their own, by card set */
static const rg_palette *const PALETTES[] = {
	&SEGATA_JP, &SEGATA_EU, &SEGATA_US, &CHAOS, &CHAOS_LIGHT,
	NULL,
};

const rg_palette *rg_pal = &TORTOS;

/* The frame as drawn for one panel size, kept while the theme and size hold */
static struct {
	SDL_Texture *tex;
	const rg_palette *pal;
	int w, h, radius;
} g_frame[4];
static int g_frame_next;
static SDL_Texture *g_shadow;

void rg_theme_release(void)
{
	int i;

	for (i = 0; i < 4; i++) {
		if (g_frame[i].tex) SDL_DestroyTexture(g_frame[i].tex);
		g_frame[i].tex = NULL;
	}
	if (g_shadow) SDL_DestroyTexture(g_shadow);
	g_shadow = NULL;
	pn_release();
}

void rg_theme_apply(const char *cards)
{
	int i;

	rg_theme_release();
	rg_pal = &TORTOS;
	for (i = 0; cards && PALETTES[i]; i++)
		if (!strcmp(PALETTES[i]->cards, cards)) {
			rg_pal = PALETTES[i];
			break;
		}
	if (rg_pal->pixel) pn_ground(rg_pal->ground_top, rg_pal->ground_bot, rg_pal->ink);
}

SDL_Texture *rg_theme_pixel_card(SDL_Renderer *r, SDL_Texture **held, const char *name,
                                 unsigned accent, bool focused, int *w, int *h)
{
	*held = pn_card(r, *held, name, accent, focused);
	*w = *held ? PN_W : 0;
	*h = *held ? PN_H : 0;
	return *held;
}

bool rg_theme_pixel_moving(void)
{
	return pn_animating();
}

static unsigned mix(unsigned a, unsigned b, float t)
{
	int i;
	unsigned out = 0;

	for (i = 16; i >= 0; i -= 8) {
		int ca = (int)(a >> i) & 255, cb = (int)(b >> i) & 255;
		out |= (unsigned)(ca + (int)((cb - ca) * t)) << i;
	}
	return out;
}

/* The frame's pixels: the gradient across, the rounded corners' coverage as
 * alpha. Drawn once on the CPU for a size; the frame is then one copy. */
static SDL_Texture *frame_make(SDL_Renderer *r, int w, int h, int radius)
{
	const int n = rg_pal->frame_n;
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
	SDL_Texture *t;
	int x, y;

	if (!s) return NULL;
	for (y = 0; y < h; y++) {
		Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch);
		for (x = 0; x < w; x++) {
			float k = (float)x / (w - 1) * (n - 1);
			int i = (int)k < n - 1 ? (int)k : n - 2;
			unsigned c = mix(rg_pal->frame[i], rg_pal->frame[i + 1], k - i);
			int cx = x < radius ? radius : x >= w - radius ? w - radius - 1 : x;
			int cy = y < radius ? radius : y >= h - radius ? h - radius - 1 : y;
			float d = sqrtf((float)((x - cx) * (x - cx) + (y - cy) * (y - cy)));
			float a = d <= radius - 1 ? 1.0f : d >= radius ? 0.0f : radius - d;

			row[x] = SDL_MapRGBA(s->format, (Uint8)(c >> 16), (Uint8)(c >> 8), (Uint8)c,
			                     (Uint8)(a * 255));
		}
	}
	t = SDL_CreateTextureFromSurface(r, s);
	SDL_FreeSurface(s);
	if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
	return t;
}

bool rg_theme_frame(SDL_Renderer *r, const SDL_Rect *q, int radius)
{
	int i;

	if (rg_pal->frame_n < 2 || q->w < 2 || q->h < 2) return false;
	for (i = 0; i < 4; i++)
		if (g_frame[i].tex && g_frame[i].pal == rg_pal && g_frame[i].w == q->w &&
		    g_frame[i].h == q->h && g_frame[i].radius == radius)
			break;
	if (i == 4) {
		i = g_frame_next;
		g_frame_next = (g_frame_next + 1) % 4;
		if (g_frame[i].tex) SDL_DestroyTexture(g_frame[i].tex);
		g_frame[i].tex = frame_make(r, q->w, q->h, radius);
		g_frame[i].pal = rg_pal;
		g_frame[i].w = q->w;
		g_frame[i].h = q->h;
		g_frame[i].radius = radius;
		if (!g_frame[i].tex) return false;
	}
	SDL_RenderCopy(r, g_frame[i].tex, NULL, q);
	return true;
}

SDL_Color rg_theme_card(float c, Uint8 alpha)
{
	Uint8 v;

	if (rg_pal->side_shade == 255) return (SDL_Color){ 255, 255, 255, alpha };
	v = (Uint8)(rg_pal->side_shade + (255 - rg_pal->side_shade) * c);
	return (SDL_Color){ v, v, v, 255 };
}

/* The shadow's texture: a soft-edged black rectangle, its edge a quarter of
 * its size, stretched under each card */
#define SHADOW_W 64
#define SHADOW_H 80
#define SHADOW_EDGE 16

void rg_theme_card_shadow(SDL_Renderer *r, float x, float y, float w, float h, float c)
{
	SDL_FRect dst;
	float grow;

	if (!rg_pal->shadow) return;
	if (!g_shadow) {
		SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, SHADOW_W, SHADOW_H, 32,
		                                                SDL_PIXELFORMAT_RGBA32);
		int px, py;

		if (!s) return;
		for (py = 0; py < SHADOW_H; py++) {
			Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + py * s->pitch);
			for (px = 0; px < SHADOW_W; px++) {
				float ex = px < SHADOW_EDGE ? (px + 0.5f) / SHADOW_EDGE :
				           px >= SHADOW_W - SHADOW_EDGE ? (SHADOW_W - px - 0.5f) / SHADOW_EDGE : 1.0f;
				float ey = py < SHADOW_EDGE ? (py + 0.5f) / SHADOW_EDGE :
				           py >= SHADOW_H - SHADOW_EDGE ? (SHADOW_H - py - 0.5f) / SHADOW_EDGE : 1.0f;
				float a = ex * ey;

				a = a * a * (3.0f - 2.0f * a);   /* smoothstep: no hard rim */
				row[px] = SDL_MapRGBA(s->format, 0, 0, 0, (Uint8)(a * 255));
			}
		}
		g_shadow = SDL_CreateTextureFromSurface(r, s);
		SDL_FreeSurface(s);
		if (!g_shadow) return;
		SDL_SetTextureBlendMode(g_shadow, SDL_BLENDMODE_BLEND);
	}
	/* Larger and lower than the card, as if lit from above; the cards
	 * further back cast a softer one */
	grow = 0.10f + 0.06f * (1.0f - c);
	dst.w = w * (1.0f + grow * 2.0f);
	dst.h = h * (1.0f + grow * 1.6f);
	dst.x = x - w * grow;
	dst.y = y - h * grow * 0.4f + h * 0.03f;
	SDL_SetTextureAlphaMod(g_shadow, (Uint8)(rg_pal->shadow * (0.55f + 0.45f * c)));
	SDL_RenderCopyF(r, g_shadow, NULL, &dst);
}
