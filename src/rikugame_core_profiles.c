/* RikuGame: the cores' profiles on the RG ARC-S, apart from its hardware
 * (src/device/arcs.c, which hands them to the launcher through plat_options,
 * plat_pad_options, plat_input_map and the per-output hooks): each core's map
 * of the ARC's buttons, its in-game Options, its 4-Player Adapter, which of
 * those the Display screen keeps per output, and what HDMI starts from. Data
 * and lookups, no device: tools/profiles-check.c (make check-profiles) checks
 * the tables hold together. Moved from arcs.c, 2026-11-11 (GPT 6.1 Sol
 * review, 4), as it was. */
#include <stdio.h>
#include <string.h>

#include "rikugame_core_profiles.h"

/* Each game gets its own console's pad, laid out where that pad had its
 * buttons, rather than the ARC's labels: TortOS's menus keep the labels. The
 * ARC's face buttons are A B C along the bottom and X Y Z above, so on a
 * two-button console A (left) is the pad's left button, B its right one, and
 * the turbo above each (X over A, Y over B) fires the button below it.
 *
 * A map is Diatom's (SETMAP): ARC button : RetroPad button, where the ARC's
 * buttons are Diatom's a b c x y z l1 r1 l2 r2 (its port/arcs.c) and the
 * targets are RetroPad names. Two sources on one target fire for either.
 * Which RetroPad button is which console button is each CORE's choice, so a
 * map is per system AND core, checked in the core's own source at the commit
 * shipped (TortOS v2.1.1's cores, 2026-10-31):
 *
 *   mgba                 A = A, B = B (TortOS v2.1.1's)
 *   genesis_plus_gx      6-button: Y = A, B = B, A = C, L = X, X = Y, R = Z,
 *                        SELECT = MODE (b7e79b3, libretro.c); the Master
 *                        System and Game Gear: B = button 1, A = button 2
 *                        (INPUT_B is INPUT_BUTTON1, core/input_hw/input.h)
 *   fbneo                columns: bottom row B, A, R, top row Y, X, L, then R2, L2
 *                        (libretro/FBNeo 72af9e23, retro_input.cpp, its classic pad)
 *   picodrive            B = B, A = C, X = Y, Y = A, L = X, R = Z (libretro/picodrive
 *                        1890c29, platform/libretro/libretro.c's descriptors)
 *   mednafen_supergrafx  A = I, B = II, Y = III, X = IV, L = V, R = VI, L2 = Mode
 *                        (libretro/beetle-supergrafx-libretro 9c11dcd, libretro.cpp)
 *   nestopia             A = A, B = B, X and Y its own turbo (libretro/nestopia
 *                        f1e02d1, libretro/libretro.cpp)
 *   gambatte             A = A, B = B (libretro/gambatte-libretro 77f2567,
 *                        libgambatte/libretro/libretro.cpp)
 *   snes9x               the SNES's own names (libretro/snes9x fae2fea,
 *                        libretro/libretro.cpp)
 *   mednafen_ngp         B = A, A = B (TortOS v2.1.1's, a50d5ac, libretro.c)
 *   pcsx_rearmed         B = Cross, A = Circle, X = Triangle, Y = Square
 *                        (libretro/pcsx_rearmed 7b0e8f8, frontend/libretro.c)
 *
 * A core added or swapped in needs its own line here, from its source: a
 * system's map is never assumed to suit another core. A player can override
 * one with "map.<TAG>.<core>" in the device's database. Where a map is
 * given, the system's turbo map (turbo.<TAG>, which assumes the Pixel 2's
 * buttons) is not sent: the turbo is in the map. */
