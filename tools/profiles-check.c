/* The cores' profiles (src/rikugame_core_profiles.c) hold
 * together, against the ARC-S's systems (sd/arcs/systems.cfg): every system
 * has its core's button map; every option's default is one of its values;
 * the Options each system shows (the Game Boy's Palette, not the Game Boy
 * Color's; diatom's Video Signal on every console but the NES, which has
 * armNES's own, and none on the Game Gear; the Master System's borders); the
 * other cores' own NTSC filters held off, and a choice saved under an old
 * core's read as the new option's;
 * every HDMI preset names an option the Display screen keeps per output, on
 * a system that shows it, with one of its values; the adapters, and Auto
 * following the game's listing. */
#include <stdio.h>
#include <string.h>

#include "../src/rikugame_core_profiles.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct { char tag[16], core[32], arm[32]; } sys[64];
static int nsys;

/* The edition checked: each system's core in it */
static int arm;

static const char *core_of(const char *tag)
{
	int i;

	for (i = 0; i < nsys; i++)
		if (!strcmp(sys[i].tag, tag)) return arm ? sys[i].arm : sys[i].core;
	return NULL;
}

static const plat_opt *find(const plat_opt *o, int n, const char *key)
{
	int i;

	for (i = 0; i < n; i++)
		if (!strcmp(o[i].key, key)) return &o[i];
	return NULL;
}

static bool has_value(const plat_opt *o, const char *value)
{
	int k;

	for (k = 0; k < o->nvalues; k++)
		if (!strcmp(o->values[k].value, value)) return true;
	return false;
}

static void sound(const plat_opt *o, int n, const char *what)
{
	int i, k, j;

	for (i = 0; i < n; i++) {
		CHECK(o[i].nvalues > 0 && has_value(&o[i], o[i].dflt), "%s: %s's default %s isn't one of its values",
		      what, o[i].key, o[i].dflt);
		for (k = 0; k < o[i].nvalues; k++)
			for (j = k + 1; j < o[i].nvalues; j++)
				CHECK(strcmp(o[i].values[k].value, o[i].values[j].value),
				      "%s: %s has %s twice", what, o[i].key, o[i].values[k].value);
	}
}

static void edition(void);

int main(void)
{
	FILE *f = fopen("sd/arcs/systems.cfg", "r");
	char line[512];
	const rg_core_preset *pr;
	const plat_opt *o, *o2;
	int i, j, k2, n, n2, np, distinct = 0, most = 0;
	const char *seen[64];

	if (!f) { printf("profiles-check: no sd/arcs/systems.cfg (run from TortOS's folder)\n"); return 1; }
	while (fgets(line, sizeof line, f) && nsys < 64) {
		char *fld[6], *p = line;
		int k;

		if (strncmp(line, "sys|", 4)) continue;
		for (k = 0; k < 6 && p; k++) { fld[k] = p; p = strchr(p, '|'); if (p) *p++ = '\0'; }
		if (k < 6) continue;
		{
			char *comma = strchr(fld[3], ',');

			if (comma) *comma = '\0';
			snprintf(sys[nsys].core, sizeof sys[nsys].core, "%s", fld[3]);
			snprintf(sys[nsys].arm, sizeof sys[nsys].arm, "%s", comma ? comma + 1 : fld[3]);
		}
		snprintf(sys[nsys].tag, sizeof sys[nsys].tag, "%s", fld[4]);
		nsys++;
	}
	fclose(f);
	CHECK(nsys >= 17, "systems.cfg: %d systems read", nsys);

	/* Both editions: the same rows, adapters and disc mark on every shelf, and
	 * a button map for each core */
	for (i = 0; i < nsys; i++) {
		o = rg_core_options(sys[i].tag, sys[i].core, &n);
		o2 = rg_core_options(sys[i].tag, sys[i].arm, &n2);
		CHECK(o == o2 && n == n2, "%s: %s's Options aren't %s's", sys[i].tag, sys[i].arm, sys[i].core);
		o = rg_core_adapters(sys[i].tag, sys[i].core, &n);
		o2 = rg_core_adapters(sys[i].tag, sys[i].arm, &n2);
		CHECK(o == o2 && n == n2, "%s: %s's adapters aren't %s's", sys[i].tag, sys[i].arm, sys[i].core);
		CHECK(rg_core_disc_mark(sys[i].tag, sys[i].core) == rg_core_disc_mark(sys[i].tag, sys[i].arm),
		      "%s: one edition has the disc mark", sys[i].tag);
	}
	/* diatom keeps no more resident (DIATOM_MAX_CORES); past it MENU quits.
	 * Only one edition's are open at a time. */
	for (k2 = 0; k2 < 2; k2++) {
		for (distinct = i = 0; i < nsys; i++) {
			const char *core = k2 ? sys[i].arm : sys[i].core;

			for (j = 0; j < distinct; j++) if (!strcmp(seen[j], core)) break;
			if (j == distinct) seen[distinct++] = core;
		}
		CHECK(distinct <= 16, "%d cores in an edition, over diatom's 16", distinct);
		if (distinct > most) most = distinct;
	}

	for (arm = 0; arm < 2; arm++) edition();

	np = rg_core_hdmi_presets(&pr);
	if (fails) { printf("%d core profile check(s) failed\n", fails); return 1; }
	printf("ok: the cores' profiles hold together (%d systems, two editions of at most %d cores, %d HDMI presets)\n",
	       nsys, most, np);
	return 0;
}

