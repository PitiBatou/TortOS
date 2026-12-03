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
	{ "NES",  "nestopia",          "a:b,b:a,x:b~3,y:a~3" },
	{ "NES",  "armnes",            "a:b,b:a,x:b~3,y:a~3" },
	{ "FDS",  "nestopia",          "a:b,b:a,x:b~3,y:a~3" },
	{ "FDS",  "armnes",            "a:b,b:a,x:b~3,y:a~3" },
	/* Game Boy, Color and Advance: the same; the Advance's L and R where the
	 * ARC's are */
	{ "GB",   "gambatte",          "a:b,b:a,x:b~3,y:a~3" },
	{ "GB",   "armgba",            "a:b,b:a,x:b~3,y:a~3" },
	{ "GBC",  "gambatte",          "a:b,b:a,x:b~3,y:a~3" },
	{ "GBC",  "armgba",            "a:b,b:a,x:b~3,y:a~3" },
	{ "GBA",  "mgba",              "a:b,b:a,x:b~3,y:a~3" },
	{ "GBA",  "armgba",            "a:b,b:a,x:b~3,y:a~3" },
	/* SNES: Y B along the bottom, X A above (A and C: B, A; X and Y: Y, X),
	 * and its L and R on C and Z as well as on the shoulders. armSNES's L3
	 * and R3 are its turbo L and R, so C and Z go to L and R. */
	{ "SFC",  "snes9x",            "a:b,b:a,x:y,y:x,c:r1,z:l1" },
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
	{ "PS",   "pcsx_rearmed",      "a:b,b:a,x:y,y:x,c:none,z:none" },
	{ "PS",   "armpsx",            "a:b,b:a,x:y,y:x,c:none,z:none" },
	/* Saturn as labelled: A B C, X Y Z; L1 and R1 its L and R, as L2 and R2 */
	{ "SAT",  "yabanjin",          "a:b,b:a,c:r1,x:y,y:x,z:l1,l1:l2,r1:r2" },
	/* ST-V: Yabanjin with the cabinet's switches where the Saturn pad has its buttons */
	{ "STV",  "yabanjin_stv",      "a:b,b:a,c:r1,x:y,y:x,z:l1,l1:l2,r1:r2" },
	/* Arcade: its button columns, by position */
	{ "ARC",  "fbneo",             "a:b,b:a,c:r1,x:y,y:x,z:l1" },
};

/* The in-game Options. Both editions show the same rows. A look that can be
 * diatom's is, and the cores' own are held off (rg_core_held). Where only the
 * core can do it, one row's value sets each edition's core option with it, so
 * a choice holds in both: a core ignores the other's keys. Keys and values
 * are from each core's option definitions at the commit shipped. */
#define V(v, l) { v, l, NULL }
/* The NES's palettes, the same colours on both: Nestopia's and armNES's names.
 * All but Royaltea come to armNES with patches/armnes, from Nestopia. */
#define NES_PAL(n, a) "nestopia_palette=" n ";armnes_palette=" a
static const plat_opt_value ov_nes_pal[]   = {
	{ "royaltea",  "Royaltea",       NES_PAL("royaltea", "Royaltea palette (PVM-2530)") },
	{ "cxa2025as", "CXA2025AS (US)", NES_PAL("cxa2025as", "Nestopia CXA2025AS US") },
	{ "cxa2025as_jp", "CXA2025AS (JP)", NES_PAL("cxa2025as_jp", "Nestopia CXA2025AS JP") },
	{ "digital",   "Digital Prime",  NES_PAL("digital-prime-fbx", "Nestopia Digital Prime") },
};
#undef NES_PAL
/* The NES's signal is the core's: it is made from each pixel's palette entry
 * and emphasis bits, which diatom never sees */
#define NES_SIG(n, a) "nestopia_blargg_ntsc_filter=" n ";armnes_filter=" a
static const plat_opt_value ov_nes_sig[]   = {
	{ "disabled",   "Off",        NES_SIG("disabled", "Off") },
	{ "composite",  "Composite",  NES_SIG("composite", "Composite") },
	{ "svideo",     "S-Video",    NES_SIG("svideo", "S-Video") },
	{ "rgb",        "RGB",        NES_SIG("rgb", "RGB") },
	{ "monochrome", "Monochrome", NES_SIG("monochrome", "Monochrome") },
};
#undef NES_SIG
#define NES_CROP(t, s) "nestopia_overscan_v_top=" t ";nestopia_overscan_v_bottom=" t \
                       ";nestopia_overscan_h_left=" s ";nestopia_overscan_h_right=" s \
                       ";armnes_crop_vertical=" t ";armnes_crop_horizontal=" s