static const struct { const char *tag, *core, *map; } input_maps[] = {
	/* NES and its disk system: A, B -> B, A; turbo B, A */
	{ "NES",  "nestopia",          "a:b,b:a,x:b~3,y:a~3" },
	{ "FDS",  "nestopia",          "a:b,b:a,x:b~3,y:a~3" },
	{ "GB",   "gambatte",          "a:b,b:a,x:b~3,y:a~3" },
	{ "GBC",  "gambatte",          "a:b,b:a,x:b~3,y:a~3" },
	/* GBA: the same, its L and R where the ARC's are */
	{ "GBA",  "mgba",              "a:b,b:a,x:b~3,y:a~3" },
	/* SNES: Y B along the bottom, X A above (A and C: B, A; X and Y: Y, X),
	 * and its L and R on C and Z as well as on the shoulders */
	{ "SFC",  "snes9x",            "a:b,b:a,x:y,y:x,c:r1,z:l1" },
	/* Genesis and Sega CD as labelled: A B C, X Y Z. L1 and R1 stay the
	 * core's L and R, an extra X and Z */
	{ "MD",   "genesis_plus_gx",   "a:y,b:b,c:a,x:l1,y:x,z:r1" },
	{ "SCD",  "genesis_plus_gx",   "a:y,b:b,c:a,x:l1,y:x,z:r1" },
	/* 32X as labelled too */
	{ "32X",  "picodrive",         "a:y,b:b,c:a,x:l1,y:x,z:r1" },
	/* Master System, Game Gear: A = 1, B = 2 */
	{ "SMS",  "genesis_plus_gx",   "a:b,b:a,x:b~3,y:a~3" },
	{ "GG",   "genesis_plus_gx",   "a:b,b:a,x:b~3,y:a~3" },
	/* PC Engine and CD, 2-button: A = II, B = I. L2 would switch the pad to
	 * 6 buttons and C and Z (RetroPad L3, R3 unmapped) its turbo, so none */
	{ "PCE",  "mednafen_supergrafx", "a:b,b:a,x:b~3,y:a~3,l2:none,c:none,z:none" },
	{ "PCECD", "mednafen_supergrafx", "a:b,b:a,x:b~3,y:a~3,l2:none,c:none,z:none" },
	/* Neo Geo Pocket as labelled: A, B */
	{ "NGP",  "mednafen_ngp",      "a:b,b:a,x:b~3,y:a~3" },
	{ "NGPC", "mednafen_ngp",      "a:b,b:a,x:b~3,y:a~3" },
	/* PlayStation: Cross and Circle along the bottom, Square and Triangle
	 * above; C and Z (L3, R3) unused on its digital pad */
	{ "PS",   "pcsx_rearmed",      "a:b,b:a,x:y,y:x,c:none,z:none" },
	/* Arcade: its button columns, by position */
	{ "ARC",  "fbneo",             "a:b,b:a,c:r1,x:y,y:x,z:l1" },
};

/* The in-game Options (Bap, 2026-11-07): a few of each core's options, keys and values
 * from each core's libretro_core_options.h at the commit shipped. */
#define V(v, l) { v, l, NULL }
static const plat_opt_value ov_mgba_cc[]     = { V("OFF", "Off"), V("GBA", "On") };
static const plat_opt_value ov_mgba_blend[]  = { V("OFF", "Off"), V("mix", "Simple"), V("mix_smart", "Smart"),
                                                 V("lcd_ghosting", "LCD Ghosting"),
                                                 V("lcd_ghosting_fast", "LCD Ghosting (Fast)") };
static const plat_opt_value ov_nst_pal[]     = { V("royaltea", "Royaltea"), V("cxa2025as", "CXA2025AS (US)"),
                                                 V("cxa2025as_jp", "CXA2025AS (JP)"),
                                                 V("digital-prime-fbx", "Digital Prime") };
static const plat_opt_value ov_nst_ntsc[]    = { V("disabled", "Off"), V("composite", "Composite"),
                                                 V("svideo", "S-Video"), V("rgb", "RGB"),
                                                 V("monochrome", "Monochrome") };
static const plat_opt_value ov_gb_cc[]       = { V("GBC only", "On"), V("disabled", "Off") };
static const plat_opt_value ov_gb_blend[]    = { V("disabled", "Off"), V("mix", "Simple"),
                                                 V("lcd_ghosting", "LCD Ghosting"),
                                                 V("lcd_ghosting_fast", "LCD Ghosting (Fast)") };
/* The Game Boy's Palette (Bap, 2026-11-07): Gambatte's colorization, and with
 * "internal" one of its own palettes, by its Internal Palette option, which for a
 * pack's palette names the pack and that pack's option the palette. One row under
 * a key of the launcher's own, each value setting the two or three it needs. */
