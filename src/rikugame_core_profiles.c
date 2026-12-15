/* See rikugame_core_profiles.h. Kept apart from arcs.c's hardware
 * so tools/profiles-check.c can hold the tables to systems.cfg. */
#include <stdio.h>
#include <string.h>

#include "rikugame_core_profiles.h"

/* Maps are per system and core: ARC source buttons map to RetroPad targets,
 * including turbo. A device-db map.<TAG>.<core> override wins; a supplied map
 * replaces turbo.<TAG>. Each map comes from its pinned core's source (listed
 * in DECISIONS.md). */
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
	 * above; R1 and L1 on C and Z as well as on the shoulders */
	{ "PS",   "pcsx_rearmed",      "a:b,b:a,x:y,y:x,c:r1,z:l1" },
	/* Saturn as labelled: A B C, X Y Z; L1 and R1 its L and R, as L2 and R2 */
	{ "SAT",  "yabanjin",          "a:b,b:a,c:r1,x:y,y:x,z:l1,l1:l2,r1:r2" },
	/* ST-V: Yabanjin with the cabinet's switches where the Saturn pad has its buttons */
	{ "STV",  "yabanjin_stv",      "a:b,b:a,c:r1,x:y,y:x,z:l1,l1:l2,r1:r2" },
	/* Arcade: its button columns, by position */
	{ "ARC",  "fbneo",             "a:b,b:a,c:r1,x:y,y:x,z:l1" },
};

/* The in-game Options: a few of each core's options, keys and values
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
/* A palette preset expands into Gambatte colorization, internal-palette and
 * optional palette-pack settings; persist the preset under a launcher-only
 * key. Super-Bit-Shader's palettes are diatom's (rikugame_palette, its
 * src/rikugame_lcd.h), on Gambatte's greys; every other preset turns them
 * off. */
#define GB_COLOR(c) "gambatte_gb_colorization=" c ";rikugame_palette=off"
#define GB_SBS(p)   "gambatte_gb_colorization=disabled;rikugame_palette=" p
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
	{ "frost",   "Frost",       GB_SBS("frost") },
	{ "jade",    "Jade",        GB_SBS("jade") },
	{ "sunset",  "Sunset",      GB_SBS("sunset") },
	{ "avocado", "Avocado",     GB_SBS("avocado") },
};
#undef GB_SBS
#undef GB_PACK
#undef GB_OWN
#undef GB_COLOR
static const plat_opt_value ov_snes_ntsc[]   = { V("disabled", "Off"), V("composite", "Composite"),
                                                 V("s-video", "S-Video"), V("rgb", "RGB"), V("rf", "RF"),
                                                 V("monochrome", "Monochrome") };
static const plat_opt_value ov_gpgx_ntsc[]   = { V("disabled", "Off"), V("composite", "Composite"),
                                                 V("svideo", "S-Video"), V("rgb", "RGB"),
                                                 V("monochrome", "Monochrome") };
/* Selected core crop options. Nestopia's preset expands to four edge-mask
 * settings; the shipped core defaults stay. */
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
/* Diatom's own NTSC look, for PicoDrive, Beetle SuperGrafx, PCSX ReARMed and
 * Yabanjin, which have none (diatom's src/rikugame_ntsc.h): blargg's
 * signals by name */
static const plat_opt_value ov_rg_ntsc[]   = { { "disabled", "Off", NULL },
                                                 { "composite", "Composite", NULL },
                                                 { "svideo", "S-Video", NULL }, { "rgb", "RGB", NULL },
                                                 { "monochrome", "Monochrome", NULL } };
static const plat_opt opts_rg_ntsc[] = {
	{ "rikugame_ntsc", "Video Signal", "disabled", N(ov_rg_ntsc), ov_rg_ntsc },
};
/* The Saturn: the NTSC look and Yabanjin's deinterlacing of its 480-line
   interlaced screens (Weave: both fields, combed in motion; Bob: the field
   just drawn) */
