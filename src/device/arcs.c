/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ARC-S backend for plastron: TortOS renders at 1024x768, turned clockwise
 * onto the 640x480 panel or scaled unturned into HDMI's 4:3 frame. Output
 * selection matches diatom's, and DRM master changes hands at handover. Input and
 * RK817 controls are discovered by name; the speaker, headphones, HDMI and a
 * USB DAC keep independent volumes. Volume and backlight calibration is
 * inherited from the Pixel 2. */
#include "audioout.h"
#include "bt_menu.h"
#include "db.h"
#include "device.h"
#include "platform.h"
#include "arcs_dac.h"        /* Which USB sound card is a DAC */
#include "arcs_shared.h"     /* What the launcher and Diatom share */
#include "arcs_pads.h"      /* External controllers */
#include "rikugame_core_profiles.h" /* The cores' maps, options, adapters */
#include "rikugame_controls.h"     /* MENU > Controls, in a game */
#include "rikugame_perf.h"         /* The performance overlay's choices */
#include "rikugame_replay.h"       /* A recording replayed */
#include "rikugame_discs.h"        /* Games on several discs */
#include "controls.h"

#include <alsa/asoundlib.h>
#include <ctype.h>
#include <SDL_syswm.h>
#include <SDL_image.h>

#include <dirent.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/input.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

const char *P_ROOT = "/mnt/SDCARD/TortOS";
const char *P_CARD = "/mnt/SDCARD";
const char *P_ROMS = "/mnt/SDCARD/Roms";
const char *P_USERDATA = "/mnt/SDCARD/.userdata/arcs";
const char *P_SHARED = "/mnt/SDCARD/.userdata/shared";
const char *P_WEB = "/mnt/SDCARD/TortOS/res/web";
const char *P_FONT = "/mnt/SDCARD/TortOS/menu.ttf";

/* ---- the screen ------------------------------------------------------------ */

static SDL_Window   *win;
static SDL_Renderer *ren;
static SDL_Texture  *screen_tex;       /* TORTOS_SCREEN_W x H, what TortOS draws on */
static int           panel_w, panel_h; /* the output's mode: the panel, portrait, or HDMI's */
static SDL_Rect      pic;              /* where screen_tex lands on it, before the turn */
static double        pic_turn;         /* 90 on the panel, 0 on HDMI */
static bool          on_hdmi;
static int           hdmi_seen = -1;   /* the cable as plat_video_init last found it */
static Uint32        moved_at;         /* plat_display_changed said yes, for the timing */
static bool          hdmi_both;        /* the screen offers both 720p and 1080p */
static bool          hdmi_mode_moved;  /* the menu chose another; build the screen again */
static int           drm_fd = -1;      /* SDL's, for passing the display to Diatom */

SDL_Renderer *plat_renderer(void) { return ren; }

/* DRM master, by its two ioctls from the kernel's drm.h rather than libdrm,
 * the same way the codec's controls are reached below: two numbers do not
 * need a library. */
#define PX_DRM_IOCTL_SET_MASTER  _IO('d', 0x1e)
#define PX_DRM_IOCTL_DROP_MASTER _IO('d', 0x1f)

/* Signals the splash process, found by name in /proc */
static void signal_splash(int sig)
{
	DIR *proc = opendir("/proc");
	struct dirent *e;

	while (proc && (e = readdir(proc))) {
		char path[64], comm[32] = { 0 };
		int fd;

		if (e->d_name[0] < '1' || e->d_name[0] > '9') continue;
		snprintf(path, sizeof path, "/proc/%s/comm", e->d_name);
		if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) continue;
		if (read(fd, comm, sizeof comm - 1) > 0 && !strcmp(comm, "splash\n"))
			kill(atoi(e->d_name), sig);
		close(fd);
	}
	if (proc) closedir(proc);
}

/* Waits a bounded interval for the splash to release DRM master; a failure is
 * logged rather than blocking startup. */
static void take_from_splash(void)
{
	Uint32 t0 = SDL_GetTicks();

	signal_splash(SIGUSR1);
	while (drm_fd >= 0 && ioctl(drm_fd, PX_DRM_IOCTL_SET_MASTER, 0) != 0 &&
	       SDL_GetTicks() - t0 < 300)
		SDL_Delay(1);
	fprintf(stderr, "video: took the display from the splash in %u ms\n",
	        (unsigned)(SDL_GetTicks() - t0));
	/* On the kernel's clock, beside the splash's "panel lit", so the boot
	 * from power to shelf reads off one log. */
	{
		struct timespec now;
		char line[64];
		int fd = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);

		clock_gettime(CLOCK_BOOTTIME, &now);
		snprintf(line, sizeof line, "tortos: first frame at %.3f s\n",
		         now.tv_sec + now.tv_nsec / 1e9);
		if (fd >= 0) {
			if (write(fd, line, strlen(line)) < 0) { /* not fatal */ }
			close(fd);
		}
	}
}

static int hdmi_cable(void)
{
	static arcs_cable cable = ARCS_CABLE_INIT;

	return arcs_cable_step(&cable, arcs_hdmi_status(), SDL_GetTicks());
}

/* The paused screen, on HDMI with a border, drawn whole under TortOS's 4:3 picture
 * and dimmed as the in-game menu dims (185 of 255), so the border shows beside it. */
static SDL_Texture *pause_sides;

void plat_pause_sides(const char *path)
{
	SDL_Surface *sf;

	if (pause_sides) SDL_DestroyTexture(pause_sides);
	pause_sides = NULL;
	if (!path || !on_hdmi || !(sf = IMG_Load(path))) return;
	if (sf->w * 3 > sf->h * 4)
		pause_sides = SDL_CreateTextureFromSurface(ren, sf);
	SDL_FreeSurface(sf);
}

/* Scaled to 640x480 and turned clockwise on the panel; on HDMI, drawn unturned
 * inside hdmi_frame's 4:3 rectangle. */
static void show_screen(void)
{
	SDL_SetRenderTarget(ren, NULL);
	SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
	SDL_RenderClear(ren);
	if (pause_sides) {
		SDL_RenderCopy(ren, pause_sides, NULL, NULL);
		SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
		SDL_SetRenderDrawColor(ren, 0, 0, 0, 185);
		SDL_RenderFillRect(ren, NULL);
	}
	SDL_RenderCopyEx(ren, screen_tex, NULL, &pic, pic_turn, NULL, SDL_FLIP_NONE);
	SDL_RenderPresent(ren);
	SDL_SetRenderTarget(ren, screen_tex);
}

/* The caller's draw color is restored. The first frame is presented twice
 * because SDL can lose the first splash-handover frame; the splash stops
 * afterward, so SDL cannot restore its logo at exit. */
void plat_present(void)
{
	static bool shown;
	Uint8 r, g, b, a;

	SDL_GetRenderDrawColor(ren, &r, &g, &b, &a);
	if (!shown) {
		take_from_splash();
		show_screen();
		show_screen();
		signal_splash(SIGTERM);
		shown = true;
	} else {
		show_screen();
	}
	if (moved_at) {
		fprintf(stderr, "video: on the %s %u ms after the cable changed\n",
		        on_hdmi ? "HDMI" : "panel", (unsigned)(SDL_GetTicks() - moved_at));
		moved_at = 0;
	}
	SDL_SetRenderDrawColor(ren, r, g, b, a);
}

/* Cable changes relative to the last initialized display, an unusable HDMI
 * connection included. The request stays pending until display initialization
 * records the new state. */
bool plat_display_changed(void)
{
	int st = hdmi_cable();

	if (hdmi_mode_moved) {
		if (!moved_at) {
			moved_at = SDL_GetTicks();
			fprintf(stderr, "video: HDMI mode changed; building the screen again\n");
		}
		return true;
	}
	if (st < 0 || st == hdmi_seen) return false;
	if (!moved_at) {
		moved_at = SDL_GetTicks();
		fprintf(stderr, "video: HDMI %s; building the screen again\n",
		        st ? "connected" : "disconnected");
	}
	return true;
}

void plat_draw_to_screen(void) { SDL_SetRenderTarget(ren, screen_tex); }

/* The connector's modes, fed to arcs_hdmi_pick, shared with Diatom */
static int hdmi_pick(const struct drm_mode_modeinfo *m, int n, int want_w, int want_h)
{
	arcs_mode list[128];
	int i;

	if (n > 128) n = 128;
	for (i = 0; i < n; i++)
		list[i] = (arcs_mode){ m[i].hdisplay, m[i].vdisplay,
		                       arcs_mode_mhz(m[i].clock, m[i].htotal, m[i].vtotal),
		                       (m[i].flags & DRM_MODE_FLAG_INTERLACE) != 0,
		                       (m[i].type & DRM_MODE_TYPE_PREFERRED) != 0 };
	return arcs_hdmi_pick(list, n, want_w, want_h);
}

/* The connected HDMI display's index and selected size, or -1. DRM connectors
 * with modes are counted in SDL KMSDRM order; querying needs no DRM master. */
static int hdmi_find(int *w, int *h)
{
	struct drm_mode_card_res res = { 0 };
	uint32_t ids[16];
	char path[128];
	FILE *f;
	int want_w = 1280, want_h = 720, fd, i, n = 0, found = -1;

	snprintf(path, sizeof path, "%s/hdmi-mode", P_USERDATA);
	if ((f = fopen(path, "r"))) {
		int a, b;

		if (fscanf(f, "%dx%d", &a, &b) == 2 && a > 0 && b > 0) { want_w = a; want_h = b; }
		fclose(f);
	}

	if ((fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC)) < 0) return -1;
	if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) != 0 || res.count_connectors > 16) {
		close(fd);
		return -1;
	}
	res = (struct drm_mode_card_res){ .connector_id_ptr = (uintptr_t)ids,
	                                  .count_connectors = res.count_connectors };
	if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) != 0) { close(fd); return -1; }

	for (i = 0; i < (int)res.count_connectors && found < 0; i++) {
		struct drm_mode_get_connector c = { .connector_id = ids[i] };
		struct drm_mode_modeinfo modes[64];
		int k;

		/* No modes asked for: the kernel probes the connector first. */
		if (ioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &c) != 0) continue;
		if (c.connection != 1 || !c.count_modes) continue;   /* 1: connected */
		if (c.connector_type == DRM_MODE_CONNECTOR_HDMIA && c.count_modes <= 64) {
			c = (struct drm_mode_get_connector){ .connector_id = ids[i],
			                                     .modes_ptr = (uintptr_t)modes,
			                                     .count_modes = c.count_modes };
			if (ioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &c) == 0 && c.count_modes) {
				k = hdmi_pick(modes, (int)c.count_modes, want_w, want_h);
				*w = modes[k].hdisplay;
				*h = modes[k].vdisplay;
				found = n;
			}
		}
		n++;
	}
	close(fd);
	return found;
}

/* The largest 4:3 frame in the mode, centered: 960x720 in 1280x720, 1440x1080
 * in 1920x1080, black either side. */
static SDL_Rect hdmi_frame(int w, int h)
{
	SDL_Rect r = { 0, 0, w, h };

	if (w * 3 > h * 4) r.w = h * 4 / 3;
	else               r.h = w * 3 / 4;
	r.x = (w - r.w) / 2;
	r.y = (h - r.h) / 2;
	return r;
}