#define GB_COLOR(c) "gambatte_gb_colorization=" c
#define GB_OWN(p)   GB_COLOR("internal") ";gambatte_gb_internal_palette=" p
#define GB_PACK(p, k, v) GB_OWN(p) ";gambatte_gb_palette_" k "=" v
static const plat_opt_value ov_gb_color[]    = {
	{ "off",     "Off",         GB_COLOR("disabled") },
	{ "auto",    "Auto",        GB_COLOR("auto") },
	{ "gbc",     "GBC",         GB_COLOR("GBC") },
	{ "sgb",     "SGB",         GB_COLOR("SGB") },
	{ "dmg",     "DMG",         GB_OWN("GB - DMG") },
	{ "pocket",  "Pocket",      GB_OWN("GB - Pocket") },
	{ "light",   "Light",       GB_OWN("GB - Light") },
	{ "ogre",    "Swampy Ogre", GB_PACK("TWB64 - Pack 2", "twb64_2", "TWB64 168 - Swampy Ogre Green") },
	{ "gold",    "DMG-GOLD",    GB_PACK("TWB64 - Pack 3", "twb64_3", "TWB64 201 - DMG-GOLD") },
	{ "bgb",     "BGB",         GB_PACK("PixelShift - Pack 1", "pixelshift_1", "PixelShift 03 - BGB 0.3 Emulator") },
};
#undef GB_PACK
#undef GB_OWN
#undef GB_COLOR
static const plat_opt_value ov_snes_ntsc[]   = { V("disabled", "Off"), V("composite", "Composite"),
                                                 V("s-video", "S-Video"), V("rgb", "RGB"), V("rf", "RF"),
                                                 V("monochrome", "Monochrome") };
static const plat_opt_value ov_gpgx_ntsc[]   = { V("disabled", "Off"), V("composite", "Composite"),
                                                 V("svideo", "S-Video"), V("rgb", "RGB"),
                                                 V("monochrome", "Monochrome") };
/* Crops (Bap, 2026-11-07), from the same files: Snes9x's Crop Overscan (default ~8
 * pixels top and bottom; 12 and 16 left out), Genesis Plus GX's Hide Master System
 * Side Borders (the blank column many games leave on the left), and Nestopia's four
 * Mask Overscan options (0-15 each; default 8 top and bottom, 0 at the sides) as one
 * row of three, kept under a key of the launcher's own */
static const plat_opt_value ov_snes_crop[]   = { V("disabled", "Off"), V("enabled", "8 px"),
                                                 V("auto", "Auto") };
static const plat_opt_value ov_sms_border[]  = { V("disabled", "Off"), V("left border", "Left"),
                                                 V("left & right borders", "Left & Right") };
#define NST_CROP(t, s) "nestopia_overscan_v_top=" t ";nestopia_overscan_v_bottom=" t \
                       ";nestopia_overscan_h_left=" s ";nestopia_overscan_h_right=" s
static const plat_opt_value ov_nst_crop[]    = { { "off", "Off", NST_CROP("0", "0") },
                                                 { "tb", "Top & Bottom", NST_CROP("8", "0") },
                                                 { "all", "All Sides", NST_CROP("8", "8") } };
#undef NST_CROP
#undef V
#define N(a) (int)(sizeof a / sizeof a[0])
static const plat_opt opts_mgba[] = {
	{ "mgba_color_correction", "Color Correction", "OFF", N(ov_mgba_cc), ov_mgba_cc },
	{ "mgba_interframe_blending", "Interframe Blending", "OFF", N(ov_mgba_blend), ov_mgba_blend },
};
static const plat_opt opts_nestopia[] = {
	{ "nestopia_palette", "Palette", "royaltea", N(ov_nst_pal), ov_nst_pal },
	{ "nestopia_blargg_ntsc_filter", "Video Signal", "composite", N(ov_nst_ntsc), ov_nst_ntsc },
	{ "rikugame_nestopia_crop", "Crop Overscan", "tb", N(ov_nst_crop), ov_nst_crop },
};
static const plat_opt opts_gb[] = {
	{ "rikugame_gb_palette", "Palette", "off", N(ov_gb_color), ov_gb_color },
	{ "gambatte_gbc_color_correction", "GBC Color Correction", "GBC only", N(ov_gb_cc), ov_gb_cc },
	{ "gambatte_mix_frames", "Interframe Blending", "disabled", N(ov_gb_blend), ov_gb_blend },
};
/* RikuGame: diatom's own NTSC look, for PicoDrive and Beetle SuperGrafx, which
 * have none (diatom's src/rikugame_ntsc.h): blargg's signals by name */
