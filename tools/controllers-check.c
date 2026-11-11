/* RikuGame: the Controllers page's decisions and rows
 * (src/rikugame_controllers.c) on made-up frames: choosing, Reassign's
 * steps and ends, the countdown and a cable during it, a lost controller
 * coming back, the shelf's adapter alone, and the effectful reads (a held
 * direction, Back or MENU, the screen changed) asked only when the page
 * needs them. No SDL. */
#include <stdio.h>
#include <string.h>

#include "../src/rikugame_controllers.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
	printf(__VA_ARGS__); printf("\n"); } } while (0)

/* The scripted reads: what each returns this frame, and how often asked */
static struct { bool dir[4], leaving, moved; int asked_dir, asked_leaving, asked_moved; } fx;
static bool f_repeat(void *ctx, int d) { (void)ctx; fx.asked_dir++; return fx.dir[d]; }
static bool f_leaving(void *ctx) { (void)ctx; fx.asked_leaving++; return fx.leaving; }
static bool f_moved(void *ctx) { (void)ctx; fx.asked_moved++; return fx.moved; }
static const rg_ctl_io io = { NULL, f_repeat, f_leaving, f_moved };

static rg_ctl c;
static rg_ctl_in in;
static menu_row rows[RG_CTL_ROWS];
static unsigned colors[RG_CTL_ROWS];
static int k, sel;
static char players[4][2][RG_CTL_TEXT];
static int np;
static char unjoined[4][RG_CTL_TEXT];
static int nu;
static const char *olabel[] = { "4-Player Adapter" }, *ovalue[] = { "Off" };

/* A frame with nothing pressed, at time t */
static rg_ctl_result frame(unsigned t)
{
	rg_ctl_result r;

	in.now = t;
	r = rg_ctl_update(&c, &in, &io);
	k = rg_ctl_rows(&c, in.off, t, players, c.step < 0 && !c.shelf ? np : 0,
	                unjoined, c.step < 0 && !c.shelf && !c.shown_at ? nu : 0,
	                olabel, ovalue, rows, colors, &sel);
	memset(&fx.dir, 0, sizeof fx.dir);
	fx.leaving = fx.moved = false;
	in.accept = in.start = false;
	in.pad_key = in.pad_name = NULL;
	return r;
}

static bool row(int i, const char *label, const char *value)
{
	return i < k && rows[i].label && !strcmp(rows[i].label, label) &&
	       (value ? rows[i].value && !strcmp(rows[i].value, value) : !rows[i].value);
}

static void fresh_first(int lost, bool shelf, int nopt, int first)
{
	memset(&fx, 0, sizeof fx);
	memset(&in, 0, sizeof in);
	rg_ctl_open(&c, lost, shelf, nopt, first);
	np = nu = 0;
}

/* Without "Ext. Cont. Joins As", as on a device without it */
static void fresh(int lost, bool shelf, int nopt) { fresh_first(lost, shelf, nopt, 0); }