bool plat_video_init(void)
{
	SDL_DisplayMode mode;
	SDL_SysWMinfo info;
	SDL_RendererInfo ri;
	int display = -1, hdmi_w = 0, hdmi_h = 0;

	/* Linear, so the scale from 1024x768 to 640x480 is smooth rather than
	 * dropping every third line. */
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
	SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
	/* The boot animation holds the display until the first present; see
	 * take_from_splash. */
	SDL_SetHint(SDL_HINT_KMSDRM_REQUIRE_DRM_MASTER, "0");
	if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
		fprintf(stderr, "video init: %s\n", SDL_GetError());
		return false;
	}
	hdmi_seen = hdmi_cable();
	hdmi_mode_moved = false;
	display = hdmi_find(&hdmi_w, &hdmi_h);
	{
		FILE *f = fopen("/sys/class/drm/card0-HDMI-A-1/modes", "r");
		char line[32];
		bool has720 = false, has1080 = false;

		while (f && fgets(line, sizeof line, f)) {
			if (!strncmp(line, "1280x720", 8)) has720 = true;
			if (!strncmp(line, "1920x1080", 9)) has1080 = true;
		}
		if (f) fclose(f);
		hdmi_both = has720 && has1080;
	}
	if (display >= SDL_GetNumVideoDisplays()) {
		fprintf(stderr, "video: HDMI is display %d of %d to SDL; on the panel\n",
		        display, SDL_GetNumVideoDisplays());
		display = -1;
	}
	/* Back from HDMI (a game run without the resident, the cable out
	 * meanwhile): the panel lights again. */
	if (on_hdmi && display < 0) { on_hdmi = false; plat_backlight(true); }
	on_hdmi = display >= 0;
	if (on_hdmi) {
		/* A fullscreen window takes the display's mode closest to its size. */
		panel_w = hdmi_w;
		panel_h = hdmi_h;
		pic = hdmi_frame(panel_w, panel_h);
		pic_turn = 0;
	} else {
		/* The panel, display 0: the DSI connector comes before HDMI. */
		if (SDL_GetDesktopDisplayMode(0, &mode) != 0) {
			fprintf(stderr, "display mode: %s\n", SDL_GetError());
			return false;
		}
		display = 0;
		panel_w = mode.w;
		panel_h = mode.h;
		pic = (SDL_Rect){ (panel_w - 640) / 2, (panel_h - 480) / 2, 640, 480 };
		pic_turn = 90;
	}
	win = SDL_CreateWindow("TortOS", SDL_WINDOWPOS_UNDEFINED_DISPLAY(display),
	                       SDL_WINDOWPOS_UNDEFINED_DISPLAY(display), panel_w, panel_h,
	                       SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_SHOWN);
	if (!win) {
		fprintf(stderr, "window: %s\n", SDL_GetError());
		return false;
	}
	/* Request 60 Hz explicitly; SDL's size-only selection can
	 * choose a slower timing that diatom then inherits. */
	if (on_hdmi) {
		SDL_DisplayMode want = { 0, hdmi_w, hdmi_h, 60, NULL };

		if (SDL_SetWindowDisplayMode(win, &want) != 0)
			fprintf(stderr, "video: HDMI mode: %s\n", SDL_GetError());
		if (SDL_GetWindowDisplayMode(win, &want) == 0)
			fprintf(stderr, "video: HDMI %dx%d at %d Hz\n", want.w, want.h, want.refresh_rate);
	}
	/* On HDMI the panel goes dark; the brightness is kept for its return. */
	if (on_hdmi) plat_backlight(false);
	/* KMS draws a pointer unless told not to. */
	SDL_ShowCursor(SDL_DISABLE);
	ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (!ren) {
		fprintf(stderr, "renderer: %s\n", SDL_GetError());
		return false;
	}
	screen_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
	                               TORTOS_SCREEN_W, TORTOS_SCREEN_H);
	if (!screen_tex) {
		fprintf(stderr, "screen texture: %s\n", SDL_GetError());
		return false;
	}
	SDL_SetRenderTarget(ren, screen_tex);
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

	SDL_VERSION(&info.version);
	if (SDL_GetWindowWMInfo(win, &info) && info.subsystem == SDL_SYSWM_KMSDRM)
		drm_fd = info.info.kmsdrm.drm_fd;
	else
		fprintf(stderr, "video: no DRM handle; games cannot take the display\n");

	if (SDL_GetRendererInfo(ren, &ri) == 0)
		fprintf(stderr, "renderer: %s, driver: %s, vsync %s, %s %dx%d, picture %dx%d at %d,%d\n",
		        ri.name, SDL_GetCurrentVideoDriver(),
		        (ri.flags & SDL_RENDERER_PRESENTVSYNC) ? "granted" : "DECLINED (requested)",
		        on_hdmi ? "HDMI" : "panel", panel_w, panel_h, pic.w, pic.h, pic.x, pic.y);
	return true;
}

void plat_video_quit(void)
{
	if (screen_tex) { SDL_DestroyTexture(screen_tex); screen_tex = NULL; }
	/* And the HDMI border around the in-game menu, a texture of this
	 * renderer like the screen's */
	if (pause_sides) { SDL_DestroyTexture(pause_sides); pause_sides = NULL; }
	if (ren) { SDL_DestroyRenderer(ren); ren = NULL; }
	if (win) { SDL_DestroyWindow(win); win = NULL; }
	drm_fd = -1;
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

/* Diatom is about to present: it cannot while this process holds master. */
void device_display_release(void)
{
	if (drm_fd >= 0) ioctl(drm_fd, PX_DRM_IOCTL_DROP_MASTER, 0);
}

/* Diatom has given the display back (it drops master before PAUSED and EXIT).
 * The next plat_present flips onto the CRTC Diatom left lit. A Diatom that
 * crashed drops nothing: master is free only once the kernel has closed its
 * files, which can come after its exit is seen, so the call is retried for
 * up to two seconds: after a single failed try every flip is refused, and
 * the screen stays black. */
void device_display_take(void)
{
	int tries;
	if (drm_fd < 0)
		return;
	for (tries = 0; tries < 100; tries++) {
		if (ioctl(drm_fd, PX_DRM_IOCTL_SET_MASTER, 0) == 0) {
			if (tries)
				fprintf(stderr, "video: display taken back after %d ms\n", tries * 20);
			return;
		}
		usleep(20000);
	}
	fprintf(stderr, "video: could not take the display back\n");
}

/* ---- input ----------------------------------------------------------------- */

#define BITS_PER_LONG   (8 * (int)sizeof(long))
#define NLONGS(max)     (((max) + BITS_PER_LONG) / BITS_PER_LONG)
#define BIT_IS_SET(a,b) (((a)[(b) / BITS_PER_LONG] >> ((b) % BITS_PER_LONG)) & 1UL)

static int fd_pad = -1;     /* "rg_arc_joypad": the face, d-pad, shoulders, MODE */
static int fd_keys = -1;    /* "gpio-keys-vol": volume */
static int fd_power = -1;   /* "rk805 pwrkey" */
static int jack_fd = -1;    /* "rk817_ext Headphones": the jack switch, for the settings */
static int dbg_input;

/* Measured kernel codes for the printed button labels: A/B/X/Y =
 * 305/304/307/308. MODE acts as FUNCTION; unused game-only keys are omitted. */
static const struct { int code; in_button b; } keymap[] = {
	{ BTN_DPAD_UP, IN_UP },       { BTN_DPAD_DOWN, IN_DOWN },
	{ BTN_DPAD_LEFT, IN_LEFT },   { BTN_DPAD_RIGHT, IN_RIGHT },
	{ BTN_EAST, IN_ACCEPT },      { BTN_SOUTH, IN_BACK },
	{ BTN_NORTH, IN_X },          { BTN_WEST, IN_Y },
	{ BTN_TL, IN_L1 },            { BTN_TR, IN_R1 },
	{ BTN_SELECT, IN_SELECT },    { BTN_START, IN_START },
};
#define CODE_FUNCTION BTN_MODE

/* One scan of the input nodes keeps the matching descriptors, found by
 * identity, not event number; repeated evdev closes add startup latency. */
static void input_scan(void)
{
	unsigned long keys[NLONGS(KEY_MAX)], sw[NLONGS(SW_MAX)];
	char name[64];
	char path[32];
	int i, fd;

	for (i = 0; i < 32; i++) {
		bool kept = true;

		snprintf(path, sizeof path, "/dev/input/event%d", i);
		if ((fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC)) < 0) continue;
		memset(keys, 0, sizeof keys);
		memset(sw, 0, sizeof sw);
		ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
		ioctl(fd, EVIOCGBIT(EV_SW, sizeof sw), sw);
		/* Built-in devices match by name, so an external
		 * controller cannot take their slots at boot. */
		memset(name, 0, sizeof name);
		ioctl(fd, EVIOCGNAME(sizeof name - 1), name);
		if      (fd_pad < 0   && BIT_IS_SET(keys, BTN_SOUTH) &&
		         !strcmp(name, "rg_arc_joypad"))                       fd_pad = fd;
		else if (fd_keys < 0  && BIT_IS_SET(keys, KEY_VOLUMEUP) &&
		         !strcmp(name, "gpio-keys-vol"))                       fd_keys = fd;
		else if (fd_power < 0 && BIT_IS_SET(keys, KEY_POWER) &&
		         !strcmp(name, "rk805 pwrkey"))                        fd_power = fd;
		else if (jack_fd < 0  && BIT_IS_SET(sw, SW_HEADPHONE_INSERT) &&
		         !strcmp(name, "rk817_ext Headphones"))   jack_fd = fd;
		else kept = false;
		if (!kept) close(fd);
	}
}

bool plat_input_init(void)
{
	char marker[512];

	snprintf(marker, sizeof marker, "%s/.input_debug", P_ROOT);
	dbg_input = getenv("TORTOS_INPUT_DEBUG") != NULL || access(marker, F_OK) == 0;
	if (fd_pad < 0 || fd_keys < 0 || fd_power < 0) input_scan();
	if (fd_pad < 0)   fprintf(stderr, "input: no gamepad found\n");
	if (fd_keys < 0)  fprintf(stderr, "input: no volume keys found\n");
	if (fd_power < 0) fprintf(stderr, "input: no power key found\n");
	return true;
}

static void drain(int fd)
{
	struct input_event ev;

	while (fd >= 0 && read(fd, &ev, sizeof ev) == (ssize_t)sizeof ev) { }
}

/* Discards everything that queued up while a game owned the screen */
void plat_input_flush(void)
{
	SDL_Event e;

	SDL_PumpEvents();
	while (SDL_PollEvent(&e)) { }
	drain(fd_pad);
	drain(fd_keys);
	drain(fd_power);
	pads_flush();       /* And the external pads' */
}

/* Drains existing kernel events without a startup delay; no intermediary input
 * daemon needs settling. */
void plat_input_settle(in_state *st)
{
	plat_input_flush();
	memset(st, 0, sizeof *st);
}

/* The descriptors stay open: they are display-independent. */
void plat_input_quit(void) { }

/* FUNCTION opens MENU on release unless used with a volume key. While held,
 * volume keys control brightness; both brightness keys retain the existing
 * pocket-lock behavior. */
static bool fn_down;            /* FUNCTION is held */
static bool fn_chorded;         /* and a volume key was used under it */
static bool menu_release_next;  /* a MENU tap reported last poll ends this one */
static in_button vol_as[2] = { IN_NONE, IN_NONE };  /* what each volume key went down as */

/* ---- the games' buttons ---------------------------------------------------- */

/* Each system and core's map of the ARC's buttons: src/rikugame_core_profiles.c
 * (input maps), behind plat_input_map below. */

/* The Looks (diatom's port/arcs.c draws them; settings in library.db): its own,
 * then any shader files for trying on the card, by their file names, in order. */
#define LOOKS_DIR "/mnt/SDCARD/.userdata/arcs/looks"
#define LOOKS_MAX 64

static int look_cmp(const void *a, const void *b)
{
	const char *x = ((const plat_look *)a)->label, *y = ((const plat_look *)b)->label;

	/* Sharp.glsl belongs with the two built in, ahead of anything else on the card */
	if (!strcmp(x, "Sharp") != !strcmp(y, "Sharp")) return strcmp(x, "Sharp") ? 1 : -1;
	return strcmp(x, y);
}

/* Handhelds default to Sharp and consoles to Smooth, and to Smooth too when
 * Sharp.glsl is missing; saved choices win. */
int plat_look_default(const char *tag)
{
	static const char *const handheld[] = { "GB", "GBC", "GBA", "GG", "NGP", "NGPC" };
	int n, i, k;
	const plat_look *l = plat_looks(&n);

	for (i = 0; i < (int)(sizeof handheld / sizeof handheld[0]); i++) {
		if (strcmp(tag, handheld[i])) continue;
		for (k = 0; k < n; k++)
			if (!strcmp(l[k].name, "file:Sharp")) return k;
		break;
	}
	return 1;
}