static const plat_opt_value ov_rg_ntsc[]   = { { "disabled", "Off", NULL },
                                                 { "composite", "Composite", NULL },
                                                 { "svideo", "S-Video", NULL }, { "rgb", "RGB", NULL },
                                                 { "monochrome", "Monochrome", NULL } };
static const plat_opt opts_rg_ntsc[] = {
	{ "rikugame_ntsc", "Video Signal", "disabled", N(ov_rg_ntsc), ov_rg_ntsc },
};
static const plat_opt opts_snes9x[] = {
	{ "snes9x_blargg", "Video Signal", "disabled", N(ov_snes_ntsc), ov_snes_ntsc },
	{ "snes9x_overscan", "Crop Overscan", "enabled", N(ov_snes_crop), ov_snes_crop },
};
static const plat_opt opts_gpgx[] = {
	{ "genesis_plus_gx_blargg_ntsc_filter", "Video Signal", "disabled", N(ov_gpgx_ntsc), ov_gpgx_ntsc },
	/* The Master System's only: last, so the others take the first one */
	{ "genesis_plus_gx_left_border", "Hide Side Borders", "disabled", N(ov_sms_border), ov_sms_border },
};

/* RikuGame: the 4-Player Adapter (Bap, 2026-11-08), on the Controllers page and the
 * system menu's Controllers: each core's own, from its source at the commit shipped.
 * Nestopia and PCSX ReARMed have it as an option, Beetle SuperGrafx's on by default;
 * Snes9x and Genesis Plus GX as a device on a port, sent as `rikugame_port<N>` with
 * the core's libretro device id (diatom's src/rikugame_ports.h): Snes9x's Multitap,
 * (1 << 8) | JOYPAD on port 1, players 2 to 5 on ports 1 to 4; Genesis Plus GX's
 * 3-button Team Player, RETRO_DEVICE_SUBCLASS(JOYPAD, 5), on port 0, players 1 to 4
 * on ports 0 to 3, and EA 4-Way Play, SUBCLASS(JOYPAD, 3), on both. Not the 32X: no
 * game of its 40 plays four (Bap). */
#define V(v, l) { v, l, NULL }
static const plat_opt_value pv_nes[]  = { V("auto", "Auto"), V("ntsc", "Four Score"),
                                          V("famicom", "Famicom") };
/* Auto: the adapter a listed game uses (res/multitap, plat_game_starting),
 * else none. What Auto sets is the running game's, so stepping onto it in a
 * game gives that game's adapter (a fixed "none" turned it off) */
static char mt_more_snes[48] = "rikugame_port1=1";
static char mt_more_md[48]   = "rikugame_port0=1;rikugame_port1=1";

/* The game starting is listed with this adapter ("on", "team", "ea"), or
 * not (""): what Auto sets, for the SNES's and the Mega Drive's */
void rg_core_adapter_auto(const char *adapter)
{
	snprintf(mt_more_snes, sizeof mt_more_snes, "rikugame_port1=1");
	snprintf(mt_more_md, sizeof mt_more_md, "rikugame_port0=1;rikugame_port1=1");
	if (!strcmp(adapter, "on"))
		snprintf(mt_more_snes, sizeof mt_more_snes, "rikugame_port1=257");
	else if (!strcmp(adapter, "team"))
		snprintf(mt_more_md, sizeof mt_more_md, "rikugame_port0=1537;rikugame_port1=1");
	else if (!strcmp(adapter, "ea"))
		snprintf(mt_more_md, sizeof mt_more_md, "rikugame_port0=1025;rikugame_port1=1025");
}
static const plat_opt_value pv_snes[] = { { "auto", "Auto",    mt_more_snes },
                                          { "off", "Off",      "rikugame_port1=1" },
                                          { "on",  "Multitap", "rikugame_port1=257" } };