static const plat_opt_value ov_sat_deint[] = { { "weave", "Weave", NULL }, { "bob", "Bob", NULL } };
static const plat_opt opts_sat[] = {
	{ "rikugame_ntsc", "Video Signal", "disabled", N(ov_rg_ntsc), ov_rg_ntsc },
	{ "yabanjin_deinterlace", "Deinterlacing", "weave", N(ov_sat_deint), ov_sat_deint },
};
/* The Neo Geo Pocket's grey games in Super-Bit-Shader's palettes, the Neo
 * Geo Pocket Color and the Game Gear with their LCDs' colours (Pokefan531's,
 * with SBS's settings): diatom's, src/rikugame_lcd.h */
static const plat_opt_value ov_rg_palette[] = { { "off", "Off", NULL }, { "frost", "Frost", NULL },
                                                { "jade", "Jade", NULL }, { "sunset", "Sunset", NULL } };
static const plat_opt_value ov_rg_cc[]      = { { "off", "Off", NULL }, { "on", "On", NULL } };
static const plat_opt opts_ngp[] = {
	{ "rikugame_palette", "Palette", "off", N(ov_rg_palette), ov_rg_palette },
};
static const plat_opt opts_lcd_cc[] = {
	{ "rikugame_color_correction", "Color Correction", "off", N(ov_rg_cc), ov_rg_cc },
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

/* Adapter presets use core options or rikugame_port<N> device IDs,
 * depending on the core. Device values must match the pinned core
 * definitions; see diatom/src/rikugame_ports.h. No 32X: none of its games
 * plays four. */
#define V(v, l) { v, l, NULL }
static const plat_opt_value pv_nes[]  = { V("auto", "Auto"), V("ntsc", "Four Score"),
                                          V("famicom", "Famicom") };
/* Auto: the adapter a listed game uses (res/multitap, plat_game_starting),
 * else none. What Auto sets is the running game's, so stepping onto it in a
 * game gives that game's adapter (a fixed "none" turned it off) */
static char mt_more_snes[48] = "rikugame_port1=" DEV_JOYPAD;
static char mt_more_md[48]   = "rikugame_port0=" DEV_JOYPAD ";rikugame_port1=" DEV_JOYPAD;

/* The game starting is listed with this adapter ("on", "team", "ea"), or
 * not (""): what Auto sets, for the SNES's and the Mega Drive's */
void rg_core_adapter_auto(const char *adapter)
{
	snprintf(mt_more_snes, sizeof mt_more_snes, "rikugame_port1=" DEV_JOYPAD);
	snprintf(mt_more_md, sizeof mt_more_md, "rikugame_port0=" DEV_JOYPAD ";rikugame_port1=" DEV_JOYPAD);
	if (!strcmp(adapter, "on"))
		snprintf(mt_more_snes, sizeof mt_more_snes, "rikugame_port1=" DEV_SNES_MULTITAP);
	else if (!strcmp(adapter, "team"))
		snprintf(mt_more_md, sizeof mt_more_md, "rikugame_port0=" DEV_MD_TEAMPLAYER ";rikugame_port1=" DEV_JOYPAD);
	else if (!strcmp(adapter, "ea"))
		snprintf(mt_more_md, sizeof mt_more_md, "rikugame_port0=" DEV_MD_EA_4WAY ";rikugame_port1=" DEV_MD_EA_4WAY);
}
static const plat_opt_value pv_snes[] = { { "auto", "Auto",    mt_more_snes },
                                          { "off", "Off",      "rikugame_port1=" DEV_JOYPAD },
                                          { "on",  "Multitap", "rikugame_port1=" DEV_SNES_MULTITAP } };
static const plat_opt_value pv_md[]   = {
	{ "auto", "Auto",          mt_more_md },
	{ "off",  "Off",           "rikugame_port0=" DEV_JOYPAD ";rikugame_port1=" DEV_JOYPAD },
	{ "team", "Team Player",   "rikugame_port0=" DEV_MD_TEAMPLAYER ";rikugame_port1=" DEV_JOYPAD },
	{ "ea",   "EA 4-Way Play", "rikugame_port0=" DEV_MD_EA_4WAY ";rikugame_port1=" DEV_MD_EA_4WAY },
};
static const plat_opt_value pv_pce[]  = { V("enabled", "On"), V("disabled", "Off") };
/* The PC Engine's 6-button pad (the Avenue Pad 6), for every player: Auto is
 * 6 buttons for a game listed in res/pad6, else 2 */
#define PAD6_ALL(v) "sgx_default_joypad_type_p1=" v ";sgx_default_joypad_type_p2=" v \
	";sgx_default_joypad_type_p3=" v ";sgx_default_joypad_type_p4=" v ";sgx_default_joypad_type_p5=" v
#define PAD6_TWO PAD6_ALL("2 Buttons")
#define PAD6_SIX PAD6_ALL("6 Buttons")
static plat_opt_value pv_pce_pad[] = { { "auto", "Auto", PAD6_TWO },
                                       { "2", "2 Buttons", PAD6_TWO },
                                       { "6", "6 Buttons", PAD6_SIX } };

void rg_core_pad6_auto(bool listed)
{
	pv_pce_pad[0].more = listed ? PAD6_SIX : PAD6_TWO;
}

const char *rg_core_pad6_options(bool six)
{
	return six ? PAD6_SIX : PAD6_TWO;
}
static const plat_opt_value pv_ps[]   = { V("disabled", "Off"), V("port 1", "On") };
/* The Saturn's 6Player on port 1: Yabanjin's Auto plugs it in for a disc whose
 * boot header lists it */
static const plat_opt_value pv_sat[]  = { V("auto", "Auto"), V("disabled", "Off"), V("enabled", "6Player") };
#undef V
static const plat_opt pads_nes[]  = { { "nestopia_select_adapter", "4-Player Adapter", "auto", N(pv_nes), pv_nes } };
static const plat_opt pads_snes[] = { { "rikugame_snes_tap", "4-Player Adapter", "auto", N(pv_snes), pv_snes } };
static const plat_opt pads_md[]   = { { "rikugame_md_tap", "4-Player Adapter", "auto", N(pv_md), pv_md } };
/* No Auto for the Sega CD: res/multitap has no list for it */
static const plat_opt pads_scd[]  = { { "rikugame_md_tap", "4-Player Adapter", "off", N(pv_md) - 1, pv_md + 1 } };
static const plat_opt pads_pce[]  = { { "sgx_multitap", "4-Player Adapter", "enabled", N(pv_pce), pv_pce },
                                      { "rikugame_pce_pad", "6-Button Pad", "auto", N(pv_pce_pad), pv_pce_pad } };
static const plat_opt pads_ps[]   = { { "pcsx_rearmed_multitap", "4-Player Adapter", "disabled", N(pv_ps), pv_ps } };
static const plat_opt pads_sat[]  = { { "yabanjin_multitap_port1", "4-Player Adapter", "auto", N(pv_sat), pv_sat } };

const plat_opt *rg_core_adapters(const char *tag, const char *core, int *count)
{
	*count = 1;
	if (!strcmp(core, "nestopia"))                         return pads_nes;
	if (!strcmp(core, "snes9x"))                           return pads_snes;
	if (!strcmp(core, "genesis_plus_gx") &&
	    !strcmp(tag, "MD"))                                 return pads_md;
	if (!strcmp(core, "genesis_plus_gx") && !strcmp(tag, "SCD")) return pads_scd;
	if (!strcmp(core, "mednafen_supergrafx"))              { *count = N(pads_pce); return pads_pce; }
	if (!strcmp(core, "pcsx_rearmed"))                     return pads_ps;
	if (!strcmp(core, "yabanjin"))                         return pads_sat;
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
	if (!strcmp(core, "yabanjin"))                       { *count = N(opts_sat);      return opts_sat; }
	/* Diatom's NTSC look (32X, PC Engine, PlayStation) */
	if (!strcmp(core, "picodrive") || !strcmp(core, "mednafen_supergrafx") ||
	    !strcmp(core, "pcsx_rearmed")) {
		*count = N(opts_rg_ntsc);
		return opts_rg_ntsc;
	}
	if (!strcmp(core, "mednafen_ngp") && !strcmp(tag, "NGP"))  { *count = N(opts_ngp);    return opts_ngp; }
	if (!strcmp(core, "mednafen_ngp") && !strcmp(tag, "NGPC")) { *count = N(opts_lcd_cc); return opts_lcd_cc; }
	if (!strcmp(core, "genesis_plus_gx") && !strcmp(tag, "GG")) { *count = N(opts_lcd_cc); return opts_lcd_cc; }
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
	{ opts_rg_ntsc, N(opts_rg_ntsc) }, { opts_sat, N(opts_sat) },
	{ opts_ngp, N(opts_ngp) }, { opts_lcd_cc, N(opts_lcd_cc) },
};

/* An option of the Display screen, or one a value there sets with it */
const char *rg_more_next(const char *m, char *key, size_t kn, char *value, size_t vn)
{
	while (m && *m) {
		const char *end = strchr(m, ';'), *eq;
		size_t len = end ? (size_t)(end - m) : strlen(m);

		eq = memchr(m, '=', len);
		if (eq) {
			snprintf(key, kn, "%.*s", (int)(eq - m), m);
			snprintf(value, vn, "%.*s", (int)(len - (size_t)(eq - m) - 1), eq + 1);
			return end ? end + 1 : m + len;
		}
		m = end ? end + 1 : NULL;
	}
	return NULL;
}

bool rg_core_output_option(const char *name)
{
	int t, i, k;

	for (t = 0; t < (int)N(out_tables); t++)
		for (i = 0; i < out_tables[t].n; i++) {
			const plat_opt *o = &out_tables[t].o[i];

			if (!strcmp(o->key, name)) return true;
			for (k = 0; k < o->nvalues; k++) {
				const char *m = o->values[k].more;
				char key[64], value[96];

				while ((m = rg_more_next(m, key, sizeof key, value, sizeof value)))
					if (!strcmp(key, name)) return true;
			}
		}
	return false;
}

/* What HDMI starts from: no overlay; consoles and arcade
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
	{ "PS", "rikugame_ntsc", "svideo" },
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

/* The Avenue Pad 6 as it is laid out: III II I along the bottom (the ARC's
 * A B C), IV V VI above (X Y Z). Beetle SuperGrafx at 9c11dcd takes I on A,
 * II on B, III on Y, IV on X, V on L, VI on R, and Mode Switch on L2 (off). */
const char *rg_core_pad6_map(void)
{
	return "a:y,b:b,c:a,x:x,y:l1,z:r1,l2:none";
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

/* The cores that report their drive light, each by our patch (patches/):
 * Beetle SuperGrafx (on the TurboGrafx-16 shelf too, which takes CD games),
 * Nestopia (with the side in the drive: the Famicom Disk System's card),
 * Genesis Plus GX (its Mega-CD LED for data reads only) and PCSX ReARMed;
 * and Yabanjin by its own. */
static const struct { const char *tag, *core; int kind; } disc_marks[] = {
	{ "PCE",   "mednafen_supergrafx", 1 },
	{ "PCECD", "mednafen_supergrafx", 1 },
	{ "FDS",   "nestopia",            2 },
	{ "SCD",   "genesis_plus_gx",     1 },
	{ "PS",    "pcsx_rearmed",        1 },
	{ "SAT",   "yabanjin",            1 },
};

int rg_core_disc_mark(const char *tag, const char *core)
{
	size_t i;

	if (!tag || !core) return 0;
	for (i = 0; i < sizeof disc_marks / sizeof disc_marks[0]; i++)
		if (!strcmp(disc_marks[i].tag, tag) && !strcmp(disc_marks[i].core, core))
			return disc_marks[i].kind;
	return 0;
}