static const plat_opt_value ov_nes_crop[]  = { { "off", "Off", NES_CROP("0", "0") },
                                               { "tb", "Top & Bottom", NES_CROP("8", "0") },
                                               { "all", "All Sides", NES_CROP("8", "8") } };
#undef NES_CROP
/* Off shows the 239 lines of an overscan game, and the usual 224 of any other:
 * Snes9x's Auto, armSNES's Shown. Snes9x's own Off adds black lines to every
 * other game. On is 224 always. */
static const plat_opt_value ov_snes_crop[] = {
	{ "off", "Off", "snes9x_overscan=auto;armsnes_overscan=Shown" },
	{ "on",  "On",  "snes9x_overscan=enabled;armsnes_overscan=Hidden" },
};
/* The Game Boy's Palette. Auto and GBC colour the game as a Game Boy Color's
 * boot ROM does, which is the core's. The rest are diatom's (its
 * src/rikugame_lcd.h), on the core's plain grey. */
#define GB_PAL(gam, arm, rg) "gambatte_gb_colorization=" gam ";armgba_gb_model=" arm \
                             ";armgba_gb_screen=grayscale;rikugame_palette=" rg
#define GB_RG(rg) GB_PAL("disabled", "Game Boy", rg)
static const plat_opt_value ov_gb_pal[]    = {
	{ "off",     "Off",         GB_RG("off") },
	{ "auto",    "Auto",        GB_PAL("auto", "Game Boy Color", "off") },
	{ "gbc",     "GBC",         GB_PAL("GBC", "Game Boy Color", "off") },
	{ "dmg",     "DMG",         GB_RG("dmg") },
	{ "pocket",  "Pocket",      GB_RG("pocket") },
	{ "light",   "Light",       GB_RG("light") },
	{ "ogre",    "Swampy Ogre", GB_RG("ogre") },
	{ "gold",    "DMG-GOLD",    GB_RG("gold") },
	{ "bgb",     "BGB",         GB_RG("bgb") },
	{ "frost",   "Frost",       GB_RG("frost") },
	{ "jade",    "Jade",        GB_RG("jade") },
	{ "sunset",  "Sunset",      GB_RG("sunset") },
	{ "avocado", "Avocado",     GB_RG("avocado") },
};
#undef GB_RG
#undef GB_PAL
/* Diatom's handheld looks: Super-Bit-Shader's palettes for the Neo Geo
 * Pocket, the colours of each colour screen's LCD, and each picture mixed
 * with the last */
static const plat_opt_value ov_ngp_pal[]   = { V("off", "Off"), V("frost", "Frost"), V("jade", "Jade"),
                                               V("sunset", "Sunset") };
static const plat_opt_value ov_cc_on[]     = { V("off", "Off"), V("on", "On") };
static const plat_opt_value ov_cc_gbc[]    = { V("off", "Off"), V("gbc", "On") };
static const plat_opt_value ov_cc_gba[]    = { V("off", "Off"), V("gba", "On") };
static const plat_opt_value ov_blend[]     = { V("off", "Off"), V("simple", "Simple"), V("smart", "Smart"),
                                               V("ghost", "LCD Ghosting"), V("ghost_fast", "LCD Ghosting (Fast)") };
static const plat_opt_value ov_sms_border[] = { V("disabled", "Off"), V("left border", "Left"),
                                                V("left & right borders", "Left & Right") };
/* Diatom's NTSC look (diatom's src/rikugame_ntsc.h), the Video Signal of
 * every console shelf but the NES's: blargg's signals by name, and RF */
static const plat_opt_value ov_rg_ntsc[]   = { V("disabled", "Off"), V("rf", "RF"), V("composite", "Composite"),
                                               V("svideo", "S-Video"), V("rgb", "RGB"),
                                               V("monochrome", "Monochrome") };
/* The Saturn's 480-line interlaced screens: Weave shows both fields, combed
 * in motion; Bob the field just drawn */