/* 1:1 on this panel: a Game Boy is 7.5% of it, a NES 19%. */
bool plat_dmode_hidden(const char *name)
{
	return !strcmp(name, "native");
}

const plat_look *plat_looks(int *count)
{
	static plat_look looks[LOOKS_MAX] = {
		{ "nearest",     "Raw"    },
		{ "smooth",      "Smooth" },
	};
	static char names[LOOKS_MAX][48], labels[LOOKS_MAX][48];
	static int n;

	if (!n) {
		DIR *d = opendir(LOOKS_DIR);
		struct dirent *e;

		n = 2;
		while (d && (e = readdir(d)) && n < LOOKS_MAX) {
			size_t len = strlen(e->d_name);

			if (len < 6 || len - 5 >= 40 || strcmp(e->d_name + len - 5, ".glsl")) continue;
			snprintf(labels[n], sizeof labels[n], "%.*s", (int)(len - 5), e->d_name);
			snprintf(names[n], sizeof names[n], "file:%s", labels[n]);
			looks[n].name = names[n];
			looks[n].label = labels[n];
			n++;
		}
		if (d) closedir(d);
		qsort(looks + 2, (size_t)(n - 2), sizeof looks[0], look_cmp);
	}
	*count = n;
	return looks;
}

/* The in-game Options and the 4-Player Adapter, each core's, are in
 * src/rikugame_core_profiles.c: these hand its tables to the launcher. */
const plat_opt *plat_pad_options(const char *tag, const char *core, int *count)
{
	return rg_core_adapters(tag, core, count);
}

const plat_opt *plat_options(const char *tag, const char *core, int *count)
{
	return rg_core_options(tag, core, count);
}

/* Display settings kept per output (src/rikugame_output.h). On
 * HDMI, Scaling, Shader and the Display screen's core options have values
 * of their own, under "hdmi.<key>"; the panel's stay as they were. Which
 * options those are, and HDMI's presets, are rikugame_core_profiles.c's. */
bool plat_output_key(char *key, size_t n)
{
	const char *dot;
	char k[160];

	if (!on_hdmi) return false;
	if (strncmp(key, "display.", 8) && strncmp(key, "look.", 5)) {
		/* coreopt.<TAG>.<option>, not a global (coreopt..<option>) */
		if (strncmp(key, "coreopt.", 8) || key[8] == '.' ||
		    !(dot = strchr(key + 8, '.')) || !rg_core_output_option(dot + 1)) return false;
	}
	if (snprintf(k, sizeof k, "hdmi.%s", key) >= (int)sizeof k || strlen(k) >= n) return false;
	snprintf(key, n, "%s", k);
	return true;
}

bool plat_output_default(const char *key, char *out, size_t n)
{
	const rg_core_preset *pr;
	const char *dot;
	int i, np;

	if (!on_hdmi) return false;
	if (!strncmp(key, "display.", 8)) {
		snprintf(out, n, "%s", rg_core_handheld(key + 8) ? "integer" : "aspect");
		return true;
	}
	if (!strncmp(key, "look.", 5)) {
		snprintf(out, n, "%s", rg_core_handheld(key + 5) ? "file:LCD Grid" : "file:Scanlines");
		return true;
	}
	if (strncmp(key, "coreopt.", 8) || !(dot = strchr(key + 8, '.'))) return false;
	np = rg_core_hdmi_presets(&pr);
	for (i = 0; i < np; i++)
		if (strlen(pr[i].tag) == (size_t)(dot - (key + 8)) &&
		    !strncmp(pr[i].tag, key + 8, (size_t)(dot - (key + 8))) &&
		    !strcmp(pr[i].key, dot + 1)) {
			snprintf(out, n, "%s", pr[i].value);
			return true;
		}
	return false;
}

/* The list sent at launch, on HDMI: the TV's own choices, then the presets
 * not yet changed there, each with the options its value sets beside it */
static bool out_row(const char *key, const char *value, void *ctx)
{
	const char *rest = key + strlen("hdmi.coreopt."), *dot = strchr(rest, '.');
	char tag[8], kv[192];

	(void)ctx;
	if (!dot || dot == rest || (size_t)(dot - rest) >= sizeof tag) return true;
	snprintf(tag, sizeof tag, "%.*s", (int)(dot - rest), rest);
	if (snprintf(kv, sizeof kv, "%s=%s", dot + 1, value) < (int)sizeof kv)
		((void (*)(const char *, const char *))ctx)(tag, kv);
	return true;
}

/* The 4-Player Adapter's Auto. A game's CRC32 looked up in
 * res/multitap/<TAG>.txt (CRC, tab, adapter, tab, name), as the game starts.
 * Zipped, the CRC is the zip's own for its first file; loose, it is computed,
 * past a 512-byte copier header (a size 512 over a whole KB). */
static char mt_tag[8];
static char mt_adapter[8];   /* "on", "team", "ea", or "": not listed */

static uint32_t mt_crc32(uint32_t c, const unsigned char *p, size_t n)
{
	static uint32_t t[256];
	size_t i;
	int k;

	if (!t[1])
		for (i = 0; i < 256; i++) {
			uint32_t r = (uint32_t)i;

			for (k = 0; k < 8; k++) r = r & 1 ? 0xEDB88320u ^ (r >> 1) : r >> 1;
			t[i] = r;
		}
	c = ~c;
	for (i = 0; i < n; i++) c = t[(c ^ p[i]) & 0xFF] ^ (c >> 8);
	return ~c;
}