static const plat_opt_value pv_md[]   = {
	{ "auto", "Auto",          mt_more_md },
	{ "off",  "Off",           "rikugame_port0=1;rikugame_port1=1" },
	{ "team", "Team Player",   "rikugame_port0=1537;rikugame_port1=1" },
	{ "ea",   "EA 4-Way Play", "rikugame_port0=1025;rikugame_port1=1025" },
};
static const plat_opt_value pv_pce[]  = { V("enabled", "On"), V("disabled", "Off") };
static const plat_opt_value pv_ps[]   = { V("disabled", "Off"), V("port 1", "On") };
#undef V
static const plat_opt pads_nes[]  = { { "nestopia_select_adapter", "4-Player Adapter", "auto", N(pv_nes), pv_nes } };
static const plat_opt pads_snes[] = { { "rikugame_snes_tap", "4-Player Adapter", "auto", N(pv_snes), pv_snes } };
static const plat_opt pads_md[]   = { { "rikugame_md_tap", "4-Player Adapter", "auto", N(pv_md), pv_md } };
/* The Sega CD has no list (Bap, 2026-11-10): no Auto */
static const plat_opt pads_scd[]  = { { "rikugame_md_tap", "4-Player Adapter", "off", N(pv_md) - 1, pv_md + 1 } };
static const plat_opt pads_pce[]  = { { "sgx_multitap", "4-Player Adapter", "enabled", N(pv_pce), pv_pce } };
static const plat_opt pads_ps[]   = { { "pcsx_rearmed_multitap", "4-Player Adapter", "disabled", N(pv_ps), pv_ps } };

const plat_opt *rg_core_adapters(const char *tag, const char *core, int *count)
{
	*count = 1;
	if (!strcmp(core, "nestopia"))                         return pads_nes;
	if (!strcmp(core, "snes9x"))                           return pads_snes;
	if (!strcmp(core, "genesis_plus_gx") &&
	    !strcmp(tag, "MD"))                                 return pads_md;
	if (!strcmp(core, "genesis_plus_gx") && !strcmp(tag, "SCD")) return pads_scd;
	if (!strcmp(core, "mednafen_supergrafx"))              return pads_pce;
	if (!strcmp(core, "pcsx_rearmed"))                     return pads_ps;
	*count = 0;
	return NULL;
}

const plat_opt *rg_core_options(const char *tag, const char *core, int *count)
{
	*count = 0;
	if (!strcmp(core, "mgba") && !strcmp(tag, "GBA"))    { *count = N(opts_mgba);     return opts_mgba; }
	if (!strcmp(core, "nestopia"))                       { *count = N(opts_nestopia); return opts_nestopia; }
	/* GB Colorization only means something on a Game Boy's shelf */
	if (!strcmp(core, "gambatte") && !strcmp(tag, "GB")) { *count = N(opts_gb);       return opts_gb; }
	if (!strcmp(core, "gambatte"))                       { *count = N(opts_gb) - 1;   return opts_gb + 1; }
	if (!strcmp(core, "snes9x"))                         { *count = N(opts_snes9x);   return opts_snes9x; }
	/* RikuGame: diatom's NTSC look (32X, PC Engine) */
	if (!strcmp(core, "picodrive") || !strcmp(core, "mednafen_supergrafx")) {
		*count = N(opts_rg_ntsc);
		return opts_rg_ntsc;
	}
	/* Not the Game Gear: a handheld's LCD had no NTSC */
	if (!strcmp(core, "genesis_plus_gx") && !strcmp(tag, "SMS")) { *count = N(opts_gpgx); return opts_gpgx; }
	if (!strcmp(core, "genesis_plus_gx") && strcmp(tag, "GG")) { *count = N(opts_gpgx) - 1; return opts_gpgx; }
	return NULL;
}

/* Display settings kept per output (src/rikugame_output.h). On HDMI,
 * Scaling, Shader and the Display screen's core options have values of their
 * own, under "hdmi.<key>"; the panel's stay as they were. These are the
 * Display screen's options. */