static const plat_opt_value ov_sat_deint[] = { V("weave", "Weave"), V("bob", "Bob") };
#undef V
#define N(a) (int)(sizeof a / sizeof a[0])
#define RG_NTSC { "rikugame_ntsc", "Video Signal", "disabled", N(ov_rg_ntsc), ov_rg_ntsc }
#define RG_BLEND { "rikugame_blend", "Interframe Blending", "off", N(ov_blend), ov_blend }
static const plat_opt opts_nes[] = {
	{ "rikugame_nes_palette", "Palette", "royaltea", N(ov_nes_pal), ov_nes_pal },
	{ "rikugame_nes_signal", "Video Signal", "disabled", N(ov_nes_sig), ov_nes_sig },
	{ "rikugame_nes_crop", "Crop Overscan", "tb", N(ov_nes_crop), ov_nes_crop },
};
static const plat_opt opts_snes[] = {
	RG_NTSC,
	{ "rikugame_snes_crop", "Crop Overscan", "on", N(ov_snes_crop), ov_snes_crop },
};
static const plat_opt opts_gb[] = {
	{ "rikugame_gb_palette", "Palette", "bgb", N(ov_gb_pal), ov_gb_pal },
	{ "rikugame_color_correction", "GBC Color Correction", "gbc", N(ov_cc_gbc), ov_cc_gbc },
	RG_BLEND,
};
static const plat_opt opts_gba[] = {
	{ "rikugame_color_correction", "Color Correction", "off", N(ov_cc_gba), ov_cc_gba },
	RG_BLEND,
};
static const plat_opt opts_ngp[] = {
	{ "rikugame_palette", "Palette", "off", N(ov_ngp_pal), ov_ngp_pal },
	RG_BLEND,
};
static const plat_opt opts_lcd_cc[] = {
	{ "rikugame_color_correction", "Color Correction", "off", N(ov_cc_on), ov_cc_on },
	RG_BLEND,
};
#undef RG_BLEND
static const plat_opt opts_rg_ntsc[] = { RG_NTSC };
static const plat_opt opts_sat[] = {
	RG_NTSC,
	{ "yabanjin_deinterlace", "Deinterlacing", "weave", N(ov_sat_deint), ov_sat_deint },
};
static const plat_opt opts_gpgx[] = {
	RG_NTSC,
	/* The Master System's only: last, so the others take the first one */
	{ "genesis_plus_gx_left_border", "Hide Side Borders", "disabled", N(ov_sms_border), ov_sms_border },
};
#undef RG_NTSC

/* The cores' own looks, held off on every output so that diatom's is the only
 * one, whichever edition plays: sent after every stored option
 * (plat_output_coreopts) */
#define HELD_GB(tag) \
	{ tag, "gambatte_gbc_color_correction", "disabled" }, { tag, "gambatte_mix_frames", "disabled" }, \
	{ tag, "armgba_gb_color_correction", "disabled" }, HELD_LCD(tag)
#define HELD_LCD(tag) \
	{ tag, "armgba_lcd_effects", "disabled" }, { tag, "armgba_lcd_ghosting", "disabled" }
static const rg_core_preset held[] = {
	{ "SFC", "snes9x_blargg", "disabled" },
	{ "SFC", "armsnes_filter", "Off" },
	{ "MD",  "genesis_plus_gx_blargg_ntsc_filter", "disabled" },
	{ "SCD", "genesis_plus_gx_blargg_ntsc_filter", "disabled" },
	{ "SMS", "genesis_plus_gx_blargg_ntsc_filter", "disabled" },
	{ "GG",  "genesis_plus_gx_blargg_ntsc_filter", "disabled" },
	HELD_GB("GB"), HELD_GB("GBC"), HELD_LCD("GBA"),
	{ "GBA", "mgba_color_correction", "OFF" }, { "GBA", "mgba_interframe_blending", "OFF" },
	{ "GBA", "armgba_color_correction", "disabled" },
};
#undef HELD_GB
#undef HELD_LCD

int rg_core_held(const rg_core_preset **presets)
{
	*presets = held;
	return N(held);
}

/* A choice saved under a core's own key by an earlier release, as the row
 * that now holds it */