static unsigned rd16(const unsigned char *p) { return p[0] | p[1] << 8; }
static uint32_t rd32(const unsigned char *p)
{
	return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static bool mt_rom_crc(const char *rom, uint32_t *crc)
{
	size_t len = strlen(rom);
	unsigned char buf[65536];
	FILE *f = fopen(rom, "rb");
	long size;
	bool ok = false;

	if (!f) return false;
	fseek(f, 0, SEEK_END);
	size = ftell(f);
	if (len > 4 && !strcasecmp(rom + len - 4, ".zip")) {
		/* The end of central directory record, in the last 64 KB, then the
		 * first file's entry in the central directory */
		long tail = size < (long)sizeof buf ? size : (long)sizeof buf, i;

		fseek(f, size - tail, SEEK_SET);
		if (fread(buf, 1, (size_t)tail, f) == (size_t)tail)
			for (i = tail - 22; i >= 0; i--)
				if (rd32(buf + i) == 0x06054b50u) {
					long cd = (long)rd32(buf + i + 16);
					unsigned ents = rd16(buf + i + 10), e;

					for (e = 0; e < ents && fseek(f, cd, SEEK_SET) == 0 &&
					     fread(buf, 1, 46, f) == 46 && rd32(buf) == 0x02014b50u; e++) {
						unsigned nl = rd16(buf + 28), xl = rd16(buf + 30), cl = rd16(buf + 32);
						char name[256];
						uint32_t c = rd32(buf + 16);

						if (nl < sizeof name && fread(name, 1, nl, f) == nl && nl &&
						    name[nl - 1] != '/') {
							*crc = c;
							ok = true;
							break;
						}
						cd += 46 + nl + xl + cl;
					}
					break;
				}
	} else {
		uint32_t c = 0;
		size_t n;

		fseek(f, size % 1024 == 512 ? 512 : 0, SEEK_SET);
		while ((n = fread(buf, 1, sizeof buf, f)) > 0) c = mt_crc32(c, buf, n);
		*crc = c;
		ok = true;
	}
	fclose(f);
	return ok;
}

/* The release feed has no ARC-S images */
bool plat_system_update(void) { return false; }

/* "Ext. Cont. Joins As", kept on the device and told to diatom's port by
 * PADS_FIRST (arcs_pads_rules.h), which it reads at its first game and once a
 * second after */

int plat_pads_first(void)
{
	char v[8] = "1";

	db_get_str(db_dev(), "pads.first", v, sizeof v, NULL);
	return pads_rule_first(v);
}

static void pads_first_tell(int player)
{
	arcs_write_whole(PADS_FIRST, player == 2 ? "2\n" : "1\n");
}

void plat_pads_first_set(int player)
{
	db_set_str(db_dev(), "pads.first", player == 2 ? "2" : "1");
	pads_first_tell(player == 2 ? 2 : 1);
}

/* The 6-Button Pad's Auto: a PC Engine HuCard by CRC32 in res/pad6/PCE.txt,
 * a CD by name in res/pad6/PCECD.txt, both compared up to the first " ("
 * so tags and renames don't matter there; a file with no tag, up to its
 * extension. */
static char p6_tag[8];
static bool p6_listed;

static size_t title_len(const char *s)
{
	const char *p = strstr(s, " (");

	return p ? (size_t)(p - s) : strcspn(s, "\n");
}

static bool p6_lookup(const char *tag, const char *rom)
{
	char path[160], line[192];
	const char *name = strrchr(rom, '/');
	bool cd = !strcmp(tag, "PCECD"), hit = false;
	uint32_t crc = 0;
	size_t n;
	FILE *f;

	name = name ? name + 1 : rom;
	n = title_len(name);
	if (!strstr(name, " (") && strrchr(name, '.') > name) n = (size_t)(strrchr(name, '.') - name);
	if (!cd && !mt_rom_crc(rom, &crc)) return false;
	snprintf(path, sizeof path, "%s/res/pad6/%s.txt", P_ROOT, cd ? "PCECD" : "PCE");
	if (!(f = fopen(path, "r"))) return false;
	while (!hit && fgets(line, sizeof line, f)) {
		if (line[0] == '#' || line[0] == '\n') continue;
		hit = cd ? title_len(line) == n && !strncmp(line, name, n)
		         : strtoul(line, NULL, 16) == crc;
	}
	fclose(f);
	return hit;
}

/* Whether the game starting gets the 6-button pad: the row's choice, or on
 * Auto the listing */
static bool p6_on(void)
{
	char key[64], val[8] = "auto";

	if (!p6_tag[0]) return false;
	snprintf(key, sizeof key, "coreopt.%s.rikugame_pce_pad", p6_tag);
	db_get_str(db_lib(), key, val, sizeof val, "auto");   /* never set: Auto */
	return !strcmp(val, "6") || (!strcmp(val, "auto") && p6_listed);
}

/* The CPU governor: performance while a Saturn game runs, else ondemand as
 * plastron's S01governor sets it (rechecked every 50 ms, raised at 80% busy).
 * Yabanjin's threads keep each core under 80% busy, so ondemand held it near
 * 1.1-1.2 GHz: on performance, paced headless runs had a third (Burning
 * Rangers) to half (Panzer Dragoon Saga) of the frames over 16.7 ms, at
 * 5-8 C more; schedutil and ondemand at 50% did no better than ondemand. The
 * thermal trips from 70 C still cap the clock. */
static void governor_set(bool performance)
{
	static const char gov[] = "/sys/devices/system/cpu/cpufreq/policy0/scaling_governor";
	static const char od[] = "/sys/devices/system/cpu/cpufreq/ondemand";
	char path[96];
	FILE *f;

	if (!(f = fopen(gov, "w"))) return;
	fputs(performance ? "performance" : "ondemand", f);
	fclose(f);
	if (performance) return;
	snprintf(path, sizeof path, "%s/sampling_rate", od);
	if ((f = fopen(path, "w"))) { fputs("50000", f); fclose(f); }
	snprintf(path, sizeof path, "%s/up_threshold", od);
	if ((f = fopen(path, "w"))) { fputs("80", f); fclose(f); }
}

void plat_game_ended(void)
{
	governor_set(false);
}

/* A launcher started again after it went during a Saturn game finds
 * performance still set. Not at boot, where plastron's S01governor holds
 * performance until the splash ends, 20 s at most. */
static void governor_restore(void)
{
	FILE *f = fopen("/proc/uptime", "r");
	double up = 0;

	if (!f) return;
	if (fscanf(f, "%lf", &up) != 1) up = 0;
	fclose(f);
	if (up > 25) governor_set(false);
}

/* The performance overlay's level and recording, and the game's name for a
 * recording's files, for diatom's port (PERF_FILE) */
static char perf_game[160];

static void perf_tell(void)
{
	char text[200];

	snprintf(text, sizeof text, "%d %d\n%s\n", rg_perf_level(), rg_perf_record() ? 1 : 0,
	         perf_game);
	arcs_write_whole(PERF_FILE, text);
}

bool plat_perf(void) { return true; }

/* A replay asked for (REPLAY_REQUEST_FILE), looked for twice a second */
bool plat_replay_request(struct rg_replay_req *rq)
{
	static unsigned last;
	unsigned now = plat_now_ms();

	if (now - last < 500) return false;
	last = now;
	return rg_replay_take(REPLAY_REQUEST_FILE, rq);
}
void plat_perf_changed(void) { perf_tell(); }

/* The disc mark: the kind this game's core can drive, if Disc Access is on,
 * for diatom's port (DISC_FILE) */
static int disc_kind;

static void disc_tell(void)
{
	char text[8];

	snprintf(text, sizeof text, "%d\n", plat_disc_access() ? disc_kind : 0);
	arcs_write_whole(DISC_FILE, text);
}

int  plat_disc_mark(const char *tag, const char *core) { return rg_core_disc_mark(tag, core); }
bool plat_disc_access(void) { return db_get_int(db_dev(), "disc.access", 1) != 0; }

void plat_disc_access_set(bool on)
{
	db_set_int(db_dev(), "disc.access", on ? 1 : 0);
	disc_tell();
}

void plat_game_starting(const char *tag, const char *core, const char *rom)
{
	char path[160], line[192];
	uint32_t crc;
	FILE *f;

	governor_set(!strcmp(tag, "SAT") || !strcmp(tag, "STV"));
	{
		const char *base = strrchr(rom, '/');
		int n;

		base = base ? base + 1 : rom;
		n = (int)(strrchr(base, '.') ? strrchr(base, '.') - base : (long)strlen(base));
		snprintf(perf_game, sizeof perf_game, "%s %.*s", tag, n, base);
		perf_tell();
	}
	disc_kind = rg_core_disc_mark(tag, core);
	disc_tell();
	rg_discs_starting(tag, rom);   /* the disc a game on several starts on */

	pads_first_tell(plat_pads_first());   /* Before diatom's first look */
	mt_tag[0] = mt_adapter[0] = '\0';
	rg_core_adapter_auto("");
	p6_tag[0] = '\0';
	p6_listed = false;
	if (!strcmp(tag, "PCE") || !strcmp(tag, "PCECD")) {
		snprintf(p6_tag, sizeof p6_tag, "%s", tag);
		p6_listed = p6_lookup(tag, rom);
		fprintf(stderr, "pad6: %s %s\n", tag, p6_listed ? "listed" : "not listed");
	}
	rg_core_pad6_auto(p6_listed);
	if (strcmp(tag, "SFC") && strcmp(tag, "MD")) return;
	snprintf(mt_tag, sizeof mt_tag, "%s", tag);
	if (!mt_rom_crc(rom, &crc)) return;
	snprintf(path, sizeof path, "%s/res/multitap/%s.txt", P_ROOT, tag);
	if (!(f = fopen(path, "r"))) return;
	while (fgets(line, sizeof line, f)) {
		char *tab = strchr(line, '\t');

		if (line[0] == '#' || !tab || strtoul(line, NULL, 16) != crc) continue;
		snprintf(mt_adapter, sizeof mt_adapter, "%.*s", (int)strcspn(tab + 1, "\t\n"), tab + 1);
		break;
	}
	fclose(f);
	rg_core_adapter_auto(mt_adapter);
	fprintf(stderr, "multitap: %08X %s\n", crc, mt_adapter[0] ? mt_adapter : "not listed");
}

/* After the stored options, so these win: the adapter for a listed game, plain
 * pads for any other, when the system's 4-Player Adapter is on Auto */
static void mt_coreopts(void (*add)(const char *tag, const char *kv))
{
	char key[64], val[16] = "auto";
	bool snes = !strcmp(mt_tag, "SFC");

	if (!mt_tag[0]) return;
	snprintf(key, sizeof key, "coreopt.%s.%s", mt_tag, snes ? "rikugame_snes_tap" : "rikugame_md_tap");
	db_get_str(db_lib(), key, val, sizeof val, "auto");   /* never set: Auto */
	if (strcmp(val, "auto")) return;
	if (snes) {
		add(mt_tag, !strcmp(mt_adapter, "on") ? "rikugame_port1=" DEV_SNES_MULTITAP : "rikugame_port1=" DEV_JOYPAD);
	} else if (!strcmp(mt_adapter, "team")) {
		add(mt_tag, "rikugame_port0=" DEV_MD_TEAMPLAYER);
		add(mt_tag, "rikugame_port1=" DEV_JOYPAD);
	} else if (!strcmp(mt_adapter, "ea")) {
		add(mt_tag, "rikugame_port0=" DEV_MD_EA_4WAY);
		add(mt_tag, "rikugame_port1=" DEV_MD_EA_4WAY);
	} else {
		add(mt_tag, "rikugame_port0=" DEV_JOYPAD);
		add(mt_tag, "rikugame_port1=" DEV_JOYPAD);
	}
}

/* The cores' own looks, off: last of all, so that no stored row turns one on
 * under diatom's */
static void held_coreopts(void (*add)(const char *tag, const char *kv))
{
	const rg_core_preset *pr;
	char kv[192];
	int i, np = rg_core_held(&pr);

	for (i = 0; i < np; i++) {
		snprintf(kv, sizeof kv, "%s=%s", pr[i].key, pr[i].value);
		add(pr[i].tag, kv);
	}
}

void plat_output_coreopts(void (*add)(const char *tag, const char *kv))
{
	char key[160], val[64], kv[192], k[64], v[128];
	const rg_core_preset *pr;
	int i, np;

	mt_coreopts(add);   /* The adapter's Auto, on every output */
	/* And the PC Engine's pad: every player's, as the row or its Auto says */
	if (p6_tag[0]) {
		const char *m = rg_core_pad6_options(p6_on());
		char ok[64], ov[32], okv[128];

		while ((m = rg_more_next(m, ok, sizeof ok, ov, sizeof ov))) {
			snprintf(okv, sizeof okv, "%s=%s", ok, ov);
			add(p6_tag, okv);
		}
	}
	if (!on_hdmi) {
		held_coreopts(add);
		return;
	}
	db_each_prefix(db_lib(), "hdmi.coreopt.", out_row, (void *)add);
	np = rg_core_hdmi_presets(&pr);
	for (i = 0; i < np; i++) {
		const char *m;

		snprintf(key, sizeof key, "hdmi.coreopt.%s.%s", pr[i].tag, pr[i].key);
		if (db_get_str(db_lib(), key, val, sizeof val, NULL)) continue;
		snprintf(kv, sizeof kv, "%s=%s", pr[i].key, pr[i].value);
		add(pr[i].tag, kv);
		m = rg_core_value_more(pr[i].key, pr[i].value);
		while ((m = rg_more_next(m, k, sizeof k, v, sizeof v))) {
			snprintf(kv, sizeof kv, "%s=%s", k, v);
			add(pr[i].tag, kv);
		}
	}
	held_coreopts(add);
}

/* A choice saved by an earlier release under a core's own key moves, once, to
 * the row that now holds it for both editions (rg_core_choice_from), on the
 * panel and on HDMI. It replaces the default seeded there. */
#define MOVES 96
#define MOVED_KEY "rikugame.choices_moved"
static struct { char from[160], to[160], value[40]; } moves[MOVES];
static int n_moves;

static bool move_row(const char *key, const char *value, void *ctx)
{
	const char *pre = ctx, *rest = key + strlen(pre), *dot = strchr(rest, '.'), *now, *to = "";

	if (!dot || n_moves == MOVES || !(now = rg_core_choice_from(dot + 1, value, &to))) return true;
	snprintf(moves[n_moves].from, sizeof moves[0].from, "%s", key);
	snprintf(moves[n_moves].to, sizeof moves[0].to, "%s%.*s.%s", pre, (int)(dot - rest), rest, to);
	snprintf(moves[n_moves].value, sizeof moves[0].value, "%s", now);
	n_moves++;
	return true;
}

static void choices_move(void)
{
	int i;

	if (db_get_int(db_lib(), MOVED_KEY, 0)) return;
	n_moves = 0;
	db_each_prefix(db_lib(), "coreopt.", move_row, (void *)"coreopt.");
	db_each_prefix(db_lib(), "hdmi.coreopt.", move_row, (void *)"hdmi.coreopt.");
	for (i = 0; i < n_moves; i++) {
		db_set_str(db_lib(), moves[i].to, moves[i].value);
		if (strcmp(moves[i].from, moves[i].to)) db_del(db_lib(), moves[i].from);
	}
	db_set_int(db_lib(), MOVED_KEY, 1);
	if (n_moves) plat_coreopts_changed();
}

/* What a saved preset sets with it (its value's `more`) is written again at
 * start where it differs, so a seeded or moved choice reaches both editions'
 * cores: the NES's Palette sets Nestopia's and armNES's. */
#define PRESET_ROWS 96
static struct { char key[160], more_of[64], value[64]; } preset_rows[PRESET_ROWS];
static int n_preset_rows;

static bool preset_row(const char *key, const char *value, void *ctx)
{
	const char *pre = ctx, *rest = key + strlen(pre), *dot = strchr(rest, '.');

	if (!dot || n_preset_rows == PRESET_ROWS || !rg_core_value_more(dot + 1, value)) return true;
	snprintf(preset_rows[n_preset_rows].key, sizeof preset_rows[0].key, "%s%.*s.", pre,
	         (int)(dot - rest), rest);
	snprintf(preset_rows[n_preset_rows].more_of, sizeof preset_rows[0].more_of, "%s", dot + 1);
	snprintf(preset_rows[n_preset_rows].value, sizeof preset_rows[0].value, "%s", value);
	n_preset_rows++;
	return true;
}

static void preset_sync(void)
{
	char k[64], v[128], was[128], key[240];
	bool changed = false;
	int i;

	n_preset_rows = 0;
	db_each_prefix(db_lib(), "coreopt.", preset_row, (void *)"coreopt.");
	db_each_prefix(db_lib(), "hdmi.coreopt.", preset_row, (void *)"hdmi.coreopt.");
	for (i = 0; i < n_preset_rows; i++) {
		const char *m = rg_core_value_more(preset_rows[i].more_of, preset_rows[i].value);

		while ((m = rg_more_next(m, k, sizeof k, v, sizeof v))) {
			snprintf(key, sizeof key, "%.159s%.63s", preset_rows[i].key, k);
			if (db_get_str(db_lib(), key, was, sizeof was, NULL) && !strcmp(was, v)) continue;
			db_set_str(db_lib(), key, v);
			changed = true;
		}
	}
	if (changed) plat_coreopts_changed();
}

/* Claimed players come from PADS_FILE, their connection checked
 * locally while diatom is paused. Player 1 includes built-in
 * controls. off uses bit 0 for player 1; no claims or controllers produces no
 * rows. */
static int players_read(char (*rows)[2][PLAT_PLAYER_TEXT], int max, int *off)
{
	char name[PADS_PLAYERS][PLAT_PLAYER_TEXT] = { "" }, key[PADS_KEY];
	bool there[PADS_PLAYERS] = { false }, was;
	char line[192];
	int p, n = 0, claimed = 0;
	FILE *f = fopen(PADS_FILE, "r");

	if (off) *off = 0;
	while (f && fgets(line, sizeof line, f)) {
		if (!pads_rule_status_parse(line, &p, &was, key, sizeof key)) continue;
		snprintf(name[p], PLAT_PLAYER_TEXT, "%s", pads_rule_name(key));
		there[p] = pads_has_key(key);
		if (!there[p] && off) *off |= 1 << p;
		claimed++;
	}
	if (f) fclose(f);
	if (!pads_connected() && !claimed) return 0;
	for (p = 0; p < PADS_PLAYERS; p++) {
		char what[PLAT_PLAYER_TEXT];

		if (p > 0 && !name[p][0]) continue;
		if (p == 0)
			snprintf(what, sizeof what, "Built-in%s%.40s%s", name[0][0] ? " + " : "",
			         name[0], name[0][0] && !there[0] ? " (off)" : "");
		else
			snprintf(what, sizeof what, "%.50s%s", name[p], there[p] ? "" : " (off)");
		if (rows && n < max) {
			snprintf(rows[n][0], PLAT_PLAYER_TEXT, "Player %d", p + 1);
			snprintf(rows[n][1], PLAT_PLAYER_TEXT, "%s", what);
		}
		n++;
	}
	return n;
}

int plat_players(char (*rows)[2][PLAT_PLAYER_TEXT], int max)
{
	return players_read(rows, max, NULL);
}

int plat_players_off(void)
{
	int off;

	players_read(NULL, 0, &off);
	return off;
}

/* List connected pads whose keys have no PADS_FILE claim. */
int plat_pads_unjoined(char (*names)[PLAT_PLAYER_TEXT], int max)
{
	char held[PADS_PLAYERS][PADS_KEY], line[192];
	int h = 0, k, i, n = 0, p;
	bool was;
	FILE *f = fopen(PADS_FILE, "r");

	while (f && h < PADS_PLAYERS && fgets(line, sizeof line, f))
		if (pads_rule_status_parse(line, &p, &was, held[h], sizeof held[h])) h++;
	if (f) fclose(f);
	for (k = 0; k < PADS_MAX; k++) {
		if (!g_pads.pad[k]) continue;
		for (i = 0; i < h && strcmp(held[i], g_pads.key[k]); i++) { }
		if (i < h) continue;
		if (names && n < max)
			snprintf(names[n], PLAT_PLAYER_TEXT, "%s", pads_rule_name(g_pads.key[k]));
		n++;
	}
	return n;
}

/* The pad that just went, once, as the in-game page says it: the
 * player it played as (PADS_FILE), or its name for one with no player */
bool plat_pad_gone_note(char *msg, size_t n)
{
	char line[192], key[PADS_KEY];
	FILE *f;
	int p = -1, q;
	bool was;

	if (!g_pads.gone[0]) return false;
	if ((f = fopen(PADS_FILE, "r"))) {
		while (p < 0 && fgets(line, sizeof line, f))
			if (pads_rule_status_parse(line, &q, &was, key, sizeof key) &&
			    !strcmp(key, g_pads.gone)) p = q;
		fclose(f);
	}
	if (p >= 0) snprintf(msg, n, "Player %d's controller lost connection", p + 1);
	else        snprintf(msg, n, "%s disconnected",
	                     strchr(g_pads.gone, ' ') ? pads_rule_name(g_pads.gone) : "Controller");
	g_pads.gone[0] = '\0';
	return true;
}

bool plat_pad_pressed(char *key, size_t kn, char *name, size_t nn)
{
	return pads_take_pressed(key, kn, name, nn);
}

int plat_pads_connected(void) { return pads_connected(); }

/* What diatom's port wrote when a player's pad went (PADS_LOST): the players,
 * a bit each, once */
int plat_players_lost(void)
{
	FILE *f = fopen(PADS_LOST, "r");
	int p, mask = 0;

	if (!f) return 0;
	while (fscanf(f, "%d", &p) == 1)
		if (p >= 1 && p <= PADS_PLAYERS) mask |= 1 << (p - 1);
	fclose(f);
	remove(PADS_LOST);
	return mask;
}

/* Assignments are published for diatom to take after resume, and PADS_FILE is
 * updated at once so the menu shows the change. */
void plat_players_assign(char (*keys)[PLAT_PLAYER_KEY], int n)
{
	char assign[PADS_PLAYERS * (PADS_KEY + 16)] = "", status[sizeof assign] = "";
	size_t a = 0, s = 0;
	int p;

	for (p = 0; p < n && p < PADS_PLAYERS; p++) {
		if (keys[p][0] && a < sizeof assign)
			a += (size_t)snprintf(assign + a, sizeof assign - a, "%d\t%s\n", p + 1, keys[p]);
		if (s < sizeof status)
			s += (size_t)pads_rule_status_line(status + s, sizeof status - s, p, true, keys[p]);
	}
	arcs_write_whole(PADS_ASSIGN, assign);
	arcs_write_whole(PADS_FILE, status);
}

/* diatom's port/arcs.c names the core it opened. */
bool plat_core_named(char *buf, size_t n)
{
	FILE *f = fopen(CORE_FILE, "r");
	bool ok;

	if (!f) return false;
	ok = fgets(buf, (int)n, f) != NULL;
	fclose(f);
	if (ok) buf[strcspn(buf, "\n")] = '\0';
	/* The core's commit in brackets, as TortOS's version shows its own:
	 * "Snes9x 1.63 fae2fea" reads "Snes9x 1.63 (fae2fea)" */
	if (ok) {
		char *w = strrchr(buf, ' ');
		size_t len = w ? strlen(w + 1) : 0, i;

		for (i = 0; i < len && isxdigit((unsigned char)w[1 + i]); i++) { }
		if (w && len >= 7 && i == len && strlen(buf) + 2 < n) {
			memmove(w + 2, w + 1, len + 1);
			w[1] = '(';
			strcat(buf, ")");
		}
	}
	return ok && buf[0];
}

/* diatom's port/arcs.c keeps the screen at pause, overlay and Look included. */
const char *plat_pause_screen(void)
{
	return access(PAUSE_SCREEN, R_OK) == 0 ? PAUSE_SCREEN : NULL;
}

/* Panel and HDMI overlays have separate folders and per-tag settings.
 * Sidecars define rect, opacity (default 1) and integer scaling; panel rects
 * use 640x480, HDMI rects use 1920x1080 coordinates. Both files hold: x y w
 * h opacity integer path. Width 0 keeps the default rect; -1 requests
 * whole-line scaling. No file disables the overlay. */
#define OVERLAYS_DIR "/mnt/SDCARD/Overlays"
#define OVERLAYS_MAX 128

static struct ov_list {
	char tag[16];
	char names[OVERLAYS_MAX][64];
	int  n, at;
} ov[2];                       /* [0] the panel, [1] HDMI */

static int ov_cmp(const void *a, const void *b) { return strcmp(a, b); }

/* The shelf's own overlay folder when present, otherwise its console's; the
 * choice is kept under the shelf's tag. */
static const char *overlays_folder(const char *tag, int out)
{
	static const struct { const char *tag, *folder; } share[] = {
		{ "FDS", "NES" }, { "PCECD", "PCE" }, { "SCD", "MD" }, { "32X", "MD" }, { "PS", "MD" },
		{ "ARC", "MD" }, { "SAT", "MD" },
	};
	static char own[96];
	size_t i;

	if (!strcmp(tag, "STV")) tag = "ARC";   /* ST-V shows the Arcade shelf's overlays */
	snprintf(own, sizeof own, "%s%s/%s", OVERLAYS_DIR, out ? "/HDMI" : "", tag);
	if (access(own, F_OK) == 0) return tag;
	for (i = 0; i < sizeof share / sizeof share[0]; i++)
		if (!strcmp(tag, share[i].tag)) return share[i].folder;
	return tag;
}

static void overlay_dir(const char *tag, int out, char *buf, size_t n)
{
	snprintf(buf, n, "%s%s/%s", OVERLAYS_DIR, out ? "/HDMI" : "", overlays_folder(tag, out));
}

static void overlays_read(const char *tag, int out)
{
	struct ov_list *l = &ov[out];
	char path[128], name[64] = "";
	char key[40];
	DIR *d;
	struct dirent *e;
	int i;

	if (!strcmp(l->tag, tag)) return;
	snprintf(l->tag, sizeof l->tag, "%s", tag);
	l->n = 0;
	l->at = -1;
	overlay_dir(tag, out, path, sizeof path);
	if ((d = opendir(path))) {
		while ((e = readdir(d)) && l->n < OVERLAYS_MAX) {
			size_t len = strlen(e->d_name);

			if (len < 5 || len - 4 >= sizeof l->names[0] || strcmp(e->d_name + len - 4, ".png")) continue;
			snprintf(l->names[l->n++], sizeof l->names[0], "%.*s", (int)(len - 4), e->d_name);
		}
		closedir(d);
	}
	qsort(l->names, (size_t)l->n, sizeof l->names[0], ov_cmp);
	snprintf(key, sizeof key, out ? "overlay.hdmi.%s" : "overlay.%s", tag);
	if (db_get_str(db_lib(), key, name, sizeof name, NULL)) {
		for (i = 0; i < l->n; i++)
			if (!strcmp(l->names[i], name)) l->at = i;
		return;
	}
	/* No HDMI overlay until one is chosen */
	if (out) return;
	/* Default unset systems to the first standard overlay, excluding
	 * Int., Glow and Dark Grey variants. A saved empty value means Off. */
	for (i = 0; i < l->n; i++)
		if (!strstr(l->names[i], "Int.") && !strstr(l->names[i], "Glow") &&
		    !strstr(l->names[i], "Dark Grey")) {
			l->at = i;
			break;
		}
}

const char *plat_overlay_label(const char *tag)
{
	int out = on_hdmi ? 1 : 0;

	overlays_read(tag, out);
	if (!ov[out].n) return NULL;
	return ov[out].at < 0 ? "Off" : ov[out].names[ov[out].at];
}

const char *plat_overlay_widest(const char *tag)
{
	int out = on_hdmi ? 1 : 0;
	const char *w = "Off";
	int i;

	overlays_read(tag, out);
	for (i = 0; i < ov[out].n; i++)
		if (strlen(ov[out].names[i]) > strlen(w)) w = ov[out].names[i];
	return w;
}

static void overlay_write(const char *tag, int out)
{
	const char *file = out ? BEZEL_HDMI_FILE : BEZEL_FILE;
	struct ov_list *l = &ov[out];
	char dir[128], path[224], line[64], text[512];
	FILE *f;
	int x = 0, y = 0, w = 0, h = 0, whole = 0;
	float opacity = 1.0f;

	overlays_read(tag, out);
	if (l->at < 0) {
		unlink(file);
		return;
	}
	overlay_dir(tag, out, dir, sizeof dir);
	snprintf(path, sizeof path, "%s/%s.txt", dir, l->names[l->at]);
	if ((f = fopen(path, "r"))) {
		while (fgets(line, sizeof line, f))
			if (!strncmp(line, "rect=lines", 10)) w = -1;
			else if (!strncmp(line, "scale=integer", 13)) whole = 1;
			else if (sscanf(line, "rect=%d %d %d %d", &x, &y, &w, &h) != 4)
				sscanf(line, "opacity=%f", &opacity);
		fclose(f);
	}
	snprintf(text, sizeof text, "%d %d %d %d %.3f %d %s/%s.png\n", x, y, w, h,
	         (double)opacity, whole, dir, l->names[l->at]);
	arcs_write_whole(file, text);
}

void plat_overlay_apply(const char *tag)
{
	overlay_write(tag, 0);
	overlay_write(tag, 1);
	/* Notes which output the settings just sent are for, so
	 * Diatom pauses for a resend only when the cable changes it */
	arcs_write_whole(SETTINGS_OUTPUT_FILE, on_hdmi ? "1\n" : "0\n");
}

/* Diatom's port paused the game for the cable (/tmp/arcs-output-moved,
 * written before its MENU tap). Not when a player's controller went too: then
 * the menu opens, saying whose. */
bool plat_output_paused(void)
{
	if (unlink(OUTPUT_MOVED_FILE) != 0) return false;
	return access(PADS_LOST, F_OK) != 0;
}

void plat_overlay_step(const char *tag, int d)
{
	int out = on_hdmi ? 1 : 0;
	struct ov_list *l = &ov[out];
	char key[40];

	overlays_read(tag, out);
	if (!l->n) return;
	/* Off is one more place in the round, -1 */
	l->at = (l->at + 1 + d + l->n + 1) % (l->n + 1) - 1;
	snprintf(key, sizeof key, out ? "overlay.hdmi.%s" : "overlay.%s", tag);
	db_set_str(db_lib(), key, l->at < 0 ? "" : l->names[l->at]);
	overlay_write(tag, out);
}

/* Both processes read hdmi-mode; notify paused diatom through /tmp/arcs-hdmi-
 * moved when the menu changes it. */
const char *plat_hdmi_mode_label(void)
{
	if (!on_hdmi || !hdmi_both) return NULL;
	return panel_h >= 1080 ? "1080p" : "720p";
}

void plat_hdmi_mode_step(void)
{
	char path[128];
	FILE *f;

	if (!on_hdmi || !hdmi_both) return;
	snprintf(path, sizeof path, "%s/hdmi-mode", P_USERDATA);
	if (!(f = fopen(path, "w"))) return;
	fprintf(f, "%s\n", panel_h >= 1080 ? "1280x720" : "1920x1080");
	fflush(f);
	fsync(fileno(f));
	fclose(f);
	if ((f = fopen(HDMI_MOVED_FILE, "w"))) fclose(f);
	hdmi_mode_moved = true;
}

const char *plat_input_map(const char *tag, const char *core)
{
	static char own[128];
	char key[64];

	if (!tag || !core) return NULL;
	snprintf(key, sizeof key, "map.%s.%s", tag, core);
	if (db_get_str(db_dev(), key, own, sizeof own, NULL) && own[0]) return own;
	/* The Avenue Pad 6's layout when the game starting has it */
	if (p6_tag[0] && !strcmp(tag, p6_tag) && !strcmp(core, "mednafen_supergrafx") && p6_on())
		return rg_core_pad6_map();
	return rg_core_input_map(tag, core);
}

/* No L2+R2 battery flash, the Pixel 2's ask to its gauge: the ARC-S's lights
 * are plastron's batleds', and TortOS shows the level on screen
 * (plat_battery_lights). */
static void key_event(in_state *st, const struct input_event *ev)
{
	size_t i;

	if (ev->type != EV_KEY || ev->value == 2) return;
	if (dbg_input) fprintf(stderr, "[in] code=%d val=%d\n", ev->code, ev->value);

	if (ev->code == CODE_FUNCTION) {
		if (ev->value) {
			fn_down = true;
			fn_chorded = false;
		} else {
			fn_down = false;
			if (!fn_chorded) {
				plat_set_btn(st, IN_MENU, true);
				menu_release_next = true;
			}
		}
		return;
	}
	if (ev->code == KEY_VOLUMEUP || ev->code == KEY_VOLUMEDOWN) {
		int k = ev->code == KEY_VOLUMEUP ? 0 : 1;

		if (ev->value) {
			if (fn_down) {
				vol_as[k] = k == 0 ? IN_BRIGHTUP : IN_BRIGHTDN;
				fn_chorded = true;
			} else {
				vol_as[k] = k == 0 ? IN_VOLUP : IN_VOLDN;
			}
			plat_set_btn(st, vol_as[k], true);
		} else if (vol_as[k] != IN_NONE) {
			/* Released as whatever it went down as, so letting go of
			 * FUNCTION first does not leave a brightness key stuck down. */
			plat_set_btn(st, vol_as[k], false);
			vol_as[k] = IN_NONE;
		}
		return;
	}
	if (ev->code == KEY_POWER) {
		plat_set_btn(st, IN_POWER, ev->value == 1);
		return;
	}
	for (i = 0; i < sizeof keymap / sizeof keymap[0]; i++)
		if (keymap[i].code == ev->code) {
			plat_set_btn(st, keymap[i].b, ev->value == 1);
			return;
		}
}

static void poll_fd(int fd, in_state *st)
{
	struct input_event ev;

	while (fd >= 0 && read(fd, &ev, sizeof ev) == (ssize_t)sizeof ev)
		key_event(st, &ev);
}

void plat_input_poll(in_state *st)
{
	SDL_Event e;

	memset(st->pressed, 0, sizeof st->pressed);
	if (plat_terminating()) st->quit_requested = true;
	if (menu_release_next) {
		plat_set_btn(st, IN_MENU, false);
		menu_release_next = false;
	}
	/* Whoever pumps input owns the volume; see the Brick's file. */
	plat_audio_jack_poll();
	while (SDL_PollEvent(&e))
		if (e.type == SDL_QUIT) st->quit_requested = true;
	poll_fd(fd_pad, st);
	poll_fd(fd_keys, st);
	poll_fd(fd_power, st);
	/* External pads start after the first frame, keeping SDL
	 * input discovery off the boot-critical path. */
	{
		static bool begun;
		struct input_event pe[P_N];
		int np, j;

		if (!begun) {
			begun = true;
			pads_init(NULL);
		}
		static long home_down;   /* when a pad's Home went down */

		np = pads_poll(pe, P_N);
		for (j = 0; j < np; j++) {
			/* A pad's Home let go as the pad switches off (held
			 * 10 s on a DualShock 4, 3 s on an 8BitDo) or as it goes isn't
			 * a press of MENU: the menu stays shut, and the shelf says
			 * whose went (plat_pad_gone_note) */
			if (pe[j].code == CODE_FUNCTION && pe[j].value == 1) home_down = pads_now_ms();
			if (pe[j].code == CODE_FUNCTION && pe[j].value == 0 &&
			    (g_pads.went || pads_now_ms() - home_down > 1500)) fn_chorded = true;
			key_event(st, &pe[j]);
		}
	}
	/* Until the renderer is rebuilt, synthesize B so nested screens
	 * unwind. Rebuilding loops check the display first; the keyboard
	 * handles cancellation separately because B deletes text. */
	if (plat_display_changed()) st->pressed[IN_BACK] = true;
}

bool device_power_pressed(void)
{
	struct input_event ev;
	bool pressed = false;

	while (fd_power >= 0 && read(fd_power, &ev, sizeof ev) == (ssize_t)sizeof ev)
		if (ev.type == EV_KEY && ev.code == KEY_POWER && ev.value == 1)
			pressed = true;
	return pressed;
}

/* ---- volume and brightness ------------------------------------------------- */

/* Access RK817 mixer controls by ioctl and discover the card by name; HDMI
 * may occupy card 0. */
struct px_ctl_elem_id {
	unsigned int  numid;
	int           iface;
	unsigned int  device;
	unsigned int  subdevice;
	unsigned char name[44];
	unsigned int  index;
};
struct px_aes_iec958 {
	unsigned char status[24], subcode[147], pad, dig_subframe[4];
};
struct px_ctl_elem_value {
	struct px_ctl_elem_id id;
	unsigned int indirect: 1;
	union {
		union { long value[128]; long *value_ptr; } integer;
		union { long long value[64]; long long *value_ptr; } integer64;
		union { unsigned int item[128]; unsigned int *item_ptr; } enumerated;
		union { unsigned char data[512]; unsigned char *data_ptr; } bytes;
		struct px_aes_iec958 iec958;
	} value;
	unsigned char reserved[128];
};
#define PX_CTL_ELEM_WRITE _IOWR('U', 0x13, struct px_ctl_elem_value)
/* For adding HDMI's volume control, as the Pixel 2's file adds its USB one */
struct px_ctl_elem_info {
	struct px_ctl_elem_id id;
	int           type;
	unsigned int  access;
	unsigned int  count;
	int           owner;
	union {
		struct { long min, max, step; } integer;
		unsigned char reserved[128];
	} value;
	unsigned char reserved[64];
};
#define PX_CTL_ELEM_INFO  _IOWR('U', 0x11, struct px_ctl_elem_info)
#define PX_CTL_ELEM_ADD   _IOWR('U', 0x17, struct px_ctl_elem_info)
#define PX_CTL_TLV_WRITE  _IOWR('U', 0x1b, unsigned int[2])
#define PX_CTL_ELEM_UNLOCK _IOW('U', 0x15, struct px_ctl_elem_id)


/* RK817 volume is non-inverted: raw 255 is 0 dB; raw 0 is minimum gain and
 * acts as mute. jackswitch selects speaker or headphones. The windows are in
 * arcs_shared.h. */
#define GAIN_CTL      "Master Playback Volume"
#define GAIN_RAW_MAX  255
#define VOL_MAX       PLAT_VOL_MAX

/* HDMI_CTL is a software volume on the RK817's card, ahead of pcm.hdmi, as the
 * HDMI card has no mixer. Its range matches asound.conf's min_dB: -95.625 to
 * 0 dB in 0.375 dB steps. */
#define HDMI_RAW_MAX    255
#define HDMI_DB_MIN     (-9562)  /* hundredths of a dB, as alsa-lib rounds -95.625 */
#define HDMI_DB_STEP    37       /* and 0.375 */

/* Backlight range is 0-255; 0 is off. The rungs are in arcs_shared.h. */
#define BACKLIGHT       "/sys/class/backlight/backlight/brightness"
#define BACKLIGHT_POWER "/sys/class/backlight/backlight/bl_power"
#define BRIGHT_MAX ((int)(sizeof bright_ladder / sizeof bright_ladder[0]) - 1)
_Static_assert(BRIGHT_MAX == PLAT_BRIGHT_MAX, "bright_ladder vs PLAT_BRIGHT_MAX");

static int mixer_fd = -1;
static int cur_vol = -1, cur_bright = -1;
/* Output order: USB DAC, wired headphones, capable HDMI, then speaker. out_was
 * records the last applied output; -1 forces refresh after a game. */
enum { OUT_SPK, OUT_HP, OUT_HDMI, OUT_USB };
static int out_was = -1;
/* The speaker's, the headphones' and HDMI's own levels, -1 if not known yet;
 * cur_vol is the one of the output in use */
static int vol_spk = -1, vol_hp = -1, vol_hdmi = -1, vol_usb = -1;

static int clampi(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

static void write_file(const char *path, const char *text)
{
	int fd = open(path, O_WRONLY | O_CLOEXEC);

	if (fd < 0) return;
	if (write(fd, text, strlen(text)) < 0) { /* best effort */ }
	close(fd);
}

static int read_int(const char *path)
{
	char buf[16];
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	ssize_t n;

	if (fd < 0) return -1;
	n = read(fd, buf, sizeof buf - 1);
	close(fd);
	if (n <= 0) return -1;
	buf[n] = '\0';
	return atoi(buf);
}

/* Found by input_scan with the buttons, which plat_input_init runs first. */
static void jack_open(void)
{
	if (jack_fd < 0) input_scan();
	if (jack_fd < 0) fprintf(stderr, "settings: no headphone jack input node\n");
}

static int jack_present(void)
{
	unsigned long bits[NLONGS(SW_MAX)];

	if (jack_fd < 0) return 0;
	memset(bits, 0, sizeof bits);
	if (ioctl(jack_fd, EVIOCGSW(sizeof bits), bits) < 0) return 0;
	return BIT_IS_SET(bits, SW_HEADPHONE_INSERT) ? 1 : 0;
}

static int out_now(void)
{
	/* A DAC first, as audioout.c's rule sends the sound to it */
	return plat_usb_audio_present() ? OUT_USB : jack_present() ? OUT_HP
	     : plat_hdmi_audio_present() ? OUT_HDMI : OUT_SPK;
}

static int *out_level(int out)
{
	return out == OUT_HP ? &vol_hp : out == OUT_HDMI ? &vol_hdmi
	     : out == OUT_USB ? &vol_usb : &vol_spk;
}

static void ctl_write(const char *name, long raw)
{
	struct px_ctl_elem_value c;

	if (mixer_fd < 0) return;
	memset(&c, 0, sizeof c);
	c.id.iface = 2;                                 /* SNDRV_CTL_ELEM_IFACE_MIXER */
	snprintf((char *)c.id.name, sizeof c.id.name, "%s", name);
	/* Both channels: one written alone reads as a balance problem. */
	c.value.integer.value[0] = raw;
	c.value.integer.value[1] = raw;
	if (ioctl(mixer_fd, PX_CTL_ELEM_WRITE, &c) < 0)
		fprintf(stderr, "settings: mixer rejected '%s' = %ld\n", name, raw);
}


/* A level per output lives in LEVELS_FILE (arcs_shared.h), written on every
 * change; Diatom keeps it while a game has the keys, so a plug mid-game
 * brings back that output's level. The level in use is also in its control,
 * read at each handover. */

static void levels_file_write(void)
{
	const int lv[ARCS_LV_N] = { vol_spk, vol_hp, vol_hdmi, vol_usb };

	arcs_levels_write(lv);
}

/* What a game left there: Diatom's last word on the levels */
static void levels_file_read(void)
{
	int lv[ARCS_LV_N];

	if (!arcs_levels_read(lv)) return;
	vol_spk  = lv[ARCS_LV_SPK]  >= 0 ? clampi(lv[ARCS_LV_SPK],  0, VOL_MAX) : -1;
	vol_hp   = lv[ARCS_LV_HP]   >= 0 ? clampi(lv[ARCS_LV_HP],   0, VOL_MAX) : -1;
	vol_hdmi = lv[ARCS_LV_HDMI] >= 0 ? clampi(lv[ARCS_LV_HDMI], 0, VOL_MAX) : -1;
	vol_usb  = lv[ARCS_LV_USB]  >= 0 ? clampi(lv[ARCS_LV_USB],  0, VOL_MAX) : -1;
}

static long hdmi_raw(int v)
{
	return v == 0 ? 0
	     : HDMI_RAW_MAX - aout_level_to_raw(v, VOL_MAX, HDMI_ATT_TOP, HDMI_ATT_BOTTOM);
}

static long usb_raw(int v)
{
	return v == 0 ? 0
	     : GAIN_RAW_MAX - aout_level_to_raw(v, VOL_MAX, USB_ATT_TOP, USB_ATT_BOTTOM);
}

/* `v` for the output in use, which keeps it. Only that output's control is
 * written: the others keep what their own level put there. */
static void apply_volume(int v)
{
	int out = out_now();

	out_was = out;
	cur_vol = v;
	*out_level(out) = v;
	if (out == OUT_HDMI) {
		ctl_write(HDMI_CTL, hdmi_raw(v));
	} else if (out == OUT_USB) {
		ctl_write(USB_CTL, usb_raw(v));
	} else {
		int hp = out == OUT_HP;
		long raw = v == 0 ? 0
		         : GAIN_RAW_MAX - aout_level_to_raw(v, VOL_MAX,
		                                            hp ? HP_ATT_TOP : SPK_ATT_TOP,
		                                            hp ? HP_ATT_BOTTOM : SPK_ATT_BOTTOM);
		ctl_write(GAIN_CTL, raw);
	}
	levels_file_write();
}

/* HDMI's software-volume control is created before audio opens, so ALSA's
 * full-volume default never plays and the user's level stays. */
static void soft_volume_create(const char *name, long start)
{
	struct px_ctl_elem_info info;
	unsigned int tlv[6];

	if (mixer_fd < 0) return;
	memset(&info, 0, sizeof info);
	info.id.iface = 2;                              /* SNDRV_CTL_ELEM_IFACE_MIXER */
	snprintf((char *)info.id.name, sizeof info.id.name, "%s", name);
	if (ioctl(mixer_fd, PX_CTL_ELEM_INFO, &info) == 0) return;
	info.type   = 2;                                /* SNDRV_CTL_ELEM_TYPE_INTEGER */
	info.access = 0x3 | 0x20;                       /* READWRITE, TLV_WRITE */
	info.count  = 2;
	info.owner  = 1;                                /* one element, on adding */
	info.value.integer.max = HDMI_RAW_MAX;
	if (ioctl(mixer_fd, PX_CTL_ELEM_ADD, &info) < 0) {
		fprintf(stderr, "settings: could not add '%s'\n", name);
		return;
	}
	tlv[0] = info.id.numid;
	tlv[1] = 4 * sizeof tlv[0];
	tlv[2] = 1;                                     /* SNDRV_CTL_TLVT_DB_SCALE */
	tlv[3] = 2 * sizeof tlv[0];
	tlv[4] = (unsigned int)HDMI_DB_MIN;
	tlv[5] = HDMI_DB_STEP;
	if (ioctl(mixer_fd, PX_CTL_TLV_WRITE, tlv) < 0)
		fprintf(stderr, "settings: no dB scale for '%s'\n", name);
	if (ioctl(mixer_fd, PX_CTL_ELEM_UNLOCK, &info.id) < 0)
		fprintf(stderr, "settings: could not unlock '%s'\n", name);
	ctl_write(name, start);
}

static void hdmi_volume_create(void) { soft_volume_create(HDMI_CTL, hdmi_raw(VOL_MAX / 2)); }
/* The USB software volume is created at startup, even without a
 * DAC. */
static void usb_volume_create(void)  { soft_volume_create(USB_CTL, usb_raw(VOL_MAX / 2)); }

/* A card's control device by the card's name: rk817ext, the RK817, is card
 * 1, as the HDMI output, HDMI, is card 0. */
static int card_ctl_open(const char *name)
{
	char path[48], id[32];
	int n, fd;

	for (n = 0; n < 8; n++) {
		FILE *f;

		snprintf(path, sizeof path, "/sys/class/sound/card%d/id", n);
		if (!(f = fopen(path, "r"))) continue;
		if (!fgets(id, sizeof id, f)) id[0] = '\0';
		fclose(f);
		id[strcspn(id, "\n")] = '\0';
		if (strcmp(id, name)) continue;
		snprintf(path, sizeof path, "/dev/snd/controlC%d", n);
		if ((fd = open(path, O_RDWR | O_CLOEXEC)) >= 0) return fd;
	}
	return -1;
}

static void apply_brightness(int b)
{
	char text[8];

	cur_bright = b;
	snprintf(text, sizeof text, "%d\n", bright_ladder[b]);
	write_file(BACKLIGHT, text);
}

static int mixer_open(void) { return card_ctl_open("rk817ext"); }

static void levels_save(void)
{
	db_set_int(db_dev(), "volume_spk", vol_spk);
	db_set_int(db_dev(), "volume_hp", vol_hp);
	db_set_int(db_dev(), "volume_hdmi", vol_hdmi);
	db_set_int(db_dev(), "volume_usb", vol_usb);
	db_set_int(db_dev(), "brightness", cur_bright);
}

void plat_settings_init(void)
{
	int v, b, raw;

	ctl_set_game_page(rg_controls_game);   /* Select's hotkeys */
	governor_restore();
	choices_move();
	preset_sync();

	mixer_fd = mixer_open();
	if (mixer_fd < 0) fprintf(stderr, "settings: no rk817ext sound card\n");
	jack_open();

	/* Saved per-output levels come back; an unset output inherits the
	 * available fallback. Without a saved brightness, the nearest rung to
	 * the current panel level is used. */
	v = db_get_int(db_dev(), "volume", -1);
	vol_spk = db_get_int(db_dev(), "volume_spk", -1);
	vol_hp  = db_get_int(db_dev(), "volume_hp", -1);
	vol_hdmi = db_get_int(db_dev(), "volume_hdmi", -1);
	vol_usb = db_get_int(db_dev(), "volume_usb", -1);
	if (vol_spk < 0) vol_spk = vol_hp >= 0 ? vol_hp : v;
	if (vol_hp < 0)  vol_hp = vol_spk;
	if (vol_hdmi < 0) vol_hdmi = vol_spk;
	if (vol_usb < 0) vol_usb = vol_hp;
	vol_spk = vol_spk >= 0 ? clampi(vol_spk, 0, VOL_MAX) : -1;
	vol_hp  = vol_hp  >= 0 ? clampi(vol_hp,  0, VOL_MAX) : -1;
	vol_hdmi = vol_hdmi >= 0 ? clampi(vol_hdmi, 0, VOL_MAX) : -1;
	vol_usb = vol_usb >= 0 ? clampi(vol_usb, 0, VOL_MAX) : -1;
	v = *out_level(out_now());
	b = db_get_int(db_dev(), "brightness", -1);
	if (b < 0 && (raw = read_int(BACKLIGHT)) >= 0) {
		int i;

		b = 0;
		for (i = 1; i <= BRIGHT_MAX; i++)
			if (abs(bright_ladder[i] - raw) < abs(bright_ladder[b] - raw)) b = i;
	}
	cur_vol    = v;
	cur_bright = b >= 0 ? clampi(b, 0, BRIGHT_MAX) : BRIGHT_MAX / 2;
	hdmi_volume_create();
	if (vol_hdmi >= 0) ctl_write(HDMI_CTL, hdmi_raw(vol_hdmi));
	usb_volume_create();
	if (vol_usb >= 0) ctl_write(USB_CTL, usb_raw(vol_usb));
	if (cur_vol >= 0) apply_volume(cur_vol);
	else levels_file_write();
	apply_brightness(cur_bright);
}

/* Off and back on at the same level: bl_power, the backlight's own switch, so
 * the brightness is not touched. Muse's pocket lock. On HDMI the panel stays
 * off. */
void plat_backlight(bool on)
{
	write_file(BACKLIGHT_POWER, on && !on_hdmi ? "0\n" : "4\n");
}

/* On output changes or game handover, save the old level and restore the new
 * output's level in its own window; unset outputs inherit the current level. */
void plat_audio_jack_poll(void)
{
	int out = out_now(), v;

	if (cur_vol < 0 || out == out_was) return;
	v = *out_level(out);
	apply_volume(v >= 0 ? v : cur_vol);
	levels_save();
}

bool plat_headphones_present(void) { return jack_present() != 0; }

static void dac_full(int card);

/* Routing waits DAC_SETTLE_MS, so a wired pad's sound card is known as a pad
 * first. Only card 2 is routed: pcm.usb names hw:2,0. */
#define DAC_SETTLE_MS 2000
#define DAC_CARDS 8

/* Whether a sound card's USB device also has a gamepad: an input device under
 * it with BTN_GAMEPAD (0x130) in its key capabilities. Asked of the kernel,
 * so it holds during a game, when the launcher's own pad list isn't read. */
static bool card_is_pad(int card)
{
	char path[96], usb[PATH_MAX], in[PATH_MAX], caps[512];
	size_t n;
	DIR *d;
	struct dirent *e;
	bool pad = false;

	snprintf(path, sizeof path, "/sys/class/sound/card%d/device", card);
	if (!realpath(path, usb) || !strrchr(usb, '/')) return false;
	*strrchr(usb, '/') = '\0';   /* the interface's USB device */
	n = strlen(usb);
	if (!(d = opendir("/sys/class/input"))) return false;
	while (!pad && (e = readdir(d))) {
		char *tok[16], *save = NULL, *s;
		int nt = 0;
		FILE *f;

		if (strncmp(e->d_name, "input", 5)) continue;
		snprintf(path, sizeof path, "/sys/class/input/%.32s", e->d_name);
		if (!realpath(path, in) || strncmp(in, usb, n) || in[n] != '/') continue;
		snprintf(path, sizeof path, "/sys/class/input/%.32s/capabilities/key", e->d_name);
		if (!(f = fopen(path, "r"))) continue;
		if (fgets(caps, sizeof caps, f))
			for (s = strtok_r(caps, " \n", &save); s && nt < 16; s = strtok_r(NULL, " \n", &save))
				tok[nt++] = s;
		fclose(f);
		/* Words of 64 bits, the highest first: 0x130 is word 4, bit 48 */
		pad = nt > 4 && (strtoull(tok[nt - 5], NULL, 16) >> 48 & 1);
	}
	closedir(d);
	return pad;
}

/* The DAC's card number, or -1 */
static int dac_card(void)
{
	arcs_snd_card cards[DAC_CARDS];
	arcs_usb_id pads[PADS_MAX + DAC_CARDS];
	int n = 0, np = 0, c, k;

	for (c = 2; c < DAC_CARDS; c++) {
		char path[48];
		FILE *f;

		snprintf(path, sizeof path, "/proc/asound/card%d/usbid", c);
		if (!(f = fopen(path, "r"))) continue;
		cards[n] = (arcs_snd_card){ c, 0, 0, false };
		if (fscanf(f, "%x:%x", &cards[n].vendor, &cards[n].product) != 2)
			cards[n].vendor = cards[n].product = 0;
		fclose(f);
		/* /proc's pcm0p needs verbose ALSA procfs, which this kernel lacks */
		snprintf(path, sizeof path, "/dev/snd/pcmC%dD0p", c);
		cards[n].playback = access(path, F_OK) == 0;
		if (card_is_pad(c)) pads[np++] = (arcs_usb_id){ cards[n].vendor, cards[n].product };
		n++;
	}
	for (k = 0; k < PADS_MAX; k++)   /* and the pads the launcher knows */
		if (g_pads.pad[k] && arcs_guid_usb_id(g_pads.key[k], &pads[np])) np++;
	return arcs_dac_pick(cards, n, pads, np);
}

bool plat_usb_audio_present(void)
{
	static bool was, ready;
	static unsigned since;
	static int told = -1;
	int card = dac_card();
	bool now = card == 2;

	if (card > 2 && told != card)
		fprintf(stderr, "settings: USB DAC on card %d; only card 2 is routed, sound stays here\n", card);
	told = card;
	if (!now) ready = false;
	else if (!was) since = plat_now_ms();
	else if (!ready && plat_now_ms() - since >= DAC_SETTLE_MS) {
		ready = true;
		dac_full(card);
	}
	was = now;
	return ready;
}

/* The kernel's list request, in this file's own copies of its structs */
struct px_ctl_elem_list {
	unsigned int offset, space, used, count;
	struct px_ctl_elem_id *pids;
	unsigned char reserved[50];
};
#define PX_CTL_ELEM_LIST _IOWR('U', 0x10, struct px_ctl_elem_list)

/* One stream absorbs the DAC's refusal of its first after a plug-in, so Muse,
 * which doesn't retry, gets the second. */
static void dac_prime(void)
{
	static const short silence[2 * 480];
	snd_pcm_t *pcm;
	int i, rc = -1;

	for (i = 0; i < 2 && rc < 0; i++) {
		if (snd_pcm_open(&pcm, "usb", SND_PCM_STREAM_PLAYBACK, 0) < 0) continue;
		rc = snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED,
		                        2, 48000, 1, 100000);
		if (rc >= 0) rc = snd_pcm_writei(pcm, silence, 480) < 0 ? -1 : 0;
		snd_pcm_close(pcm);
	}
	fprintf(stderr, "settings: USB DAC %s\n", rc < 0 ? "would not start a stream" : "started once, ready");
}

/* DAC playback volumes go to maximum and playback switches on, so software
 * gain decides; microphone, monitor and sidetone controls are left alone. */
static void dac_full(int card)
{
	struct px_ctl_elem_list list;
	struct px_ctl_elem_id ids[32];
	char path[32];
	unsigned int i, c;
	int fd;

	snprintf(path, sizeof path, "/dev/snd/controlC%d", card);
	if ((fd = open(path, O_RDWR | O_CLOEXEC)) < 0) return;
	memset(&list, 0, sizeof list);
	list.space = 32;
	list.pids = ids;
	if (ioctl(fd, PX_CTL_ELEM_LIST, &list) < 0) { close(fd); return; }
	for (i = 0; i < list.used && i < 32; i++) {
		const char *name = (const char *)ids[i].name;
		int volume = strstr(name, "Playback Volume") != NULL;
		int on = strstr(name, "Playback Switch") != NULL;
		struct px_ctl_elem_info info;
		struct px_ctl_elem_value v;

		if ((!volume && !on) || strstr(name, "Mic") || strstr(name, "Sidetone") ||
		    strstr(name, "Monitor"))
			continue;
		memset(&info, 0, sizeof info);
		info.id = ids[i];
		/* writable (access bit 1), INTEGER (2) for a volume, BOOLEAN (1)
		 * for a switch */
		if (ioctl(fd, PX_CTL_ELEM_INFO, &info) < 0 || !(info.access & 0x2) ||
		    info.type != (volume ? 2 : 1))
			continue;
		memset(&v, 0, sizeof v);
		v.id = ids[i];
		for (c = 0; c < info.count && c < 128; c++)
			v.value.integer.value[c] = volume ? info.value.integer.max : 1;
		if (ioctl(fd, PX_CTL_ELEM_WRITE, &v) < 0) { /* best effort */ }
	}
	close(fd);
	fprintf(stderr, "settings: USB DAC on card %d, its own playback at full\n", card);
	dac_prime();
}

/* Whether the EDID declares audio: the CTA basic-audio bit or an audio
 * block. Not the ELD, which stays empty until audio opens. */
static bool edid_has_audio(void)
{
	unsigned char e[1024];
	int fd, n, b;

	if ((fd = open("/sys/class/drm/card0-HDMI-A-1/edid", O_RDONLY | O_CLOEXEC)) < 0)
		return false;
	n = (int)read(fd, e, sizeof e);
	close(fd);
	for (b = 128; b + 128 <= n; b += 128) {
		const unsigned char *x = e + b;
		int i, end = x[2];

		if (x[0] != 0x02) continue;
		if (x[3] & 0x40) return true;
		for (i = 4; i < end && end <= 127; i += 1 + (x[i] & 0x1f))
			if ((x[i] >> 5) == 1) return true;
	}
	return false;
}

/* Asked several times a frame (aout_now): the EDID is read again once a
 * second at most, which also picks up the one a re-plug's probe brings. The
 * debounced cable decides, even while diatom owns the display. */
bool plat_hdmi_audio_present(void)
{
	static Uint32 at;
	static bool has;
	Uint32 now = SDL_GetTicks();

	if (hdmi_cable() != 1) return false;
	if (!at || now - at >= 1000) {
		has = edid_has_audio();
		at = now ? now : 1;
	}
	return has;
}

/* Wired transfer: usb0 carrier and cable power. The brief link drop after
 * plat_cable_reconnect doesn't count; a retained Wi-Fi address does not mean
 * an active wireless connection. */
#define CABLE_ADDR "10.42.0.1"
#define CABLE_RECONNECT_MS 5000u

static unsigned cable_reconnected;

static bool file_starts(const char *path, const char *word)
{
	char buf[32] = "";
	int fd = open(path, O_RDONLY | O_CLOEXEC);

	if (fd < 0) return false;
	if (read(fd, buf, sizeof buf - 1) < 0) buf[0] = '\0';
	close(fd);
	return strncmp(buf, word, strlen(word)) == 0;
}

bool plat_cable_link(char *addr, size_t n)
{
	if (!file_starts("/sys/class/power_supply/charger/online", "1"))
		return false;
	if (!file_starts("/sys/class/net/usb0/carrier", "1") &&
	    !(cable_reconnected && plat_now_ms() - cable_reconnected < CABLE_RECONNECT_MS))
		return false;
	if (addr && n) snprintf(addr, n, "%s", CABLE_ADDR);
	return true;
}

/* Detaches and reattaches the USB controller 300 ms apart, so the host
 * re-enumerates a connection whose configured state has become stale. */
void plat_cable_reconnect(void)
{
	static const struct timespec gap = { 0, 300 * 1000000L };
	DIR *d = opendir("/sys/class/udc");
	struct dirent *e;

	if (!d) return;
	while ((e = readdir(d))) {
		char path[300];
		int fd;

		if (e->d_name[0] == '.') continue;
		snprintf(path, sizeof path, "/sys/class/udc/%s/soft_connect", e->d_name);
		if ((fd = open(path, O_WRONLY | O_CLOEXEC)) < 0) continue;
		if (write(fd, "disconnect", 10) < 0) { /* left as it was */ }
		close(fd);
		nanosleep(&gap, NULL);
		if ((fd = open(path, O_WRONLY | O_CLOEXEC)) < 0) continue;
		if (write(fd, "connect", 7) < 0) { /* the next screen tries again */ }
		close(fd);
		cable_reconnected = plat_now_ms();
		fprintf(stderr, "wire: the cable connection made fresh\n");
		break;
	}
	closedir(d);
}

/* No mute switch on this device. */
bool plat_mute_poll(bool own_volume) { (void)own_volume; return false; }
bool plat_muted(void) { return false; }

/* After a game: what it left both levels at (its last word is in the file),
 * re-applied at the next jack poll. */
void device_levels_forget(void)
{
	out_was = -1;
	levels_file_read();
	levels_save();
}

int plat_volume_get(void)     { return cur_vol; }
int plat_brightness_get(void) { return cur_bright; }

void plat_volume_nudge(int delta)
{
	if (mixer_fd < 0) return;
	apply_volume(clampi((cur_vol < 0 ? 0 : cur_vol) + delta, 0, VOL_MAX));
	levels_save();
	plat_osd_show(2, cur_vol, VOL_MAX);
}

void plat_brightness_nudge(int delta)
{
	apply_brightness(clampi(cur_bright + delta, 0, BRIGHT_MAX));
	levels_save();
	plat_osd_show(1, cur_bright, BRIGHT_MAX);
}

void plat_volume_set_pct(int pct)
{
	if (mixer_fd < 0) return;
	apply_volume(clampi((pct * VOL_MAX + 50) / 100, 0, VOL_MAX));
	levels_save();
}

void plat_brightness_set(int level)
{
	apply_brightness(clampi(level, 0, BRIGHT_MAX));
	levels_save();
}

/* ARC-S has onboard RTL8821CS Wi-Fi/Bluetooth: Bluetooth hardware is reported
 * even when hci0 is absent; bt_status owns the enabled state. */
bool plat_has_wifi(void)      { return access("/sys/class/net/wlan0", F_OK) == 0; }
bool plat_has_bluetooth(void) { return true; }

/* Bluetooth starts immediately on ARC-S, so use off/turn-on labels rather
 * than reboot-required or missing-adapter labels. */
bool plat_bt_on_needs_reboot(void) { return false; }

/* FUNCTION with volume up or down (key_event). */
bool plat_brightness_on_volume(void) { return true; }

/* No: the ARC-S's lights are plastron's batleds' (charging, low battery,
 * power), so the level is shown on screen. */
bool plat_battery_lights(void) { return false; }

/* ---- battery ---- */

/* For battery tests, /tmp/tortos_fake_batt overrides the gauge as an
 * unplugged device; the RAM file can change during gameplay. */
bool plat_battery_mv(int *mv)
{
	int v = read_int("/tmp/tortos_fake_batt_mv");

	if (v <= 0) {
		/* The RK817's gauge has no voltage_now, only this */
		if ((v = read_int("/sys/class/power_supply/battery/voltage_avg")) <= 0) return false;
		v /= 1000;
	}
	if (mv) *mv = v;
	return true;
}

/* By the gauge's level, as on the Pixel 2: the same RK817 */
int plat_battery_critical_mv(void) { return 0; }
int plat_battery_empty_mv(void)    { return 0; }

/* The name the release feed would use; it has no ARC-S images, and
 * plat_system_update keeps the launcher from asking it */
const char *plat_device_name(void) { return "arcs"; }

/* No updater on the ARC-S image (plastron's TORTOS_UPDATER) */
bool plat_update_handoff(void) { return false; }

/* The Brick's fix for data over a hard-charging cable; not needed here */
void plat_cable_slow_charge(bool on) { (void)on; }

bool plat_battery(int *pct, bool *charging)
{
	int fake = read_int("/tmp/tortos_fake_batt");
	char st[32] = { 0 };
	FILE *s;
	int v;

	if (fake >= 0) {
		if (pct) *pct = fake;
		if (charging) *charging = false;
		return true;
	}
	if ((v = read_int("/sys/class/power_supply/battery/capacity")) < 0) return false;
	if (pct) *pct = v;
	if (charging) {
		*charging = false;
		if ((s = fopen("/sys/class/power_supply/battery/status", "r"))) {
			if (fgets(st, sizeof st, s) &&
			    (strncmp(st, "Charging", 8) == 0 || strncmp(st, "Full", 4) == 0))
				*charging = true;
			fclose(s);
		}
	}
	return true;
}
