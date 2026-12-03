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
	/* NES and its disk system: A, B -> B, A; turbo B, A. armNES's own X and
	 * Y turbo stays unused, as diatom's turbo is on X and Y. Z (L3) turns the
	 * Disk System's disk to its next side. */
	{ "NES",  "armnes",            "a:b,b:a,x:b~3,y:a~3" },
	{ "FDS",  "armnes",            "a:b,b:a,x:b~3,y:a~3" },
	/* Game Boy, Color and Advance: the same; the Advance's L and R where the
	 * ARC's are */
	{ "GB",   "armgba",            "a:b,b:a,x:b~3,y:a~3" },
	{ "GBC",  "armgba",            "a:b,b:a,x:b~3,y:a~3" },
	{ "GBA",  "armgba",            "a:b,b:a,x:b~3,y:a~3" },
	/* SNES: Y B along the bottom, X A above (A and C: B, A; X and Y: Y, X),
	 * and its L and R on C and Z as well as on the shoulders. armSNES's L3
	 * and R3 are its turbo L and R, so C and Z go to L and R. */
	{ "SFC",  "armsnes",           "a:b,b:a,x:y,y:x,c:r1,z:l1" },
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
	 * above; C and Z (L3, R3) off, as on the digital pad armPSX starts with */
	{ "PS",   "armpsx",            "a:b,b:a,x:y,y:x,c:none,z:none" },
	/* Saturn as labelled: A B C, X Y Z; L1 and R1 its L and R, as L2 and R2 */
	{ "SAT",  "yabanjin",          "a:b,b:a,c:r1,x:y,y:x,z:l1,l1:l2,r1:r2" },
	/* ST-V: Yabanjin with the cabinet's switches where the Saturn pad has its buttons */
	{ "STV",  "yabanjin_stv",      "a:b,b:a,c:r1,x:y,y:x,z:l1,l1:l2,r1:r2" },
	/* Arcade: its button columns, by position */
	{ "ARC",  "fbneo",             "a:b,b:a,c:r1,x:y,y:x,z:l1" },
};

/* The in-game Options: a few of each core's options, keys and values from
 * each core's option definitions at the commit shipped (armNES's and
 * armSNES's libretro/libretro.c, armGBA's libretro/options.c, Genesis Plus
 * GX's libretro_core_options.h). */
#define V(v, l) { v, l, NULL }
/* armNES's palettes by its own names */
static const plat_opt_value ov_arn_pal[]   = { V("armNES NTSC", "armNES NTSC"),
                                               V("Royaltea palette (PVM-2530)", "Royaltea"),
                                               V("Sony CXA2025AS US palette", "CXA2025AS (US)"),
                                               V("FBX's Digital Prime palette", "Digital Prime") };
/* armNES's crop preset expands to its two crop options */
#define ARN_CROP(t, s) "armnes_crop_vertical=" t ";armnes_crop_horizontal=" s
static const plat_opt_value ov_arn_crop[]  = { { "off", "Off", ARN_CROP("0", "0") },
                                               { "tb", "Top & Bottom", ARN_CROP("8", "0") },
                                               { "all", "All Sides", ARN_CROP("8", "8") } };
#undef ARN_CROP
/* armSNES hides the 15 lines overscan games draw below the picture, as an
 * NTSC TV did */
static const plat_opt_value ov_ars_crop[]  = { V("Shown", "Off"), V("Hidden", "On") };
static const plat_opt_value ov_arg_onoff[] = { V("disabled", "Off"), V("enabled", "On") };
/* The Game Boy's Palette: a preset of armGBA's model and screen. Auto and GBC
 * run the game on a Game Boy Color, which colours it as its boot ROM does;
 * the rest run it on a Game Boy, in Gambatte's palettes (patches/armgba). */
#define ARG_GB(screen) "armgba_gb_model=Game Boy;armgba_gb_screen=" screen
static const plat_opt_value ov_gb_color[]  = {
	{ "off",    "Off",         ARG_GB("grayscale") },
	{ "auto",   "Auto",        "armgba_gb_model=Game Boy Color" },
	{ "gbc",    "GBC",         "armgba_gb_model=Game Boy Color" },
	{ "dmg",    "DMG",         ARG_GB("gambatte dmg") },
	{ "pocket", "Pocket",      ARG_GB("gambatte pocket") },
	{ "light",  "Light",       ARG_GB("gambatte light") },
	{ "ogre",   "Swampy Ogre", ARG_GB("twb64 168") },
	{ "gold",   "DMG-GOLD",    ARG_GB("twb64 201") },
	{ "bgb",    "BGB",         ARG_GB("pixelshift 03") },
};
#undef ARG_GB
/* armGBA's LCD ghosting, which its LCD Effects switch turns on */
#define ARG_FX(on) "armgba_lcd_effects=" on
static const plat_opt_value ov_arg_blend[] = { { "disabled", "Off", ARG_FX("disabled") },
                                               { "25", "25%", ARG_FX("enabled") },
                                               { "half", "50%", ARG_FX("enabled") },
                                               { "75", "75%", ARG_FX("enabled") },
                                               { "enabled", "100%", ARG_FX("enabled") } };