const char *rg_core_choice_from(const char *key, const char *value, const char **to)
{
	static const struct { const char *key, *value, *to, *now; } CHOICES[] = {
		{ "nestopia_palette", "royaltea", "rikugame_nes_palette", "royaltea" },
		{ "nestopia_palette", "cxa2025as", "rikugame_nes_palette", "cxa2025as" },
		{ "nestopia_palette", "cxa2025as_jp", "rikugame_nes_palette", "cxa2025as_jp" },
		{ "nestopia_palette", "digital-prime-fbx", "rikugame_nes_palette", "digital" },
		{ "nestopia_blargg_ntsc_filter", NULL, "rikugame_nes_signal", NULL },
		{ "rikugame_nestopia_crop", NULL, "rikugame_nes_crop", NULL },
		{ "nestopia_select_adapter", "auto", "rikugame_nes_tap", "auto" },
		{ "nestopia_select_adapter", "ntsc", "rikugame_nes_tap", "four" },
		{ "nestopia_select_adapter", "famicom", "rikugame_nes_tap", "famicom" },
		{ "pcsx_rearmed_multitap", "disabled", "rikugame_ps_tap", "off" },
		{ "pcsx_rearmed_multitap", "port 1", "rikugame_ps_tap", "on" },
		{ "snes9x_blargg", "s-video", "rikugame_ntsc", "svideo" },
		{ "snes9x_blargg", NULL, "rikugame_ntsc", NULL },
		{ "snes9x_overscan", "disabled", "rikugame_snes_crop", "off" },
		{ "snes9x_overscan", "enabled", "rikugame_snes_crop", "on" },
		{ "snes9x_overscan", "auto", "rikugame_snes_crop", "off" },
		{ "genesis_plus_gx_blargg_ntsc_filter", NULL, "rikugame_ntsc", NULL },
		{ "rikugame_gb_palette", "sgb", "rikugame_gb_palette", "auto" },
		{ "gambatte_gbc_color_correction", "GBC only", "rikugame_color_correction", "gbc" },
		{ "gambatte_gbc_color_correction", "disabled", "rikugame_color_correction", "off" },
		{ "gambatte_mix_frames", "disabled", "rikugame_blend", "off" },
		{ "gambatte_mix_frames", "mix", "rikugame_blend", "simple" },
		{ "gambatte_mix_frames", "lcd_ghosting", "rikugame_blend", "ghost" },
		{ "gambatte_mix_frames", "lcd_ghosting_fast", "rikugame_blend", "ghost_fast" },
		{ "mgba_color_correction", "GBA", "rikugame_color_correction", "gba" },
		{ "mgba_color_correction", "OFF", "rikugame_color_correction", "off" },
		{ "mgba_interframe_blending", "OFF", "rikugame_blend", "off" },
		{ "mgba_interframe_blending", "mix", "rikugame_blend", "simple" },
		{ "mgba_interframe_blending", "mix_smart", "rikugame_blend", "smart" },
		{ "mgba_interframe_blending", "lcd_ghosting", "rikugame_blend", "ghost" },
		{ "mgba_interframe_blending", "lcd_ghosting_fast", "rikugame_blend", "ghost_fast" },
	};
	size_t i;

	if (!key || !value) return NULL;
	for (i = 0; i < sizeof CHOICES / sizeof CHOICES[0]; i++)
		if (!strcmp(key, CHOICES[i].key) && (!CHOICES[i].value || !strcmp(value, CHOICES[i].value))) {
			*to = CHOICES[i].to;
			return CHOICES[i].now ? CHOICES[i].now : value;
		}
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
/* The NES's adapters both cores have. Auto is the cores': Nestopia's by its
 * database, armNES's by an NES 2.0 header. The PlayStation's Multitap is on
 * port 1. */
static const plat_opt_value pv_nes[] = {
	{ "auto",    "Auto",       "nestopia_select_adapter=auto;armnes_four_players=Auto" },
	{ "four",    "Four Score", "nestopia_select_adapter=ntsc;armnes_four_players=Four Score" },
	{ "famicom", "Famicom",    "nestopia_select_adapter=famicom;armnes_four_players=Famicom adapter" },
};
static const plat_opt_value pv_ps[]  = {
	{ "off", "Off", "pcsx_rearmed_multitap=disabled;armpsx_multitap=Off" },
	{ "on",  "On",  "pcsx_rearmed_multitap=port 1;armpsx_multitap=Port 1" },
};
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
static const plat_opt pads_nes[]  = { { "rikugame_nes_tap", "4-Player Adapter", "auto", N(pv_nes), pv_nes } };
static const plat_opt pads_ps[]   = { { "rikugame_ps_tap", "4-Player Adapter", "off", N(pv_ps), pv_ps } };
static const plat_opt pads_sat[]  = { { "yabanjin_multitap_port1", "4-Player Adapter", "auto", N(pv_sat), pv_sat } };

const plat_opt *rg_core_adapters(const char *tag, const char *core, int *count)
{
	*count = 1;
	/* Both SNES cores' Super Multitap is a port device (DEV_SNES_MULTITAP) */
	if (!strcmp(core, "snes9x") || !strcmp(core, "armsnes"))   return pads_snes;
	if (!strcmp(core, "nestopia") || !strcmp(core, "armnes"))  return pads_nes;
	if (!strcmp(core, "pcsx_rearmed") || !strcmp(core, "armpsx")) return pads_ps;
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
	if (!strcmp(core, "nestopia") || !strcmp(core, "armnes"))  { *count = N(opts_nes);  return opts_nes; }
	if (!strcmp(core, "snes9x") || !strcmp(core, "armsnes"))   { *count = N(opts_snes); return opts_snes; }
	if (!strcmp(core, "gambatte") || !strcmp(core, "mgba") || !strcmp(core, "armgba")) {
		if (!strcmp(tag, "GB"))  { *count = N(opts_gb);     return opts_gb; }
		if (!strcmp(tag, "GBC")) { *count = N(opts_gb) - 1; return opts_gb + 1; }
		if (!strcmp(tag, "GBA")) { *count = N(opts_gba);    return opts_gba; }
		return NULL;
	}
	if (!strcmp(core, "yabanjin"))                       { *count = N(opts_sat);      return opts_sat; }
	/* Diatom's NTSC look alone (32X, PC Engine, PlayStation) */
	if (!strcmp(core, "picodrive") || !strcmp(core, "mednafen_supergrafx") ||
	    !strcmp(core, "pcsx_rearmed") || !strcmp(core, "armpsx")) {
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
	{ opts_nes, N(opts_nes) }, { opts_snes, N(opts_snes) }, { opts_gb, N(opts_gb) },
	{ opts_gba, N(opts_gba) }, { opts_gpgx, N(opts_gpgx) },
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
	{ "NES", "rikugame_nes_palette", "royaltea" },
	{ "NES", "rikugame_nes_signal", "composite" },
	{ "NES", "rikugame_nes_crop", "tb" },
	{ "FDS", "rikugame_nes_palette", "royaltea" },
	{ "FDS", "rikugame_nes_signal", "composite" },
	{ "FDS", "rikugame_nes_crop", "tb" },
	{ "SMS", "rikugame_ntsc", "composite" },
	{ "SMS", "genesis_plus_gx_left_border", "left border" },
	{ "SFC", "rikugame_ntsc", "svideo" },
	{ "SFC", "rikugame_snes_crop", "off" },
	{ "MD", "rikugame_ntsc", "svideo" },
	{ "32X", "rikugame_ntsc", "svideo" },
	{ "PCE", "rikugame_ntsc", "composite" },
	{ "PCECD", "rikugame_ntsc", "composite" },
	{ "PS", "rikugame_ntsc", "svideo" },
	{ "SCD", "rikugame_ntsc", "svideo" },
	{ "GB", "rikugame_gb_palette", "bgb" },
	{ "GB", "rikugame_color_correction", "off" },
	{ "GB", "rikugame_blend", "off" },
	{ "GBC", "rikugame_color_correction", "gbc" },
	{ "GBC", "rikugame_blend", "off" },
	{ "GBA", "rikugame_color_correction", "off" },
	{ "GBA", "rikugame_blend", "off" },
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

/* What a value of a Display screen option, or of the NES's and the
 * PlayStation's adapters, sets with it ("k=v;k=v"), or NULL */
const char *rg_core_value_more(const char *key, const char *value)
{
	int t, j, k;

	for (t = 0; t < (int)N(out_tables); t++)
		for (j = 0; j < out_tables[t].n; j++)
			if (!strcmp(out_tables[t].o[j].key, key))
				for (k = 0; k < out_tables[t].o[j].nvalues; k++)
					if (!strcmp(out_tables[t].o[j].values[k].value, value))
						return out_tables[t].o[j].values[k].more;
	for (k = 0; k < N(pv_nes); k++)
		if (!strcmp(key, pads_nes[0].key) && !strcmp(value, pv_nes[k].value)) return pv_nes[k].more;
	for (k = 0; k < N(pv_ps); k++)
		if (!strcmp(key, pads_ps[0].key) && !strcmp(value, pv_ps[k].value)) return pv_ps[k].more;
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
	{ "FDS",   "nestopia",            2 },
	{ "FDS",   "armnes",              2 },
	{ "PS",    "pcsx_rearmed",        1 },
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
