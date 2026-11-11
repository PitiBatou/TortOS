/* RikuGame: see rikugame_controllers.h. Moved from main.c's
 * controllers_screen (2026-11-11, GPT 6.1 Sol review 3.2), each decision as
 * it was there. */
#include <stdio.h>
#include <string.h>

#include "rikugame_controllers.h"

void rg_ctl_open(rg_ctl *c, int lost, bool shelf, int nopt, int first)
{
	memset(c, 0, sizeof *c);
	c->lost = lost;
	c->shelf = shelf;
	c->nopt = nopt > RG_CTL_OPTS ? RG_CTL_OPTS : nopt;
	c->first = first == 1 || first == 2 ? first : 0;
	c->step = -1;
}

static void count_down(rg_ctl *c, unsigned now)
{
	c->shown_at = now ? now : 1;
}

/* Choosing a row: Continue (lost only), the adapter's options, Ext. Cont.
 * Joins As (where there is one), Reassign (not on the shelf) */
static rg_ctl_result choose(rg_ctl *c, const rg_ctl_in *in, const rg_ctl_io *io)
{
	rg_ctl_result r = { RG_CTL_STAY, 0, 0, 0, false };
	int acts[RG_CTL_OPTS + 3], nacts = 0, what, d = 0, i;

	if (c->lost) acts[nacts++] = -1;                 /* Continue */
	for (i = 0; i < c->nopt; i++) acts[nacts++] = i;
	if (c->first) acts[nacts++] = -4;                /* Ext. Cont. Joins As */
	if (!c->shelf) acts[nacts++] = -2;               /* Reassign */
	if (c->act >= nacts) c->act = nacts - 1;
	if (io->repeat(io->ctx, RG_CTL_UP)   && c->act > 0)         c->act--;
	if (io->repeat(io->ctx, RG_CTL_DOWN) && c->act < nacts - 1) c->act++;
	what = nacts ? acts[c->act] : -3;
	if (io->repeat(io->ctx, RG_CTL_LEFT))  d = -1;
	if (io->repeat(io->ctx, RG_CTL_RIGHT)) d = 1;
	if (io->leaving(io->ctx)) {
		r.what = RG_CTL_LEAVE;
	} else if (what == -4 && (d || in->accept)) {
		/* Two values: either way, or A, turns it over */
		c->first = c->first == 1 ? 2 : 1;
		r.what = RG_CTL_FIRST;
	} else if (what >= 0 && (d || in->accept)) {
		r.what = RG_CTL_OPTION;
		r.opt = what;
		r.dir = d ? d : 1;
	} else if (in->accept) {
		if (what == -1) r.what = RG_CTL_RESUME;      /* Continue */
		if (what == -2) {                            /* Reassign */
			memset(c->keys, 0, sizeof c->keys);
			memset(c->names, 0, sizeof c->names);
			c->step = 0;
		}
	}
	return r;
}

/* Reassign: each player's controller's Start in turn */
static rg_ctl_result reassign(rg_ctl *c, const rg_ctl_in *in)
{
	rg_ctl_result r = { RG_CTL_STAY, 0, 0, 0, true };
	bool finish = false;
	int i, given = 0;

	if (in->pad_key) {
		/* Start on a controller already given a player: done */
		for (i = 0; i < c->step && strcmp(c->keys[i], in->pad_key); i++) { }
		if (i < c->step) {
			finish = true;
		} else {
			snprintf(c->keys[c->step], RG_CTL_KEY, "%s", in->pad_key);
			snprintf(c->names[c->step], RG_CTL_TEXT, "%s", in->pad_name ? in->pad_name : "");
			c->step++;
		}
	} else if (in->start) {
		/* The device's own: player 1 alone, or done after it */
		if (c->step == 0) c->step++;
		else              finish = true;
	}
	/* Every controller has a player, or all four are given */
	for (i = 0; i < c->step; i++) if (c->keys[i][0]) given++;
	if (c->step >= 4 || (c->step > 0 && given >= in->connected))
		finish = true;
	if (finish) {
		r.what = RG_CTL_ASSIGN;
		r.count = c->step > 0 ? c->step : 1;
		c->step = -1;
		c->lost = 0;            /* reassigned: whoever went is beside the point */
		count_down(c, in->now);
	}
	return r;
}