#undef ARG_FX
/* armNES's own NTSC filter: the PPU's signal made from each pixel's palette
 * entry and emphasis bits, and decoded as a TV did. RGB and Monochrome come
 * with patches/armnes, after blargg's nes_ntsc setups. */
static const plat_opt_value ov_arn_ntsc[]  = { V("Off", "Off"), V("Composite", "Composite"),
                                               V("S-Video", "S-Video"), V("RGB", "RGB"),
                                               V("Monochrome", "Monochrome") };
static const plat_opt_value ov_sms_border[] = { V("disabled", "Off"), V("left border", "Left"),
                                                V("left & right borders", "Left & Right") };
/* Diatom's NTSC look (diatom's src/rikugame_ntsc.h), the Video Signal of
 * every console shelf but the NES's: blargg's signals by name. The cores'
 * own filters are held off (rg_core_held). */
static const plat_opt_value ov_rg_ntsc[]   = { V("disabled", "Off"), V("composite", "Composite"),
                                               V("svideo", "S-Video"), V("rgb", "RGB"),
                                               V("monochrome", "Monochrome") };
/* The Saturn's 480-line interlaced screens: Weave shows both fields, combed
 * in motion; Bob the field just drawn */
static const plat_opt_value ov_sat_deint[] = { V("weave", "Weave"), V("bob", "Bob") };
#undef V
#define N(a) (int)(sizeof a / sizeof a[0])
#define RG_NTSC { "rikugame_ntsc", "Video Signal", "disabled", N(ov_rg_ntsc), ov_rg_ntsc }
/* armNES's palette is Royaltea and its picture 8:7 by src/db.c's rows; the
 * crop stays the core's own, 8 lines top and bottom. Its Video Signal is its
 * own filter, which needs the palette entries only the core has; the
 * palette is set aside while the filter draws. */
static const plat_opt opts_armnes[] = {
	{ "armnes_palette", "Palette", "Royaltea palette (PVM-2530)", N(ov_arn_pal), ov_arn_pal },
	{ "armnes_filter", "Video Signal", "Off", N(ov_arn_ntsc), ov_arn_ntsc },
	{ "rikugame_armnes_crop", "Crop Overscan", "tb", N(ov_arn_crop), ov_arn_crop },
};
static const plat_opt opts_armsnes[] = {
	RG_NTSC,
	{ "armsnes_overscan", "Crop Overscan", "Hidden", N(ov_ars_crop), ov_ars_crop },
};
/* armGBA: the Game Boy's Palette (BGB by src/db.c's rows), the Color's
 * colour correction (on by them, for the Game Boy too) and the Advance's,
 * and LCD ghosting as the Interframe Blending */