static const struct { const plat_opt *o; int n; } out_tables[] = {
	{ opts_mgba, N(opts_mgba) }, { opts_nestopia, N(opts_nestopia) }, { opts_gb, N(opts_gb) },
	{ opts_snes9x, N(opts_snes9x) }, { opts_gpgx, N(opts_gpgx) },
	{ opts_rg_ntsc, N(opts_rg_ntsc) },
};

/* An option of the Display screen, or one a value there sets with it */
bool rg_core_output_option(const char *name)
{
	size_t ln = strlen(name);
	int t, i, k;

	for (t = 0; t < (int)N(out_tables); t++)
		for (i = 0; i < out_tables[t].n; i++) {
			const plat_opt *o = &out_tables[t].o[i];

			if (!strcmp(o->key, name)) return true;
			for (k = 0; k < o->nvalues; k++) {
				const char *m = o->values[k].more;

				while (m && *m) {
					if (!strncmp(m, name, ln) && m[ln] == '=') return true;
					m = strchr(m, ';');
					if (m) m++;
				}
			}
		}
	return false;
}

/* What HDMI starts from (Bap, 2026-11-09): no overlay; consoles and arcade
 * at Aspect with Scanlines, handhelds at Integer with LCD Grid; and these
 * core options. Values as in the option tables above. */
static const char *const out_handheld[] = { "GB", "GBC", "GBA", "GG", "NGP", "NGPC" };
static const rg_core_preset out_presets[] = {
	{ "NES", "nestopia_palette", "royaltea" },
	{ "NES", "nestopia_blargg_ntsc_filter", "composite" },
	{ "NES", "rikugame_nestopia_crop", "tb" },
	{ "FDS", "nestopia_palette", "royaltea" },
	{ "FDS", "nestopia_blargg_ntsc_filter", "composite" },
	{ "FDS", "rikugame_nestopia_crop", "tb" },
	{ "SMS", "genesis_plus_gx_blargg_ntsc_filter", "composite" },
	{ "SMS", "genesis_plus_gx_left_border", "left border" },
	{ "SFC", "snes9x_blargg", "s-video" },
	{ "SFC", "snes9x_overscan", "auto" },
	{ "MD", "genesis_plus_gx_blargg_ntsc_filter", "svideo" },
	{ "32X", "rikugame_ntsc", "svideo" },
	{ "PCE", "rikugame_ntsc", "composite" },
	{ "PCECD", "rikugame_ntsc", "composite" },
	{ "SCD", "genesis_plus_gx_blargg_ntsc_filter", "svideo" },
	{ "GB", "rikugame_gb_palette", "bgb" },
	{ "GB", "gambatte_gbc_color_correction", "disabled" },
	{ "GB", "gambatte_mix_frames", "disabled" },
	{ "GBC", "gambatte_gbc_color_correction", "GBC only" },
	{ "GBC", "gambatte_mix_frames", "disabled" },
	{ "GBA", "mgba_color_correction", "OFF" },
	{ "GBA", "mgba_interframe_blending", "OFF" },
};

bool rg_core_handheld(const char *tag)
{
	int i;

	for (i = 0; i < (int)N(out_handheld); i++)
		if (!strcmp(tag, out_handheld[i])) return true;
	return false;
}

int rg_core_hdmi_presets(const rg_core_preset **presets)
{
	*presets = out_presets;
	return N(out_presets);
}

/* What a value of a Display screen option sets with it ("k=v;k=v"), or NULL */
const char *rg_core_value_more(const char *key, const char *value)
{
	int t, j, k;

	for (t = 0; t < (int)N(out_tables); t++)
		for (j = 0; j < out_tables[t].n; j++)
			if (!strcmp(out_tables[t].o[j].key, key))
				for (k = 0; k < out_tables[t].o[j].nvalues; k++)
					if (!strcmp(out_tables[t].o[j].values[k].value, value))
						return out_tables[t].o[j].values[k].more;
	return NULL;
}

const char *rg_core_input_map(const char *tag, const char *core)
{
	size_t i;

	if (!tag || !core) return NULL;
	for (i = 0; i < sizeof input_maps / sizeof input_maps[0]; i++)
		if (!strcmp(input_maps[i].tag, tag) && !strcmp(input_maps[i].core, core))
			return input_maps[i].map;
	return NULL;
}