int main(void)
{
	rg_ctl_result r;

	/* In game, two players and an adapter: the rows, Reassign chosen */
	fresh(0, false, 1);
	np = 2;
	snprintf(players[0][0], RG_CTL_TEXT, "Player 1");
	snprintf(players[0][1], RG_CTL_TEXT, "Built-in + 8BitDo Lite 2");
	snprintf(players[1][0], RG_CTL_TEXT, "Player 2");
	snprintf(players[1][1], RG_CTL_TEXT, "Wireless Controller");
	in.connected = 2;
	r = frame(1000);
	CHECK(r.what == RG_CTL_STAY && !r.clear_pressed, "choosing: nothing, presses kept");
	CHECK(k == 4 && row(0, "Player 1", "Built-in + 8BitDo Lite 2") && row(2, "4-Player Adapter", "Off") &&
	      row(3, "Reassign", NULL) && sel == 2, "players, the adapter, Reassign; the adapter chosen");
	CHECK(fx.asked_dir == 4 && fx.asked_leaving == 1 && fx.asked_moved == 0, "choosing reads the directions and Back");
	in.accept = true;
	r = frame(1010);
	CHECK(r.what == RG_CTL_OPTION && r.opt == 0 && r.dir == 1, "A on the adapter steps it on");
	fx.dir[RG_CTL_LEFT] = true;
	r = frame(1020);
	CHECK(r.what == RG_CTL_OPTION && r.dir == -1, "Left steps it back");
	fx.dir[RG_CTL_DOWN] = true;
	frame(1030);
	CHECK(sel == 3, "Down: Reassign chosen");
	fx.dir[RG_CTL_DOWN] = true;
	frame(1040);
	CHECK(sel == 3, "Down at the last row stays");

	/* Reassign: two pads, then done when every controller has a player */
	in.accept = true;
	r = frame(1050);
	CHECK(r.what == RG_CTL_STAY && c.step == 0, "A on Reassign asks player 1");
	frame(1060);
	CHECK(k == 4 && row(0, "Player 1", "press Start") && row(1, "Player 2", "-") && sel == 0,
	      "player 1 asked: %d rows", k);
	fx.asked_dir = fx.asked_leaving = 0;
	in.pad_key = "K2 Wireless Controller";
	in.pad_name = "Wireless Controller";
	r = frame(1070);
	CHECK(r.what == RG_CTL_STAY && r.clear_pressed && c.step == 1, "a pad's Start: player 1's");
	CHECK(row(0, "Player 1", "Built-in + Wireless Controller") && sel == 1, "shown, player 2 asked");
	CHECK(fx.asked_dir == 0 && fx.asked_leaving == 0, "reassigning reads no direction, no Back");
	in.pad_key = "K1 8BitDo Lite 2";
	in.pad_name = "8BitDo Lite 2";
	r = frame(1080);
	CHECK(r.what == RG_CTL_ASSIGN && r.count == 2 && !strcmp(c.keys[1], "K1 8BitDo Lite 2"),
	      "both connected pads given: handed over, two players");
	CHECK(c.shown_at == 1080 && row(k - 2, "Players assigned", NULL) && row(k - 1, "Resuming in 3", NULL),
	      "then the countdown");

	/* The countdown: a cable resumes at once, else 3 s */
	r = frame(3000);
	CHECK(r.what == RG_CTL_STAY && r.clear_pressed && row(k - 1, "Resuming in 2", NULL), "counting");
	CHECK(fx.asked_moved == 1, "the countdown asks whether the screen changed");
	fx.moved = true;
	r = frame(3100);
	CHECK(r.what == RG_CTL_RESUME, "the screen changed: resume now");
	fx.asked_moved = 0;
	r = frame(4080);
	CHECK(r.what == RG_CTL_RESUME && fx.asked_moved == 0, "3 s: resume, the screen not asked");

	/* Reassign with the device's own Start: player 1 alone, then done */
	fresh(0, false, 0);
	in.connected = 1;
	in.accept = true;
	frame(10);
	CHECK(c.step == 0, "Reassign, no adapter: the only action");
	in.start = true;
	r = frame(20);
	CHECK(r.what == RG_CTL_STAY && c.step == 1 && !c.keys[0][0], "Start on the device: player 1 alone");
	in.start = true;
	r = frame(30);
	CHECK(r.what == RG_CTL_ASSIGN && r.count == 1, "Start again: done, one player");

	/* A pad given already ends it; four at most */
	fresh(0, false, 0);
	in.connected = 8;
	in.accept = true;
	frame(10);
	in.pad_key = "A";
	frame(20);
	in.pad_key = "A";
	r = frame(30);
	CHECK(r.what == RG_CTL_ASSIGN && r.count == 1, "a pad pressed twice: done");
	fresh(0, false, 0);
	in.connected = 8;
	in.accept = true;
	frame(10);
	in.pad_key = "A"; frame(20);
	in.pad_key = "B"; frame(30);
	in.pad_key = "C"; r = frame(40);
	CHECK(r.what == RG_CTL_STAY, "three of eight: still asking");
	in.pad_key = "D"; r = frame(50);
	CHECK(r.what == RG_CTL_ASSIGN && r.count == 4, "the fourth: done");

	/* Opened for a lost controller: Continue first, red until it's back */
	fresh(1 << 1, false, 0);
	in.off = 1 << 1;
	r = frame(100);
	CHECK(row(0, "Player 2's controller lost connection", NULL) && colors[0] == 0xFF6060u,
	      "lost: in red");
	CHECK(row(k - 2, "Continue", NULL) && sel == k - 2, "Continue first and chosen");
	in.off = 0;
	r = frame(200);
	CHECK(row(0, "Player 2's controller is back", NULL) && colors[0] == 0x50E678u && c.shown_at == 200,
	      "back: in green, counting down");
	CHECK(!row(k - 2, "Players assigned", NULL) && row(k - 1, "Resuming in 3", NULL), "no \"Players assigned\"");
	fresh(1 << 1, false, 0);
	in.off = 1 << 1;
	in.accept = true;
	r = frame(100);
	CHECK(r.what == RG_CTL_RESUME, "Continue resumes while it's still gone");

	/* The shelf: the adapter alone */
	fresh(0, true, 1);
	np = 2;
	nu = 1;
	r = frame(10);
	CHECK(k == 1 && row(0, "4-Player Adapter", "Off") && sel == 0, "the shelf: the adapter alone");
	fx.leaving = true;
	r = frame(20);
	CHECK(r.what == RG_CTL_LEAVE, "Back leaves");
	fresh(0, true, 0);
	in.accept = true;
	r = frame(10);
	CHECK(r.what == RG_CTL_STAY && k == 0 && sel == -1 && c.step < 0, "no adapter on the shelf: nothing to do");

	/* Connected, not joined */
	fresh(0, false, 0);
	nu = 1;
	snprintf(unjoined[0], RG_CTL_TEXT, "8BitDo Lite 2");
	frame(10);
	CHECK(row(0, "8BitDo Lite 2", "Not joined") && row(1, "Press a button in game to join", NULL) &&
	      row(2, "Reassign", NULL) && sel == 2, "a pad not joined, and how to join");

	/* Ext. Cont. Joins As: after the adapter, before Reassign */
	fresh_first(0, false, 1, 1);
	frame(10);
	CHECK(k == 3 && row(1, "Ext. Cont. Joins As", "Player 1") && row(2, "Reassign", NULL),
	      "the row after the adapter: %d rows", k);
	fx.dir[RG_CTL_DOWN] = true;
	frame(20);
	CHECK(sel == 1, "Down: on it");
	in.accept = true;
	r = frame(30);
	CHECK(r.what == RG_CTL_FIRST && c.first == 2 && row(1, "Ext. Cont. Joins As", "Player 2"),
	      "A: Player 2");
	fx.dir[RG_CTL_LEFT] = true;
	r = frame(40);
	CHECK(r.what == RG_CTL_FIRST && c.first == 1, "Left: back to Player 1");
	fx.dir[RG_CTL_RIGHT] = true;
	r = frame(50);
	CHECK(r.what == RG_CTL_FIRST && c.first == 2, "Right: Player 2");
	fresh_first(0, true, 1, 2);
	frame(10);
	CHECK(k == 2 && row(1, "Ext. Cont. Joins As", "Player 2") && !row(2, "Reassign", NULL),
	      "on the shelf too, without Reassign");
	fresh_first(1 << 1, false, 0, 1);
	in.off = 1 << 1;
	frame(10);
	CHECK(row(k - 3, "Continue", NULL) && row(k - 2, "Ext. Cont. Joins As", "Player 1") &&
	      sel == k - 3, "a lost controller: Continue first, still");

	if (fails) { printf("%d Controllers page check(s) failed\n", fails); return 1; }
	printf("ok: the Controllers page (choosing, Reassign, countdown, lost, shelf)\n");
	return 0;
}