static void edition(void)
{
	const rg_core_preset *pr;
	const plat_opt *o;
	int i, n, np;

	for (i = 0; i < nsys; i++) {
		CHECK(rg_core_input_map(sys[i].tag, (arm ? sys[i].arm : sys[i].core)) != NULL,
		      "%s (%s) has no button map: a core needs its own line, from its source", sys[i].tag, (arm ? sys[i].arm : sys[i].core));
		o = rg_core_options(sys[i].tag, core_of(sys[i].tag), &n);
		sound(o, n, sys[i].tag);
		o = rg_core_adapters(sys[i].tag, core_of(sys[i].tag), &n);
		sound(o, n, sys[i].tag);
	}
	CHECK(rg_core_input_map("SFC", "bsnes") == NULL, "a map for a core it wasn't written for");

	/* The disc mark on the PC Engine's shelves, where our Beetle
	 * SuperGrafx reports its drive; none for another core or shelf */
	CHECK(rg_core_disc_mark("PCECD", core_of("PCECD")) == 1, "the TurboGrafx-CD shelf has the disc mark");
	CHECK(rg_core_disc_mark("PCE", core_of("PCE")) == 1, "and the TurboGrafx-16's, for its CD games");
	CHECK(rg_core_disc_mark("PCECD", "mednafen_pce_fast") == 0, "not for another core");
	CHECK(rg_core_disc_mark("SFC", core_of("SFC")) == 0, "nor on a cartridge shelf");
	CHECK(rg_core_disc_mark("FDS", core_of("FDS")) == 2, "the Famicom Disk System's shelf has the card");
	CHECK(rg_core_disc_mark("SCD", core_of("SCD")) == 1, "the Sega CD's has the disc");
	CHECK(rg_core_disc_mark("PS", core_of("PS")) == 1, "and the PlayStation's");
	/* The Saturn's row comes with Yabanjin's release, so its core is named */
	CHECK(rg_core_disc_mark("SAT", "yabanjin") == 1, "and the Saturn's, with Yabanjin");
	CHECK(rg_core_disc_mark("MD", core_of("MD")) == 0, "but not the Genesis', though the core is the Sega CD's");
	CHECK(rg_core_disc_mark("NES", core_of("NES")) == 0, "and the NES's none, though the core is the same");

	/* Which Options each system shows */
	o = rg_core_options("GB", core_of("GB"), &n);
	CHECK(o && find(o, n, "rikugame_gb_palette") && find(o, n, "rikugame_blend"), "the Game Boy: its Palette and blending");
	CHECK(o && !strcmp(o[0].dflt, "bgb") && o[0].nvalues == 13 && !has_value(&o[0], "sgb"),
	      "thirteen palettes, BGB first chosen, no Super Game Boy");
	o = rg_core_options("GBC", core_of("GBC"), &n);
	CHECK(o && !find(o, n, "rikugame_gb_palette") && find(o, n, "rikugame_color_correction") &&
	      find(o, n, "rikugame_blend"), "the Game Boy Color: no Palette, its correction and blending");
	o = rg_core_options("GBA", core_of("GBA"), &n);
	CHECK(o && has_value(find(o, n, "rikugame_color_correction"), "gba") && find(o, n, "rikugame_blend"),
	      "the Advance: its own correction and blending");
	{
		const char *m = rg_core_value_more("rikugame_gb_palette", "bgb");

		CHECK(m && strstr(m, "gambatte_gb_colorization=disabled;") && strstr(m, "armgba_gb_screen=grayscale;") &&
		      strstr(m, ";rikugame_palette=bgb"), "BGB: either core's plain grey, diatom's palette");
		m = rg_core_value_more("rikugame_gb_palette", "gbc");
		CHECK(m && strstr(m, "gambatte_gb_colorization=GBC;armgba_gb_model=Game Boy Color;") &&
		      strstr(m, ";rikugame_palette=off"), "GBC: the core's own colouring, no palette over it");
	}
	o = rg_core_options("FDS", core_of("FDS"), &n);
	CHECK(o && find(o, n, "rikugame_nes_palette") && find(o, n, "rikugame_nes_crop"),
	      "the Disk System: the NES's rows");
	o = rg_core_options("GG", core_of("GG"), &n);
	CHECK(!o || !find(o, n, "rikugame_ntsc"), "the Game Gear has no Video Signal");
	o = rg_core_options("SMS", core_of("SMS"), &n);
	CHECK(find(o, n, "genesis_plus_gx_left_border") != NULL, "the Master System has its borders");
	o = rg_core_options("MD", core_of("MD"), &n);
	CHECK(o && !find(o, n, "genesis_plus_gx_left_border"), "the Mega Drive: no borders");
	{
		static const char *const consoles[] = { "SFC", "SMS", "MD", "SCD", "32X",
		                                        "PCE", "PCECD", "PS", "SAT" };
		static const char *const nes[] = { "NES", "FDS" };
		static const char *const handhelds[] = { "GB", "GBC", "GBA", "GG", "NGP", "NGPC" };

		for (i = 0; i < (int)(sizeof consoles / sizeof consoles[0]); i++) {
			o = rg_core_options(consoles[i], core_of(consoles[i]), &n);
			CHECK(o && find(o, n, "rikugame_ntsc") && !find(o, n, "genesis_plus_gx_blargg_ntsc_filter") &&
			      has_value(find(o, n, "rikugame_ntsc"), "rf"),
			      "%s: diatom's Video Signal with RF, not the core's", consoles[i]);
		}
		for (i = 0; i < 2; i++) {
			o = rg_core_options(nes[i], core_of(nes[i]), &n);
			CHECK(o && find(o, n, "rikugame_nes_signal") && !find(o, n, "rikugame_ntsc") &&
			      find(o, n, "rikugame_nes_signal")->nvalues == 5,
			      "%s: the core's own Video Signal, its five signals, not diatom's", nes[i]);
		}
		for (i = 0; i < (int)(sizeof handhelds / sizeof handhelds[0]); i++) {
			o = rg_core_options(handhelds[i], core_of(handhelds[i]), &n);
			CHECK(!o || !find(o, n, "rikugame_ntsc"), "%s: a handheld, no Video Signal", handhelds[i]);
		}
	}
	o = rg_core_options("ARC", core_of("ARC"), &n);
	CHECK(o == NULL && n == 0, "arcade: no Options");

	/* The cores' own filters held off where their core runs; old choices read
	 * as diatom's signal */
	np = rg_core_held(&pr);
	for (i = 0; i < np; i++)
		CHECK(core_of(pr[i].tag) != NULL, "held %s.%s, which isn't a system", pr[i].tag, pr[i].key);
	{
		static const char *const held_of[][2] = {
			{ "SFC", "armsnes_filter" }, { "SFC", "snes9x_blargg" },
			{ "GB", "gambatte_mix_frames" }, { "GB", "armgba_lcd_ghosting" },
			{ "GBC", "gambatte_gbc_color_correction" }, { "GBC", "armgba_gb_color_correction" },
			{ "GBA", "mgba_color_correction" }, { "GBA", "mgba_interframe_blending" },
			{ "GBA", "armgba_color_correction" }, { "GBA", "armgba_lcd_effects" },
			{ "MD", "genesis_plus_gx_blargg_ntsc_filter" }, { "SMS", "genesis_plus_gx_blargg_ntsc_filter" },
			{ "SCD", "genesis_plus_gx_blargg_ntsc_filter" }, { "GG", "genesis_plus_gx_blargg_ntsc_filter" },
		};
		int k, found;

		for (k = 0; k < (int)(sizeof held_of / sizeof held_of[0]); k++) {
			for (found = 0, i = 0; i < np; i++)
				if (!strcmp(pr[i].tag, held_of[k][0]) && !strcmp(pr[i].key, held_of[k][1])) found = 1;
			CHECK(found, "%s's %s is held off", held_of[k][0], held_of[k][1]);
		}
	}
	{
		const char *to = "", *v;

		v = rg_core_choice_from("genesis_plus_gx_blargg_ntsc_filter", "rgb", &to);
		CHECK(v && !strcmp(v, "rgb") && !strcmp(to, "rikugame_ntsc"), "Genesis Plus GX's RGB: diatom's");
		v = rg_core_choice_from("snes9x_blargg", "s-video", &to);
		CHECK(v && !strcmp(v, "svideo") && !strcmp(to, "rikugame_ntsc"), "Snes9x's S-Video: diatom's");
		v = rg_core_choice_from("snes9x_blargg", "rf", &to);
		CHECK(v && !strcmp(v, "rf") && !strcmp(to, "rikugame_ntsc"), "Snes9x's RF: diatom's");
		v = rg_core_choice_from("nestopia_blargg_ntsc_filter", "composite", &to);
		CHECK(v && !strcmp(v, "composite") && !strcmp(to, "rikugame_nes_signal"), "Nestopia's Composite: the NES's row");
		v = rg_core_choice_from("mgba_interframe_blending", "mix_smart", &to);
		CHECK(v && !strcmp(v, "smart") && !strcmp(to, "rikugame_blend"), "mGBA's Smart blending: diatom's");
		v = rg_core_choice_from("gambatte_mix_frames", "lcd_ghosting", &to);
		CHECK(v && !strcmp(v, "ghost") && !strcmp(to, "rikugame_blend"), "Gambatte's LCD Ghosting: diatom's");
		v = rg_core_choice_from("nestopia_palette", "cxa2025as_jp", &to);
		CHECK(v && !strcmp(v, "cxa2025as_jp") && !strcmp(to, "rikugame_nes_palette"), "the Japanese CXA2025AS kept");
		v = rg_core_choice_from("rikugame_gb_palette", "sgb", &to);
		CHECK(v && !strcmp(v, "auto") && !strcmp(to, "rikugame_gb_palette"), "the Super Game Boy's palette: Auto");
		CHECK(!rg_core_choice_from("armnes_filter", "Composite", &to) &&
		      !rg_core_choice_from("rikugame_gb_palette", "bgb", &to) &&
		      !rg_core_choice_from("rikugame_ntsc", "rgb", &to) &&
		      !rg_core_choice_from("genesis_plus_gx_left_border", "disabled", &to),
		      "nothing for a current option or another option");
	}

	/* HDMI's presets */
	np = rg_core_hdmi_presets(&pr);
	CHECK(np > 0, "no HDMI presets");
	for (i = 0; i < np; i++) {
		const char *core = core_of(pr[i].tag);
		const plat_opt *opt;

		CHECK(core != NULL, "HDMI preset for %s, which isn't a system", pr[i].tag);
		if (!core) continue;
		CHECK(rg_core_output_option(pr[i].key), "HDMI preset %s.%s isn't kept per output", pr[i].tag, pr[i].key);
		o = rg_core_options(pr[i].tag, core, &n);
		opt = o ? find(o, n, pr[i].key) : NULL;
		CHECK(opt != NULL, "HDMI preset %s.%s: %s doesn't show it", pr[i].tag, pr[i].key, pr[i].tag);
		if (opt) CHECK(has_value(opt, pr[i].value), "HDMI preset %s.%s=%s isn't one of its values",
		               pr[i].tag, pr[i].key, pr[i].value);
	}
	CHECK(rg_core_output_option("armnes_crop_horizontal"), "what the Crop sets is kept per output too");
	CHECK(!rg_core_output_option("rikugame_nes_tap") && !rg_core_output_option("armnes_four_players"), "the adapter is shared, not per output");
	CHECK(!rg_core_output_option("armsnes_filter"), "a held filter is not per output");
	{
		const char *m = rg_core_value_more("rikugame_nes_crop", "all");

		CHECK(m && strstr(m, "nestopia_overscan_h_right=8;armnes_crop_vertical=8;armnes_crop_horizontal=8"),
		      "All Sides crops 8 each side on both cores");
		m = rg_core_value_more("rikugame_snes_crop", "off");
		CHECK(m && !strcmp(m, "snes9x_overscan=auto;armsnes_overscan=Shown"), "SNES crop Off: an overscan game's lines on both");
		m = rg_core_value_more("rikugame_ps_tap", "on");
		CHECK(m && !strcmp(m, "pcsx_rearmed_multitap=port 1;armpsx_multitap=Port 1"), "the Multitap on port 1 of both");
	}
	CHECK(rg_core_handheld("GBA") && rg_core_handheld("NGPC") && !rg_core_handheld("SFC"), "handhelds");

	/* Adapters: the Sega CD without Auto; Auto following the listing */
	o = rg_core_adapters("SCD", "genesis_plus_gx", &n);
	CHECK(n == 1 && !has_value(o, "auto") && !strcmp(o->dflt, "off"), "the Sega CD has no Auto");
	o = rg_core_adapters("SFC", core_of("SFC"), &n);
	rg_core_adapter_auto("on");
	CHECK(!strcmp(o->values[0].more, "rikugame_port1=257"), "a listed SNES game: Auto is the Multitap");
	rg_core_adapter_auto("");
	CHECK(!strcmp(o->values[0].more, "rikugame_port1=1"), "an unlisted one: plain pads");
	o = rg_core_adapters("MD", "genesis_plus_gx", &n);
	rg_core_adapter_auto("ea");
	CHECK(!strcmp(o->values[0].more, "rikugame_port0=1025;rikugame_port1=1025"), "EA 4-Way Play");
	rg_core_adapter_auto("");
	o = rg_core_adapters("GB", core_of("GB"), &n);
	CHECK(o == NULL && n == 0, "the Game Boy: no adapter");
	o = rg_core_adapters("SFC", core_of("SFC"), &n);
	CHECK(n == 1 && !strcmp(o->key, "rikugame_snes_tap"), "the SNES: the Multitap as a port device");
	o = rg_core_adapters("NES", core_of("NES"), &n);
	CHECK(n == 1 && !strcmp(o->key, "rikugame_nes_tap") && has_value(o, "four"),
	      "the NES: the cores' own 4 players");
	o = rg_core_adapters("PS", core_of("PS"), &n);
	CHECK(n == 1 && !strcmp(o->key, "rikugame_ps_tap") && has_value(o, "on"),
	      "the PlayStation: its Multitap");
	/* The Saturn: Yabanjin's 6Player, Auto by the disc's header; none on ST-V */
	o = rg_core_adapters("SAT", "yabanjin", &n);
	CHECK(n == 1 && !strcmp(o->key, "yabanjin_multitap_port1") && !strcmp(o->dflt, "auto") &&
	      has_value(o, "enabled") && has_value(o, "disabled"), "the Saturn: the 6Player, Auto first");
	o = rg_core_adapters("STV", "yabanjin_stv", &n);
	CHECK(o == NULL && n == 0, "ST-V: no adapter");
	/* The PC Engine's 6-Button Pad: Auto following res/pad6, the map's
	 * six buttons where the Avenue Pad 6 has them */
	o = rg_core_adapters("PCE", "mednafen_supergrafx", &n);
	CHECK(n == 2 && !strcmp(o[1].key, "rikugame_pce_pad") && !strcmp(o[1].dflt, "auto"),
	      "the PC Engine: its multitap and its 6-Button Pad");
	rg_core_pad6_auto(true);
	CHECK(strstr(o[1].values[0].more, "p1=6 Buttons") && strstr(o[1].values[0].more, "p5=6 Buttons"),
	      "a listed game: Auto is six buttons for every player");
	rg_core_pad6_auto(false);
	CHECK(strstr(o[1].values[0].more, "p1=2 Buttons") != NULL, "an unlisted one: two");
	CHECK(!strcmp(rg_core_pad6_map(), "a:y,b:b,c:a,x:x,y:l1,z:r1,l2:none"),
	      "III II I along the bottom, IV V VI above");

	/* rg_more_next over "key=value;key=value" */
	{
		char k[16], v[16];
		const char *m = "a=1;b=two;noeq;c=;=x;d=4;";
		const char *want[][2] = { { "a", "1" }, { "b", "two" }, { "c", "" }, { "", "x" }, { "d", "4" } };
		int got = 0;

		while ((m = rg_more_next(m, k, sizeof k, v, sizeof v)) && got < 5) {
			CHECK(!strcmp(k, want[got][0]) && !strcmp(v, want[got][1]),
			      "pair %d: %s=%s", got, k, v);
			got++;
		}
		CHECK(got == 5 && m == NULL, "five pairs, a segment without '=' skipped (%d)", got);
		CHECK(rg_more_next(NULL, k, sizeof k, v, sizeof v) == NULL &&
		      rg_more_next("", k, sizeof k, v, sizeof v) == NULL, "nothing in NULL or empty");
		m = rg_more_next("long_key_name_here=1", k, 8, v, sizeof v);
		CHECK(m && !strcmp(k, "long_ke") && !strcmp(v, "1"), "a long key cut to its buffer");
		m = rg_core_value_more("rikugame_nes_crop", "tb");
		CHECK((m = rg_more_next(m, k, sizeof k, v, sizeof v)) && !strcmp(k, "nestopia_oversc"),
		      "the first of a real value's pairs (cut): %s", k);
	}

}
