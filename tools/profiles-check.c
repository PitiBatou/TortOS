/* The cores' profiles (src/rikugame_core_profiles.c) hold
 * together, against the ARC-S's systems (sd/arcs/systems.cfg): every system
 * has its core's button map; every option's default is one of its values;
 * the Options each system shows (the Game Boy's Palette, not the Game Boy
 * Color's; no Video Signal on the Game Gear; the Master System's borders);
 * every HDMI preset names an option the Display screen keeps per output, on
 * a system that shows it, with one of its values; the adapters, and Auto
 * following the game's listing. */
#include <stdio.h>
#include <string.h>

#include "../src/rikugame_core_profiles.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct { char tag[16], core[32]; } sys[64];
static int nsys;

static const char *core_of(const char *tag)
{
	int i;

	for (i = 0; i < nsys; i++)
		if (!strcmp(sys[i].tag, tag)) return sys[i].core;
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

int main(void)
{
	FILE *f = fopen("sd/arcs/systems.cfg", "r");
	char line[512];
	const rg_core_preset *pr;
	const plat_opt *o;
	int i, n, np;

	if (!f) { printf("profiles-check: no sd/arcs/systems.cfg (run from TortOS's folder)\n"); return 1; }
	while (fgets(line, sizeof line, f) && nsys < 64) {
		char *fld[6], *p = line;
		int k;

		if (strncmp(line, "sys|", 4)) continue;
		for (k = 0; k < 6 && p; k++) { fld[k] = p; p = strchr(p, '|'); if (p) *p++ = '\0'; }
		if (k < 6) continue;
		snprintf(sys[nsys].core, sizeof sys[nsys].core, "%s", fld[3]);
		snprintf(sys[nsys].tag, sizeof sys[nsys].tag, "%s", fld[4]);
		nsys++;
	}
	fclose(f);
	CHECK(nsys >= 17, "systems.cfg: %d systems read", nsys);

	for (i = 0; i < nsys; i++) {
		CHECK(rg_core_input_map(sys[i].tag, sys[i].core) != NULL,
		      "%s (%s) has no button map: a core needs its own line, from its source", sys[i].tag, sys[i].core);
		o = rg_core_options(sys[i].tag, sys[i].core, &n);
		sound(o, n, sys[i].tag);
		o = rg_core_adapters(sys[i].tag, sys[i].core, &n);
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
	CHECK(find(o, n, "rikugame_gb_palette") != NULL, "the Game Boy has its Palette");
	o = rg_core_options("GBC", core_of("GBC"), &n);
	CHECK(o && !find(o, n, "rikugame_gb_palette") && find(o, n, "gambatte_mix_frames"),
	      "the Game Boy Color: no Palette, its blending");
	o = rg_core_options("GG", core_of("GG"), &n);
	CHECK(!o || !find(o, n, "genesis_plus_gx_blargg_ntsc_filter"), "the Game Gear has no Video Signal");
	o = rg_core_options("SMS", core_of("SMS"), &n);
	CHECK(find(o, n, "genesis_plus_gx_left_border") != NULL, "the Master System has its borders");
	o = rg_core_options("MD", core_of("MD"), &n);
	CHECK(o && find(o, n, "genesis_plus_gx_blargg_ntsc_filter") && !find(o, n, "genesis_plus_gx_left_border"),
	      "the Mega Drive: Video Signal, no borders");
	o = rg_core_options("32X", core_of("32X"), &n);
	CHECK(find(o, n, "rikugame_ntsc") != NULL, "the 32X has diatom's Video Signal");
	o = rg_core_options("ARC", core_of("ARC"), &n);
	CHECK(o == NULL && n == 0, "arcade: no Options");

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
	CHECK(rg_core_output_option("gambatte_gb_colorization"), "what the Palette sets is kept per output too");
	CHECK(!rg_core_output_option("nestopia_select_adapter"), "the adapter is shared, not per output");
	{
		const char *m = rg_core_value_more("rikugame_gb_palette", "bgb");

		CHECK(m && strstr(m, "gambatte_gb_colorization=internal"), "BGB sets the colorization with it");
	}
	CHECK(rg_core_handheld("GBA") && rg_core_handheld("NGPC") && !rg_core_handheld("SFC"), "handhelds");

	/* Adapters: the Sega CD without Auto; Auto following the listing */
	o = rg_core_adapters("SCD", "genesis_plus_gx", &n);
	CHECK(n == 1 && !has_value(o, "auto") && !strcmp(o->dflt, "off"), "the Sega CD has no Auto");
	o = rg_core_adapters("SFC", "snes9x", &n);
	rg_core_adapter_auto("on");
	CHECK(!strcmp(o->values[0].more, "rikugame_port1=257"), "a listed SNES game: Auto is the Multitap");
	rg_core_adapter_auto("");
	CHECK(!strcmp(o->values[0].more, "rikugame_port1=1"), "an unlisted one: plain pads");
	o = rg_core_adapters("MD", "genesis_plus_gx", &n);
	rg_core_adapter_auto("ea");
	CHECK(!strcmp(o->values[0].more, "rikugame_port0=1025;rikugame_port1=1025"), "EA 4-Way Play");
	rg_core_adapter_auto("");
	o = rg_core_adapters("GB", "gambatte", &n);
	CHECK(o == NULL && n == 0, "the Game Boy: no adapter");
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
		m = rg_core_value_more("rikugame_gb_palette", "gold");
		CHECK((m = rg_more_next(m, k, sizeof k, v, sizeof v)) && !strcmp(k, "gambatte_gb_col") ,
		      "the first of a real value's pairs (cut): %s", k);
	}

	if (fails) { printf("%d core profile check(s) failed\n", fails); return 1; }
	printf("ok: the cores' profiles hold together (%d systems, %d HDMI presets)\n", nsys, np);
	return 0;
}