#define ARG_BLEND { "armgba_lcd_ghosting", "Interframe Blending", "disabled", N(ov_arg_blend), ov_arg_blend }
static const plat_opt opts_armgba_gb[] = {
	{ "rikugame_gb_palette", "Palette", "bgb", N(ov_gb_color), ov_gb_color },
	{ "armgba_gb_color_correction", "GBC Color Correction", "enabled", N(ov_arg_onoff), ov_arg_onoff },
	ARG_BLEND,
};
static const plat_opt opts_armgba_gbc[] = {
	{ "armgba_gb_color_correction", "GBC Color Correction", "enabled", N(ov_arg_onoff), ov_arg_onoff },
	ARG_BLEND,
};
static const plat_opt opts_armgba[] = {
	{ "armgba_color_correction", "Color Correction", "disabled", N(ov_arg_onoff), ov_arg_onoff },
	ARG_BLEND,
};
#undef ARG_BLEND
static const plat_opt opts_rg_ntsc[] = { RG_NTSC };
static const plat_opt opts_sat[] = {
	RG_NTSC,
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
static const plat_opt opts_gpgx[] = {
	RG_NTSC,
	/* The Master System's only: last, so the others take the first one */
	{ "genesis_plus_gx_left_border", "Hide Side Borders", "disabled", N(ov_sms_border), ov_sms_border },
};
#undef RG_NTSC

/* The cores' own NTSC filters, held off on every output so that diatom's is
 * the only one: sent after every stored option (plat_output_coreopts) */
static const rg_core_preset held[] = {
	{ "SFC", "armsnes_filter", "Off" },
	{ "MD",  "genesis_plus_gx_blargg_ntsc_filter", "disabled" },
	{ "SCD", "genesis_plus_gx_blargg_ntsc_filter", "disabled" },
	{ "SMS", "genesis_plus_gx_blargg_ntsc_filter", "disabled" },
	{ "GG",  "genesis_plus_gx_blargg_ntsc_filter", "disabled" },
};

int rg_core_held(const rg_core_preset **presets)
{
	*presets = held;
	return N(held);
}

/* A Video Signal saved under the key of a core that is gone or held off, as
 * the option that now draws it: Nestopia's under armNES's own filter, the
 * rest under diatom's look. NULL for any other key, and for a signal the new
 * option doesn't have (Snes9x's RF). */
const char *rg_core_ntsc_from(const char *key, const char *value, const char **to)
{
	static const char *const look[] = { "snes9x_blargg", "genesis_plus_gx_blargg_ntsc_filter",
	                                    "armsnes_filter" };
	static const char *const to_look[][2] = {
		{ "disabled", "disabled" }, { "Off", "disabled" },
		{ "composite", "composite" }, { "Composite", "composite" },
		{ "svideo", "svideo" }, { "s-video", "svideo" }, { "S-Video", "svideo" },
		{ "rgb", "rgb" }, { "monochrome", "monochrome" },
	};
	static const char *const to_armnes[][2] = {
		{ "disabled", "Off" }, { "composite", "Composite" }, { "svideo", "S-Video" },
		{ "rgb", "RGB" }, { "monochrome", "Monochrome" },
	};
	size_t i;

	if (!key || !value) return NULL;
	if (!strcmp(key, "nestopia_blargg_ntsc_filter")) {
		*to = "armnes_filter";
		for (i = 0; i < sizeof to_armnes / sizeof to_armnes[0]; i++)
			if (!strcmp(value, to_armnes[i][0])) return to_armnes[i][1];
		return NULL;
	}
	for (i = 0; i < sizeof look / sizeof look[0]; i++)
		if (!strcmp(key, look[i])) break;
	if (i == sizeof look / sizeof look[0]) return NULL;
	*to = "rikugame_ntsc";
	for (i = 0; i < sizeof to_look / sizeof to_look[0]; i++)
		if (!strcmp(value, to_look[i][0])) return to_look[i][1];
	return NULL;
}

/* Adapter presets use core options or rikugame_port<N> device IDs,
 * depending on the core. Device values must match the pinned core
 * definitions; see diatom/src/rikugame_ports.h. No 32X: none of its games
 * plays four. */
#define V(v, l) { v, l, NULL }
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
/* armNES's 4 Players: Auto follows an NES 2.0 header. armPSX's Multitap on
 * port 1. */
static const plat_opt_value pv_armnes[] = { V("Auto", "Auto"), V("Off", "Off"), V("Four Score", "Four Score"),
                                            V("Famicom adapter", "Famicom") };
static const plat_opt_value pv_armpsx[] = { V("Off", "Off"), V("Port 1", "On") };
/* The Saturn's 6Player on port 1: Yabanjin's Auto plugs it in for a disc whose
 * boot header lists it */
static const plat_opt_value pv_sat[]  = { V("auto", "Auto"), V("disabled", "Off"), V("enabled", "6Player") };
#undef V
static const plat_opt pads_snes[] = { { "rikugame_snes_tap", "4-Player Adapter", "auto", N(pv_snes), pv_snes } };
static const plat_opt pads_md[]   = { { "rikugame_md_tap", "4-Player Adapter", "auto", N(pv_md), pv_md } };
/* No Auto for the Sega CD: res/multitap has no list for it */
static const plat_opt pads_scd[]  = { { "rikugame_md_tap", "4-Player Adapter", "off", N(pv_md) - 1, pv_md + 1 } };
static const plat_opt pads_pce[]  = { { "sgx_multitap", "4-Player Adapter", "enabled", N(pv_pce), pv_pce },
                                      { "rikugame_pce_pad", "6-Button Pad", "auto", N(pv_pce_pad), pv_pce_pad } };
static const plat_opt pads_armnes[] = { { "armnes_four_players", "4-Player Adapter", "Auto", N(pv_armnes), pv_armnes } };
static const plat_opt pads_armpsx[] = { { "armpsx_multitap", "4-Player Adapter", "Off", N(pv_armpsx), pv_armpsx } };
static const plat_opt pads_sat[]  = { { "yabanjin_multitap_port1", "4-Player Adapter", "auto", N(pv_sat), pv_sat } };

const plat_opt *rg_core_adapters(const char *tag, const char *core, int *count)
{
	*count = 1;
	/* armSNES's Super Multitap is a port device (DEV_SNES_MULTITAP) */
	if (!strcmp(core, "armsnes"))                          return pads_snes;
	if (!strcmp(core, "armnes"))                           return pads_armnes;
	if (!strcmp(core, "armpsx"))                           return pads_armpsx;
	if (!strcmp(core, "genesis_plus_gx") &&
	    !strcmp(tag, "MD"))                                 return pads_md;
	if (!strcmp(core, "genesis_plus_gx") && !strcmp(tag, "SCD")) return pads_scd;
	if (!strcmp(core, "mednafen_supergrafx"))              { *count = N(pads_pce); return pads_pce; }
	if (!strcmp(core, "yabanjin"))                         return pads_sat;
	*count = 0;
	return NULL;
}

const plat_opt *rg_core_options(const char *tag, const char *core, int *count)
{
	*count = 0;
	if (!strcmp(core, "armnes"))                         { *count = N(opts_armnes);   return opts_armnes; }
	if (!strcmp(core, "armsnes"))                        { *count = N(opts_armsnes);  return opts_armsnes; }
	if (!strcmp(core, "armgba") && !strcmp(tag, "GB"))   { *count = N(opts_armgba_gb);  return opts_armgba_gb; }
	if (!strcmp(core, "armgba") && !strcmp(tag, "GBC"))  { *count = N(opts_armgba_gbc); return opts_armgba_gbc; }
	if (!strcmp(core, "armgba") && !strcmp(tag, "GBA"))  { *count = N(opts_armgba);   return opts_armgba; }
	if (!strcmp(core, "yabanjin"))                       { *count = N(opts_sat);      return opts_sat; }
	/* Diatom's NTSC look alone (32X, PC Engine, PlayStation) */
	if (!strcmp(core, "picodrive") || !strcmp(core, "mednafen_supergrafx") ||
	    !strcmp(core, "armpsx")) {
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
	{ opts_armnes, N(opts_armnes) }, { opts_armsnes, N(opts_armsnes) },
	{ opts_armgba_gb, N(opts_armgba_gb) }, { opts_armgba_gbc, N(opts_armgba_gbc) },
	{ opts_armgba, N(opts_armgba) }, { opts_gpgx, N(opts_gpgx) },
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
	{ "NES", "armnes_palette", "Royaltea palette (PVM-2530)" },
	{ "NES", "armnes_filter", "Composite" },
	{ "NES", "rikugame_armnes_crop", "tb" },
	{ "FDS", "armnes_palette", "Royaltea palette (PVM-2530)" },
	{ "FDS", "armnes_filter", "Composite" },
	{ "FDS", "rikugame_armnes_crop", "tb" },
	{ "SMS", "rikugame_ntsc", "composite" },
	{ "SMS", "genesis_plus_gx_left_border", "left border" },
	{ "SFC", "rikugame_ntsc", "svideo" },
	{ "MD", "rikugame_ntsc", "svideo" },
	{ "32X", "rikugame_ntsc", "svideo" },
	{ "PCE", "rikugame_ntsc", "composite" },
	{ "PCECD", "rikugame_ntsc", "composite" },
	{ "PS", "rikugame_ntsc", "svideo" },
	{ "SCD", "rikugame_ntsc", "svideo" },
	{ "GB", "rikugame_gb_palette", "bgb" },
	{ "GB", "armgba_gb_color_correction", "disabled" },
	{ "GB", "armgba_lcd_ghosting", "disabled" },
	{ "GBC", "armgba_gb_color_correction", "enabled" },
	{ "GBC", "armgba_lcd_ghosting", "disabled" },
	{ "GBA", "armgba_color_correction", "disabled" },
	{ "GBA", "armgba_lcd_ghosting", "disabled" },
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
 * armNES (with the side in the drive: the Famicom Disk System's card),
 * Genesis Plus GX (its Mega-CD LED for data reads only) and armPSX; and
 * Yabanjin by its own. */
static const struct { const char *tag, *core; int kind; } disc_marks[] = {
	{ "PCE",   "mednafen_supergrafx", 1 },
	{ "PCECD", "mednafen_supergrafx", 1 },
	{ "FDS",   "armnes",              2 },
	{ "PS",    "armpsx",              1 },
	{ "SCD",   "genesis_plus_gx",     1 },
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