rg_ctl_result rg_ctl_update(rg_ctl *c, const rg_ctl_in *in, const rg_ctl_io *io)
{
	rg_ctl_result r = { RG_CTL_STAY, 0, 0, 0, true };

	/* Every controller that went is back: a moment, then the game */
	if (c->lost && !(c->lost & in->off) && !c->shown_at && c->step < 0)
		count_down(c, in->now);

	if (c->shown_at) {
		/* Resuming in 3, 2, 1 */
		if (in->now - c->shown_at >= 3000) r.what = RG_CTL_RESUME;
		/* The screen changed (a cable): resume now, as every screen leaves
		 * on that Back, rather than count on a screen gone */
		else if (io->screen_moved(io->ctx)) r.what = RG_CTL_RESUME;
		return r;
	}
	if (c->step < 0) return choose(c, in, io);
	return reassign(c, in);
}

int rg_ctl_rows(rg_ctl *c, int off, unsigned now,
                char (*players)[2][RG_CTL_TEXT], int n,
                char (*unjoined)[RG_CTL_TEXT], int u,
                const char *const *opt_label, const char *const *opt_value,
                menu_row *rows, unsigned *colors, int *sel)
{
	int i, k = 0;

	*sel = -1;
	for (i = 0; i < RG_CTL_ROWS; i++) colors[i] = 0;
	/* Whose controller went, and whose is back */
	for (i = 0; i < 4; i++) {
		if (!(c->lost & (1 << i))) continue;
		snprintf(c->notes[i], sizeof c->notes[i], "Player %d's controller %s", i + 1,
		         off & (1 << i) ? "lost connection" : "is back");
		/* Red while it is gone, bright green once back: light enough to
		 * read on the panel's dark grey over the dimmed game */
		colors[k] = off & (1 << i) ? 0xFF6060u : 0x50E678u;
		rows[k++] = (menu_row){ c->notes[i], NULL, false };
	}
	if (c->step < 0) {
		for (i = 0; i < n && i < 4; i++)
			rows[k++] = (menu_row){ players[i][0], players[i][1], false };
		/* The controllers connected but in no player's hands yet, so a
		 * fresh boot doesn't look like they went unseen */
		if (!c->shelf && !c->shown_at) {
			for (i = 0; i < u && i < 4; i++)
				rows[k++] = (menu_row){ unjoined[i], "Not joined", false };
			if (u) rows[k++] = (menu_row){ "Press a button in game to join", NULL, false };
		}
		if (c->shown_at) {
			snprintf(c->count, sizeof c->count, "Resuming in %u",
			         3 - (now - c->shown_at) / 1000);
			if (!c->lost) rows[k++] = (menu_row){ "Players assigned", NULL, false };
			rows[k++] = (menu_row){ c->count, NULL, false };
		} else {
			int actrow[RG_CTL_OPTS + 3], m = 0;

			if (c->lost) {
				actrow[m++] = k;
				rows[k++] = (menu_row){ "Continue", NULL, true };
			}
			for (i = 0; i < c->nopt; i++) {
				actrow[m++] = k;
				rows[k++] = (menu_row){ opt_label[i], opt_value[i], true };
			}
			if (c->first) {
				snprintf(c->first_val, sizeof c->first_val, "Player %d", c->first);
				actrow[m++] = k;
				rows[k++] = (menu_row){ "Ext. Cont. Joins As", c->first_val, true };
			}
			if (!c->shelf) {
				actrow[m++] = k;
				rows[k++] = (menu_row){ "Reassign", NULL, true };
			}
			if (m) *sel = actrow[c->act < m ? c->act : m - 1];
		}
	} else {
		for (i = 0; i < 4; i++) {
			if (i < c->step) {
				char v[RG_CTL_TEXT];   /* not in c: one struct, said to overlap */

				snprintf(v, sizeof v, "%s%.48s",
				         i == 0 ? (c->names[0][0] ? "Built-in + " : "Built-in") : "",
				         c->names[i]);
				memcpy(c->val[i], v, sizeof v);
			} else if (i == c->step)
				snprintf(c->val[i], sizeof c->val[i], "press Start");
			else
				snprintf(c->val[i], sizeof c->val[i], "-");
			snprintf(c->label[i], sizeof c->label[i], "Player %d", i + 1);
			rows[k++] = (menu_row){ c->label[i], c->val[i], i == c->step };
			if (i == c->step) *sel = k - 1;
		}
	}
	return k;
}
