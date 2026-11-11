/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Anbernic RG ARC-S: src/device/pixel2.c made over, as the two are the
 * same system on the same kind of board. A 640x480 panel that is physically
 * 480x640 portrait and mounted turned - the other way round from the Pixel
 * 2's - buttons read straight from the kernel, the RK817 codec, a sysfs
 * backlight and battery, and Wi-Fi on the board. Its system is plastron:
 * mainline Linux, Panfrost, SDL2 drawing through KMS.
 *
 * What differs from the Pixel 2 is marked where it is: the turn
 * (show_screen), the buttons (keymap, MODE as FUNCTION), the sound card,
 * found by name (mixer_open), the speaker and the headphones each keeping a
 * volume of their own, no USB DAC, the battery shown on screen rather than on
 * lights (plastron's batleds owns those), and the cable. Measurements quoted
 * from the Pixel 2 are marked as its; the ARC-S's volume windows and backlight
 * rungs are still the Pixel's.
 *
 * TortOS draws exactly as it does on the Brick, at 1024x768 landscape, into an
 * offscreen texture; plat_present scales that to 640x480 and turns it onto the
 * panel. Measured on this GPU 2026-10-01: a turned present holds the panel's
 * full 60 fps. With an HDMI cable in the picture goes there instead, unturned,
 * scaled to a 4:3 frame in the HDMI mode with black either side, and the panel
 * goes dark (hdmi_find); Diatom's port/arcs.c makes the same choice by the
 * same rule, so a game comes up on the screen the shelf is on. A cable put in
 * or taken out at the shelf builds the screen again on the other one
 * (plat_display_changed); during a game Diatom follows it itself.
 *
 * The display is shared with Diatom by passing DRM master:
 * device_display_release before a game presents, device_display_take when the
 * launcher has the screen back. */
#include "audioout.h"
#include "bt_menu.h"
#include "db.h"
#include "device.h"
#include "platform.h"
#include "arcs_pads.h"      /* RikuGame: external controllers */

#include <ctype.h>
#include <SDL_syswm.h>
#include <SDL_image.h>

#include <dirent.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <fcntl.h>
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

/* The boot animation is plastron's splash, which holds the display while it
 * plays. TortOS starts alongside it and never waits for it: SDL builds
 * everything without the display (SDL_KMSDRM_REQUIRE_DRM_MASTER off), and the
 * first present tells the splash to stop and takes over from it. */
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

/* The splash stops on the frame it is showing and lets go of the display;
 * master being free again is the answer, so this tries until it is. A frame
 * and a flip at most, and bounded, so a stuck splash costs a log line and not
 * the launcher. */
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

/* The HDMI connector's state as the kernel last found it: its interrupt
 * re-detects the connector on a plug or unplug (dw-hdmi, through
 * drm_helper_hpd_irq_event), and sysfs reads that, without probing the TV:
 * 1000 reads took 70 ms on the device, 2026-11-01. 1 connected, 0 not, -1
 * no such connector. */
static int hdmi_status(void)
{
	char buf[16] = { 0 };
	int fd = open("/sys/class/drm/card0-HDMI-A-1/status", O_RDONLY | O_CLOEXEC);
	ssize_t n;

	if (fd < 0) return -1;
	n = read(fd, buf, sizeof buf - 1);
	close(fd);
	if (n <= 0) return -1;
	return !strncmp(buf, "connected", 9);
}

/* The cable once it has held a reading for a second: a plug bounces as it
 * goes in, and both the picture (plat_display_changed) and the sound
 * (plat_hdmi_audio_present) moved back and forth with it, the sound a few
 * times at every change (2026-11-01). The first reading is taken as it is,
 * and so is one after a second or more without any, as Diatom's port does:
 * the cable has had time to settle, and the in-game menu, the first to ask
 * after a game that moved, stayed on the old screen (2026-11-02). */
static int hdmi_cable(void)
{
	static int stable = -2, cand = -2;
	static Uint32 since, last;
	Uint32 now = SDL_GetTicks();
	int raw = hdmi_status();

	if (stable == -2 || now - last >= 1000) {
		last = now;
		return stable = cand = raw;
	}
	last = now;
	if (raw != cand) {
		cand = raw;
		since = now;
	} else if (raw != stable && now - since >= 1000) {
		stable = raw;
	}
	return stable;
}

/* Black around the picture, then the picture. On the panel, 1024x768 down to
 * 640x480 and a quarter turn CLOCKWISE: the ARC-S's panel is mounted the other
 * way round from the Pixel 2's (its device tree says rotation = <90>, the
 * Pixel's <270>), so the Pixel's -90 becomes +90. Diatom's port/arcs.c turns
 * the same way. On HDMI, unturned, to the 4:3 frame hdmi_frame worked out. */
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

/* The draw color is put back, because TortOS sets it and expects it to stay.
 *
 * The first present after taking the display from the splash shows TWICE.
 * SDL's first frame on a display it did not own when it started never reaches
 * the panel: filmed on 2026-10-01, the logo went to black for exactly one
 * second, which is the shelf loop's heartbeat redraw - TortOS draws only when
 * something changes, so a lost first frame stayed lost until then. The frame
 * is still in screen_tex, so the second showing costs one copy, and when it
 * returns TortOS's picture is on glass.
 *
 * Then the splash is ended. Its logo is off the screen by then, so nothing
 * shows; and gone, it leaves SDL nothing to restore when TortOS exits, which
 * had put the logo back up at power-off. */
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

/* An HDMI cable put in or taken out since plat_video_init (hdmi_cable, so
 * steady for a second), compared with what plat_video_init found rather than
 * with on_hdmi, so a cable it could not use asks once and not every pass.
 * True until the screen is built again: a menu that cannot rebuild leaves it
 * for the shelf. */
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

/* ---- HDMI ------------------------------------------------------------------
 *
 * Used when a cable is in as the screen is built: at start, and again each
 * time a cable goes in or comes out (plat_display_changed). The mode is set by the file hdmi-mode in the
 * device's userdata, one line such as 1920x1080; without it, 1280x720. Which
 * of the TV's modes that means is decided by hdmi_pick, and Diatom's
 * port/arcs.c (hdmi_pick there too) decides it the same way: the two must
 * agree, or a game's frames would not fit the mode the shelf left lit. */

/* The size asked for, then 1280x720, then 1920x1080, then the TV's preferred
 * mode, then its first; progressive only, and of several at a size the one
 * closest to 60 Hz (TVs list 50 and 59.94 beside 60). */
static int hdmi_pick(const struct drm_mode_modeinfo *m, int n, int want_w, int want_h)
{
	const int sizes[3][2] = { { want_w, want_h }, { 1280, 720 }, { 1920, 1080 } };
	int s, i, best = -1;
	long long best_off = 0;

	for (s = 0; s < 3 && best < 0; s++)
		for (i = 0; i < n; i++) {
			long long total = (long long)m[i].htotal * m[i].vtotal, off;

			if (m[i].hdisplay != sizes[s][0] || m[i].vdisplay != sizes[s][1] ||
			    (m[i].flags & DRM_MODE_FLAG_INTERLACE) || !total) continue;
			/* mHz from the pixel clock (kHz), off 60 Hz */
			off = llabs(m[i].clock * 1000000LL / total - 60000);
			if (best < 0 || off < best_off) { best = i; best_off = off; }
		}
	for (i = 0; i < n && best < 0; i++)
		if (m[i].type & DRM_MODE_TYPE_PREFERRED) best = i;
	return best < 0 ? 0 : best;
}

/* Whether HDMI is connected, and if so the SDL display it is and the size of
 * the mode hdmi_pick chose; -1 if not. SDL's KMSDRM driver makes a display of
 * each connected connector with modes, in the kernel's order, so counting
 * them the same way gives its index. The two ioctls from drm_mode.h, as for
 * master above: no library for so little. Opening the device does not need
 * master and does not disturb the splash. */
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
	/* RikuGame: on HDMI, the size at 60 Hz. Given only a size, SDL took the
	 * first mode of that size at or above the rate already lit, and a TV
	 * offers several (1080p at 24 to 120 Hz): 1080p30 and 720p50 were lit,
	 * and the TV showed every other frame. diatom keeps this mode. */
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
	/* RikuGame: and the HDMI border around the in-game menu, a texture of this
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
 * The next plat_present flips onto the CRTC Diatom left lit. */
void device_display_take(void)
{
	if (drm_fd >= 0 && ioctl(drm_fd, PX_DRM_IOCTL_SET_MASTER, 0) != 0)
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

/* Kernel code -> TortOS button, by what is printed on the key. Measured on
 * the ARC-S 2026-10-30 with evtest: the A, B, X and Y caps send EAST, SOUTH,
 * NORTH and WEST (305, 304, 307, 308; the device tree's own node labels have
 * A and B the other way round). Mapped by the cap, as on the Pixel 2, so A
 * accepts. C and Z (306, 309), L2 and R2 exist and TortOS has no use for
 * them. The device's function key, MODE (BTN_MODE: adc-keys reads it and
 * plastron's patch hands it to the joypad's device), is FUNCTION here,
 * handled apart below. */
static const struct { int code; in_button b; } keymap[] = {
	{ BTN_DPAD_UP, IN_UP },       { BTN_DPAD_DOWN, IN_DOWN },
	{ BTN_DPAD_LEFT, IN_LEFT },   { BTN_DPAD_RIGHT, IN_RIGHT },
	{ BTN_EAST, IN_ACCEPT },      { BTN_SOUTH, IN_BACK },
	{ BTN_NORTH, IN_X },          { BTN_WEST, IN_Y },
	{ BTN_TL, IN_L1 },            { BTN_TR, IN_R1 },
	{ BTN_SELECT, IN_SELECT },    { BTN_START, IN_START },
};
#define CODE_FUNCTION BTN_MODE

/* Every input device this file wants, found by what each reports, not by
 * number: there is no udev here, and enumeration order is not a promise.
 *
 * In one pass, keeping every node it wants and closing only the ones it does
 * not. Closing an evdev descriptor waits out an RCU grace period in the kernel
 * (evdev_detach_client), 10 to 50 ms each on this device while the boot is
 * busy, and the scan this replaced - one per device, closing every node it
 * passed over - spent about 190 ms of the boot in close(), measured
 * 2026-10-02. On this device every node is one of the four, so none is
 * closed at all. */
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
		/* RikuGame: the device's own by name as well: an external pad has a
		 * South button and its keyboard half volume and power keys, and one
		 * plugged in at boot can come first (2026-11-08, a GameSir took the
		 * pad's and the volume keys' places) */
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

/* Throw away everything that queued up while a game owned the screen. */
void plat_input_flush(void)
{
	SDL_Event e;

	SDL_PumpEvents();
	while (SDL_PollEvent(&e)) { }
	drain(fd_pad);
	drain(fd_keys);
	drain(fd_power);
	pads_flush();       /* RikuGame: and the external pads' */
}

/* No wait here, unlike the Brick: the keys are read straight from the kernel,
 * with no daemon or joystick layer coming up in bursts, so whatever the boot
 * produced is already queued and emptying the queues is enough. Measured
 * 2026-10-02: the Brick's 350 ms caught nothing here, power-button boots
 * included. */
void plat_input_settle(in_state *st)
{
	plat_input_flush();
	memset(st, 0, sizeof *st);
}

/* The descriptors stay open: they are display-independent. */
void plat_input_quit(void) { }

/* FUNCTION is MENU, and also the modifier that makes the volume keys
 * brightness: this device has no brightness keys, and MENU plus volume is
 * brightness in games too, so the same chord does the same thing on both
 * sides of a launch.
 *
 * A key that is both cannot report MENU when it goes down, because nothing yet
 * says whether a volume key will follow. So MENU is reported when FUNCTION
 * comes UP, unless a volume key came in between. That costs a tap's length
 * before a menu opens, accepted on 2026-10-01; in games MENU has always worked
 * this way. Holding both volume keys with FUNCTION is holding both brightness
 * keys, which is the Brick's pocket lock, so Muse's lock works unchanged. */
static bool fn_down;            /* FUNCTION is held */
static bool fn_chorded;         /* and a volume key was used under it */
static bool menu_release_next;  /* a MENU tap reported last poll ends this one */
static in_button vol_as[2] = { IN_NONE, IN_NONE };  /* what each volume key went down as */

/* ---- the games' buttons ---------------------------------------------------- */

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

/* Handhelds start on Sharp, as nearest at a fractional scale gives pixels of different
 * sizes; consoles on Smooth, which suits the CRT overlays. Smooth too if the card has no
 * Sharp.glsl. A choice saved for a system still wins. */
int plat_look_default(const char *tag)
{
	static const char *const handheld[] = { "GB", "GBC", "GBA", "GG", "NGP", "NGPC" };
	int n, i;
	const plat_look *l = plat_looks(&n);

	for (i = 0; i < (int)(sizeof handheld / sizeof handheld[0]); i++) {
		if (strcmp(tag, handheld[i])) continue;
		for (i = 0; i < n; i++)
			if (!strcmp(l[i].name, "file:Sharp")) return i;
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

const plat_opt *plat_pad_options(const char *tag, const char *core, int *count)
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

const plat_opt *plat_options(const char *tag, const char *core, int *count)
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

/* RikuGame: display settings kept per output (src/rikugame_output.h). On
 * HDMI, Scaling, Shader and the Display screen's core options have values
 * of their own, under "hdmi.<key>"; the panel's stay as they were. */
static const struct { const plat_opt *o; int n; } out_tables[] = {
	{ opts_mgba, N(opts_mgba) }, { opts_nestopia, N(opts_nestopia) }, { opts_gb, N(opts_gb) },
	{ opts_snes9x, N(opts_snes9x) }, { opts_gpgx, N(opts_gpgx) },
	{ opts_rg_ntsc, N(opts_rg_ntsc) },
};

/* An option of the Display screen, or one a value there sets with it */
static bool out_option(const char *name)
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

bool plat_output_key(char *key, size_t n)
{
	const char *dot;
	char k[160];

	if (!on_hdmi) return false;
	if (strncmp(key, "display.", 8) && strncmp(key, "look.", 5)) {
		/* coreopt.<TAG>.<option>, not a global (coreopt..<option>) */
		if (strncmp(key, "coreopt.", 8) || key[8] == '.' ||
		    !(dot = strchr(key + 8, '.')) || !out_option(dot + 1)) return false;
	}
	if (snprintf(k, sizeof k, "hdmi.%s", key) >= (int)sizeof k || strlen(k) >= n) return false;
	snprintf(key, n, "%s", k);
	return true;
}

/* What HDMI starts from (Bap, 2026-11-09): no overlay; consoles and arcade
 * at Aspect with Scanlines, handhelds at Integer with LCD Grid; and these
 * core options. Values as in the option tables above. */
static const char *const out_handheld[] = { "GB", "GBC", "GBA", "GG", "NGP", "NGPC" };
static const struct { const char *tag, *key, *value; } out_presets[] = {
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
	{ "GBC", "rikugame_gb_palette", "off" },
	{ "GBC", "gambatte_gbc_color_correction", "GBC only" },
	{ "GBC", "gambatte_mix_frames", "disabled" },
	{ "GBA", "mgba_color_correction", "OFF" },
	{ "GBA", "mgba_interframe_blending", "OFF" },
};

static bool out_is_handheld(const char *tag)
{
	int i;

	for (i = 0; i < (int)N(out_handheld); i++)
		if (!strcmp(tag, out_handheld[i])) return true;
	return false;
}

bool plat_output_default(const char *key, char *out, size_t n)
{
	const char *dot;
	int i;

	if (!on_hdmi) return false;
	if (!strncmp(key, "display.", 8)) {
		snprintf(out, n, "%s", out_is_handheld(key + 8) ? "integer" : "aspect");
		return true;
	}
	if (!strncmp(key, "look.", 5)) {
		snprintf(out, n, "%s", out_is_handheld(key + 5) ? "file:LCD Grid" : "file:Scanlines");
		return true;
	}
	if (strncmp(key, "coreopt.", 8) || !(dot = strchr(key + 8, '.'))) return false;
	for (i = 0; i < (int)N(out_presets); i++)
		if (strlen(out_presets[i].tag) == (size_t)(dot - (key + 8)) &&
		    !strncmp(out_presets[i].tag, key + 8, (size_t)(dot - (key + 8))) &&
		    !strcmp(out_presets[i].key, dot + 1)) {
			snprintf(out, n, "%s", out_presets[i].value);
			return true;
		}
	return false;
}

/* The list sent at launch, on HDMI: the TV's own choices, then the presets
 * not yet changed there, each with the options its value sets beside it */
static void (*out_add)(const char *tag, const char *kv);

static bool out_row(const char *key, const char *value, void *ctx)
{
	const char *rest = key + strlen("hdmi.coreopt."), *dot = strchr(rest, '.');
	char tag[8], kv[192];

	(void)ctx;
	if (!dot || dot == rest || (size_t)(dot - rest) >= sizeof tag) return true;
	snprintf(tag, sizeof tag, "%.*s", (int)(dot - rest), rest);
	if (snprintf(kv, sizeof kv, "%s=%s", dot + 1, value) < (int)sizeof kv) out_add(tag, kv);
	return true;
}

/* RikuGame: the 4-Player Adapter's Auto. A game's CRC32 looked up in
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

void plat_game_starting(const char *tag, const char *rom)
{
	char path[160], line[192];
	uint32_t crc;
	FILE *f;

	mt_tag[0] = mt_adapter[0] = '\0';
	snprintf(mt_more_snes, sizeof mt_more_snes, "rikugame_port1=1");
	snprintf(mt_more_md, sizeof mt_more_md, "rikugame_port0=1;rikugame_port1=1");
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
	if (!strcmp(mt_adapter, "on"))
		snprintf(mt_more_snes, sizeof mt_more_snes, "rikugame_port1=257");
	else if (!strcmp(mt_adapter, "team"))
		snprintf(mt_more_md, sizeof mt_more_md, "rikugame_port0=1537;rikugame_port1=1");
	else if (!strcmp(mt_adapter, "ea"))
		snprintf(mt_more_md, sizeof mt_more_md, "rikugame_port0=1025;rikugame_port1=1025");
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
	db_get_str(db_lib(), key, val, sizeof val, NULL);
	if (strcmp(val, "auto")) return;
	if (snes) {
		add(mt_tag, !strcmp(mt_adapter, "on") ? "rikugame_port1=257" : "rikugame_port1=1");
	} else if (!strcmp(mt_adapter, "team")) {
		add(mt_tag, "rikugame_port0=1537");
		add(mt_tag, "rikugame_port1=1");
	} else if (!strcmp(mt_adapter, "ea")) {
		add(mt_tag, "rikugame_port0=1025");
		add(mt_tag, "rikugame_port1=1025");
	} else {
		add(mt_tag, "rikugame_port0=1");
		add(mt_tag, "rikugame_port1=1");
	}
}

void plat_output_coreopts(void (*add)(const char *tag, const char *kv))
{
	char key[160], val[64], kv[192];
	int i, t, j, k;

	mt_coreopts(add);   /* RikuGame: the adapter's Auto, on every output */
	if (!on_hdmi) return;
	out_add = add;
	db_each_prefix(db_lib(), "hdmi.coreopt.", out_row, NULL);
	for (i = 0; i < (int)N(out_presets); i++) {
		const char *m = NULL;

		snprintf(key, sizeof key, "hdmi.coreopt.%s.%s", out_presets[i].tag, out_presets[i].key);
		if (db_get_str(db_lib(), key, val, sizeof val, NULL)) continue;
		snprintf(kv, sizeof kv, "%s=%s", out_presets[i].key, out_presets[i].value);
		add(out_presets[i].tag, kv);
		/* and what that value sets with it */
		for (t = 0; t < (int)N(out_tables) && !m; t++)
			for (j = 0; j < out_tables[t].n && !m; j++)
				if (!strcmp(out_tables[t].o[j].key, out_presets[i].key))
					for (k = 0; k < out_tables[t].o[j].nvalues; k++)
						if (!strcmp(out_tables[t].o[j].values[k].value, out_presets[i].value))
							m = out_tables[t].o[j].values[k].more;
		while (m && *m) {
			const char *end = strchr(m, ';');
			size_t len = end ? (size_t)(end - m) : strlen(m);

			if (len < sizeof kv) {
				snprintf(kv, sizeof kv, "%.*s", (int)len, m);
				add(out_presets[i].tag, kv);
			}
			m = end ? end + 1 : NULL;
		}
	}
}
#undef N

/* RikuGame: local multiplayer's players, from what diatom's port wrote
 * (PADS_FILE, its format in arcs_pads_rules.h). Whether each pad is there is this
 * side's own look (pads_has_key): while the game is paused, diatom's port
 * looks at nothing. Player 1 is always the device's own controls, with the pad
 * that joined them. off, if not NULL, takes the players whose pad is gone, a
 * bit each (player 1 the lowest). Nothing when no controller is connected and none claimed. */
static int players_read(char (*rows)[2][PLAT_PLAYER_TEXT], int max, int *off)
{
	char name[4][PLAT_PLAYER_TEXT] = { "" }, key[PADS_KEY];
	bool there[4] = { false }, was;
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
	for (p = 0; p < 4; p++) {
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

/* RikuGame: the pads connected whose key no player holds in PADS_FILE: after
 * a reboot all of them, until each is pressed in a game */
int plat_pads_unjoined(char (*names)[PLAT_PLAYER_TEXT], int max)
{
	char held[4][PADS_KEY], line[192];
	int h = 0, k, i, n = 0, p;
	bool was;
	FILE *f = fopen(PADS_FILE, "r");

	while (f && h < 4 && fgets(line, sizeof line, f))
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

/* RikuGame: the pad that just went, once, as the in-game page says it: the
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
		if (p >= 1 && p <= 4) mask |= 1 << (p - 1);
	fclose(f);
	remove(PADS_LOST);
	return mask;
}

/* For diatom's port (PADS_ASSIGN, its format in arcs_pads_rules.h), which
 * takes it within a second of the game running again; PADS_FILE written now
 * too, so the page and the menu's count say so at once */
void plat_players_assign(char (*keys)[PLAT_PLAYER_KEY], int n)
{
	FILE *f = fopen(PADS_ASSIGN ".new", "w"), *g;
	char line[PADS_KEY + 16];
	int p;

	if (!f) return;
	for (p = 0; p < n; p++)
		if (keys[p][0]) fprintf(f, "%d\t%s\n", p + 1, keys[p]);
	fclose(f);
	rename(PADS_ASSIGN ".new", PADS_ASSIGN);
	if (!(g = fopen(PADS_FILE ".new", "w"))) return;
	for (p = 0; p < n && p < PADS_PLAYERS; p++)
		if (pads_rule_status_line(line, sizeof line, p, true, keys[p]) > 0) fputs(line, g);
	fclose(g);
	rename(PADS_FILE ".new", PADS_FILE);
}

/* diatom's port/arcs.c names the core it opened. */
bool plat_core_named(char *buf, size_t n)
{
	FILE *f = fopen("/tmp/arcs-core", "r");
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
	return access("/tmp/arcs-pause-screen.bmp", R_OK) == 0 ? "/tmp/arcs-pause-screen.bmp" : NULL;
}

/* The in-game menu's Overlay row: Off, then Overlays/<folder>/<name>.png by name on the
 * panel, Overlays/HDMI/<folder>/ on HDMI, each output with its own list and choice in
 * library.db (overlay.<tag>, overlay.hdmi.<tag>). <name>.txt beside a PNG holds what
 * the overlay's own instructions ask of the game: "rect=x y w h", on the 640x480 panel
 * or, for HDMI, in the 1920x1080 picture's pixels whatever the mode; "rect=lines" for a
 * CRT overlay on the panel (Diatom scales the game by whole lines); "opacity=0.75", 1 if
 * not given; "scale=integer", the game at the largest whole-number scale inside the
 * window rather than filling it (a pixel grid shader stays even). Diatom hears them
 * through /tmp/arcs-bezel and /tmp/arcs-bezel-hdmi (its port/arcs.c), one line each,
 * "x y w h opacity integer path", w 0 for no rect of its own, w -1 for lines, integer
 * 0 or 1; no file means no overlay. Both are written, so a cable plugged or pulled
 * mid-game finds its output's overlay waiting. */
#define OVERLAYS_DIR "/mnt/SDCARD/Overlays"
#define OVERLAYS_MAX 128

static struct ov_list {
	char tag[16];
	char names[OVERLAYS_MAX][64];
	int  n, at;
} ov[2];                       /* [0] the panel, [1] HDMI */

static int ov_cmp(const void *a, const void *b) { return strcmp(a, b); }

/* The add-on and newer home shelves have no overlays of their own on the panel: they
 * take their console's, the same CRT set every home console has. A shelf with its own
 * folder takes that. The choice is still saved under the shelf's own tag. Arcade too,
 * by Bap's choice (2026-11-07), though many of its games are vertical. */
static const char *overlays_folder(const char *tag, int out)
{
	static const struct { const char *tag, *folder; } share[] = {
		{ "FDS", "NES" }, { "PCECD", "PCE" }, { "SCD", "MD" }, { "32X", "MD" }, { "PS", "MD" },
		{ "ARC", "MD" },
	};
	static char own[96];
	size_t i;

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
	/* RikuGame: never chosen on HDMI: none (Bap, 2026-11-09) */
	if (out) return;
	/* Never chosen: an overlay is on by default (Bap, 2026-11-07), the first by name
	 * that is none of Int. (whole-number scale), Glow or Dark Grey: DMG, GBC, GBA,
	 * GG (Full), NGP, NGPC, CRT on the panel. Off, once chosen, is saved as "" and
	 * stays off. */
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
	const char *file = out ? "/tmp/arcs-bezel-hdmi" : "/tmp/arcs-bezel";
	struct ov_list *l = &ov[out];
	char dir[128], path[224], line[64], tmp[40];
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
	snprintf(tmp, sizeof tmp, "%s.new", file);
	if (!(f = fopen(tmp, "w"))) return;
	fprintf(f, "%d %d %d %d %.3f %d %s/%s.png\n", x, y, w, h, (double)opacity, whole,
	        dir, l->names[l->at]);
	fclose(f);
	rename(tmp, file);
}

void plat_overlay_apply(const char *tag)
{
	FILE *f;

	overlay_write(tag, 0);
	overlay_write(tag, 1);
	/* RikuGame: which screen the settings now sent (send_display, at each
	 * launch and each resend) are for: Diatom's port, following a cable
	 * during play, pauses for the other screen's only when it differs
	 * (plat_output_paused) */
	if ((f = fopen("/tmp/arcs-settings-output.new", "w"))) {
		fprintf(f, "%d\n", on_hdmi ? 1 : 0);
		fclose(f);
		rename("/tmp/arcs-settings-output.new", "/tmp/arcs-settings-output");
	}
}

/* RikuGame: Diatom's port paused the game for the cable (/tmp/arcs-output-moved,
 * written before its MENU tap). Not when a player's controller went too: then
 * the menu opens, saying whose. */
bool plat_output_paused(void)
{
	if (unlink("/tmp/arcs-output-moved") != 0) return false;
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

/* The in-game menu's HDMI row: panel_h is the mode lit, and hdmi-mode is what
 * both this file and Diatom's port read when they light one. Diatom, paused under
 * the menu, hears of it by /tmp/arcs-hdmi-moved. */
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
	if ((f = fopen("/tmp/arcs-hdmi-moved", "w"))) fclose(f);
	hdmi_mode_moved = true;
}

const char *plat_input_map(const char *tag, const char *core)
{
	static char own[128];
	char key[64];
	size_t i;

	if (!tag || !core) return NULL;
	snprintf(key, sizeof key, "map.%s.%s", tag, core);
	if (db_get_str(db_dev(), key, own, sizeof own, NULL) && own[0]) return own;
	for (i = 0; i < sizeof input_maps / sizeof input_maps[0]; i++)
		if (!strcmp(input_maps[i].tag, tag) && !strcmp(input_maps[i].core, core))
			return input_maps[i].map;
	return NULL;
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
	/* RikuGame: external pads, as the built-in pad's keys (arcs_pads.h).
	 * Begun at the first poll, after the first frame: SDL's look at every
	 * input node costs a close each, 10 to 50 ms while the boot is busy
	 * (input_scan) */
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
			/* RikuGame: a pad's Home let go as the pad switches off (held
			 * 10 s on a DualShock 4, 3 s on an 8BitDo) or as it goes isn't
			 * a press of MENU: the menu stays shut, and the shelf says
			 * whose went (plat_pad_gone_note) */
			if (pe[j].code == CODE_FUNCTION && pe[j].value == 1) home_down = pads_now_ms();
			if (pe[j].code == CODE_FUNCTION && pe[j].value == 0 &&
			    (g_pads.went || pads_now_ms() - home_down > 1500)) fn_chorded = true;
			key_event(st, &pe[j]);
		}
	}
	/* The screen changed (an HDMI cable in or out): B, every poll until it is
	 * built again. The shelf and the menus look first and build it again,
	 * so they never see this; every other screen, which cannot build it under
	 * itself, leaves on it, and so does each under it, down to one that can
	 * (main.c's menu_run_body and main loop, and game_menu). The keyboard,
	 * where B deletes, cancels on its own (keyboard.c). */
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

/* The codec's controls by ioctl on its control device, the kernel's struct
 * vendored as the Brick's file does it (see there for why). The RK817 is card
 * 1 on the ARC-S, as the HDMI output is card 0: found by name (mixer_open). */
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


/* The RK817's "Master Playback Volume": 0-255 on both channels, NOT inverted -
 * 255 is 0 dB and 0 is -95 dB, read with amixer 2026-10-01. It has no switch,
 * so 0 is the cut. Speaker or headphones is, on the ARC-S, the "Internal
 * Speakers Switch", which the system's jackswitch daemon drives.
 *
 * What follows is the Pixel 2's, kept as a starting guess: the ARC-S's
 * windows are still to be set by ear, the speaker's above all, as its
 * amplifier is fed from the headphone outputs. Diatom's port/arcs.c holds
 * the same numbers.
 *
 * The windows were set by ear on 2026-10-02, the way the Brick's were: a game
 * playing, the register stepped over SSH until Eric called each end.
 *
 * Speaker: full volume is comfortable and does not distort, so position 20 is
 * raw 255. The floor was walked up from the old guess (raw 140, too quiet):
 * 148 and 156 too quiet, 164 too quiet beside 172, and 172 called right for
 * position 1. About 31 dB, so about 1.6 dB a press.
 *
 * Headphones (Apple EarPods): walked up from quiet to the most wanted - full
 * volume was a step too far, raw 244 is the top. The floor was walked down
 * from 172, 6 dB at a time, everything too loud until raw 76. About 63 dB,
 * 3.3 dB a press; EarPods are efficient, and a less sensitive pair will want
 * a different floor, as on the Brick.
 *
 * The constants are the windows that put positions 1 and 20 exactly on those
 * raw values with aout_level_to_raw's rounding: speaker 0-87, headphones
 * 11-188, in attenuation.
 *
 * Kept as ATTENUATION from 255, so the shared aout_level_to_raw - written for
 * the Brick's inverted register, loud end low - lays the positions out with
 * the same rounding. Diatom's Pixel port uses the same numbers and the same
 * arithmetic: a level that crosses the socket has to mean the same thing on
 * both sides. Change one, change the other. */
#define GAIN_CTL      "Master Playback Volume"
#define GAIN_RAW_MAX  255
#define SPK_ATT_TOP   0      /* attenuation at position 20 */
#define SPK_ATT_BOTTOM 87    /* and at position 0, which the cut replaces */
#define HP_ATT_TOP    11
#define HP_ATT_BOTTOM 188
#define VOL_MAX       PLAT_VOL_MAX

/* No USB DAC's volume yet (the Pixel 2 has one, "USB Playback Volume"): the
 * ARC-S's USB host port comes later.
 *
 * HDMI's volume: a software one, "HDMI Playback Volume", which plastron's ALSA
 * config puts in front of the HDMI output (its pcm.hdmi), as the Pixel 2's
 * puts "USB Playback Volume" in front of a DAC; the HDMI card has no mixer of
 * its own. The control is on the RK817's card, which both this and Diatom
 * already have open. 0-255 over -95.625 to 0 dB, 0.375 dB a step, the codec's.
 *
 * The window is a starting guess, to be set by ear on a TV: level 20 at 0 dB,
 * as a TV has its own volume, and level 1 at -40 dB. Diatom's port/arcs.c
 * holds the same numbers; change one, change the other, and asound.conf's
 * min_dB with them. */
#define HDMI_CTL        "HDMI Playback Volume"
#define HDMI_RAW_MAX    255
#define HDMI_DB_MIN     (-9562)  /* hundredths of a dB, as alsa-lib rounds -95.625 */
#define HDMI_DB_STEP    37       /* and 0.375 */
#define HDMI_ATT_TOP    0
#define HDMI_ATT_BOTTOM 107

/* A USB-C DAC's volume (OTG host support, 2026-11-07): as the Pixel 2's, a
 * software one, "USB Playback Volume" on the RK817's card, in front of the
 * DAC in plastron's ALSA config (its pcm.usb), and the DAC's own control set
 * to full when it appears (dac_full). The headphones' window, as on the
 * Pixel 2, since a DAC drives headphones. Diatom's port/arcs.c holds the
 * same numbers; change one, change the other. */
#define USB_CTL         "USB Playback Volume"
#define USB_ATT_TOP     11
#define USB_ATT_BOTTOM  188

/* sysfs, 0-255, 0 dark. The device tree's brightness-levels table sends 1 to 17
 * all to the same output (a PWM duty of 1666 of 25000 ns) and is one-to-one
 * above that, so the Brick's ladder (2, 4, 8, 16, ...) spent its bottom four
 * rungs on one brightness - reported 2026-10-02 as the bottom of the scale
 * sitting still. Driving the PWM directly the same day, 1000 ns was black, so
 * 17 is the floor and stays: Eric wanted dimmer, but not black. The rungs are
 * equal ratios from 17 to 255, about 28% a step, since brightness reads in
 * ratios. Diatom's port holds the same rungs; change one, change the other.
 * (The Pixel 2's. On the ARC-S, whose levels are linear - ROCKNIX's patch
 * 0015 - the floor and rungs are still to be checked by eye.) */
#define BACKLIGHT       "/sys/class/backlight/backlight/brightness"
#define BACKLIGHT_POWER "/sys/class/backlight/backlight/bl_power"
static const unsigned char bright_ladder[] = {
	17, 22, 28, 36, 46, 58, 74, 95, 122, 156, 199, 255
};
#define BRIGHT_MAX ((int)(sizeof bright_ladder / sizeof bright_ladder[0]) - 1)
_Static_assert(BRIGHT_MAX == PLAT_BRIGHT_MAX, "bright_ladder vs PLAT_BRIGHT_MAX");

static int mixer_fd = -1;
static int cur_vol = -1, cur_bright = -1;
/* The output whose level is in use: the headphones when a plug is in, else
 * HDMI when it has the sound (plat_hdmi_audio_present), else the speaker.
 * out_was is the one at the last write, -1 when not known (after a game). */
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


/* The speaker, the headphones and HDMI each keep their own level. The one in
 * use is in its control (the codec's, or HDMI's), which Diatom reads at each
 * handover, as on the Pixel 2; all three are in LEVELS_FILE, in RAM, which
 * this writes with every change and Diatom's port/arcs.c keeps up to date
 * while a game has the keys, so a plug going in or out mid-game brings back
 * that output's level there too. One line, "spk=N hp=N hdmi=N usb=N", -1 for a
 * level not known yet. Change one, change the other. */
#define LEVELS_FILE "/tmp/arcs-levels"

static void levels_file_write(void)
{
	char text[64];
	int fd = open(LEVELS_FILE, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);

	if (fd < 0) return;
	snprintf(text, sizeof text, "spk=%d hp=%d hdmi=%d usb=%d\n",
	         vol_spk, vol_hp, vol_hdmi, vol_usb);
	if (write(fd, text, strlen(text)) < 0) { /* best effort */ }
	close(fd);
}

/* What a game left there: Diatom's last word on the levels */
static void levels_file_read(void)
{
	FILE *f = fopen(LEVELS_FILE, "r");
	int spk, hp, hdmi = -1, usb = -1;

	if (!f) return;
	if (fscanf(f, "spk=%d hp=%d hdmi=%d usb=%d", &spk, &hp, &hdmi, &usb) >= 2) {
		vol_spk  = spk  >= 0 ? clampi(spk,  0, VOL_MAX) : -1;
		vol_hp   = hp   >= 0 ? clampi(hp,   0, VOL_MAX) : -1;
		vol_hdmi = hdmi >= 0 ? clampi(hdmi, 0, VOL_MAX) : -1;
		vol_usb  = usb  >= 0 ? clampi(usb,  0, VOL_MAX) : -1;
	}
	fclose(f);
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

/* alsa-lib makes HDMI's control itself the first time something plays
 * through it, at 0 dB, the loudest there is. Made here first, before Muse or
 * a game can play, it is kept as it is, at the player's level: the Pixel 2's
 * usb_volume_create (src/device/pixel2.c, which says why each step). */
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
/* RikuGame: the DAC's, made at start as HDMI's, whether or not one is in */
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

	mixer_fd = mixer_open();
	if (mixer_fd < 0) fprintf(stderr, "settings: no rk817ext sound card\n");
	jack_open();

	/* The player's last choice wins, as on the Brick, each output's its own;
	 * one never set starts at the other's, or at the database's one volume.
	 * The brightness, failing that, is whatever the panel is already at, to
	 * the nearest rung. */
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

/* A plug going in or out, or the sound going to HDMI or leaving it, brings
 * back that output's own level (one never set takes the level in use), in its
 * own window. Re-applied too after a game, when out_was is forgotten, as on
 * the Brick. */
void plat_audio_jack_poll(void)
{
	int out = out_now(), v;

	if (cur_vol < 0 || out == out_was) return;
	v = *out_level(out);
	apply_volume(v >= 0 ? v : cur_vol);
	levels_save();
}

bool plat_headphones_present(void) { return jack_present() != 0; }

/* A USB-C DAC on the OTG port (2026-11-07): a sound card with a USB id.
 * HDMI is card 0 and the RK817 card 1, so it is card 2, which plastron's ALSA
 * config names in its pcm.usb. Asked several times a frame (aout_now): the
 * file's presence only, and the DAC's own volume turned to full once each
 * time one appears. */
static void dac_full(int card);

/* Not at once: a DAC just enumerated refuses to start a stream for a moment
 * ("unable to start PCM stream", 2026-11-07, plugged in mid-game), and a game
 * sent to it then falls back to the speaker and waits 5 s for its retry. So
 * a card only counts once it has been there DAC_SETTLE_MS. */
#define DAC_SETTLE_MS 1000

bool plat_usb_audio_present(void)
{
	static bool was, ready;
	static unsigned since;
	bool now = access("/proc/asound/card2/usbid", F_OK) == 0;

	if (!now) ready = false;
	else if (!was) since = plat_now_ms();
	else if (!ready && plat_now_ms() - since >= DAC_SETTLE_MS) {
		ready = true;
		dac_full(2);
	}
	was = now;
	return ready;
}

/* A DAC's own playback volumes to their top and its switches on, so the
 * software volume in front of it is the only one that moves: plastron's
 * usbrole does this on the Pixel 2 (package/usbrole/src/usbrole.c, dac_full,
 * where it says why). Not a headset's microphone, monitor or sidetone. */
/* The kernel's list request, in this file's own copies of its structs */
struct px_ctl_elem_list {
	unsigned int offset, space, used, count;
	struct px_ctl_elem_id *pids;
	unsigned char reserved[50];
};
#define PX_CTL_ELEM_LIST _IOWR('U', 0x10, struct px_ctl_elem_list)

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
}

/* HDMI connected (hdmi_cable), to a sink that takes sound, by its EDID as
 * the kernel keeps it (sysfs, the last one read, no probe of the TV): the
 * kernel's own test, drm_detect_monitor_audio, a CTA-861 extension block
 * (tag 2) with its basic-audio bit (byte 3, 0x40) or an audio data block
 * (tag 1) in its data block collection, bytes 4 to byte 2's offset. A DVI
 * monitor, or an HDMI one without sound, has neither, and the sound stays on
 * the device. The Acer XB271HU here: basic audio set (byte 3 is 0xc1).
 *
 * Not the HDMI card's "ELD" control, as at first: that is a copy, made when
 * the cable goes in and when the HDMI sound device opens, and the one made
 * at the plug is empty, as dw-hdmi gives an ELD only while the output is lit.
 * So after an unplug it read no sound until something opened the device,
 * which nothing did, as it read no sound: the music moved to the TV at the
 * first plug and never again (2026-11-01).
 *
 * The cable as it is, not the screen the launcher is on: during a game
 * Diatom follows the cable itself, and the sound has to move with it, as an
 * unplugged HDMI output goes on taking sound without an error. */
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
 * second at most, which also picks up the one a re-plug's probe brings. */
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

/* Files over the USB cable while a computer is on it, Over The Hare otherwise,
 * as on the Brick, the other device with both: the link is up (usb0's carrier)
 * and the cable has power. plastron gives usb0 this address and hands the
 * computer one of its own (S40usbgadget), and its cable_watch lets go of the
 * bus when the cable goes, which is what brings the carrier down. Not by
 * whether Wi-Fi has an address: turning Wi-Fi off leaves one on wlan0, so Down
 * To The Wire never came (2026-11-02). Two small reads, asked as menus are built.
 *
 * Still true for a moment after plat_cable_reconnect, whose own drop of the link
 * isn't the cable going: Down To The Wire asks as it opens, straight after
 * one, and would say it had gone. */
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

/* The USB controller lets go of the cable and takes it again, so the computer
 * sees a new device plugged in. Seen 2026-10-08: the Mac dropped the Pixel as
 * if unplugged while the controller here went on saying "configured" and never
 * offered itself again; a restart was the only way back. A third of a second
 * apart, long enough for the computer to notice it went. */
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

/* Wi-Fi and Bluetooth are on the board, the two halves of an RTL8821CS, both
 * built into plastron's kernel (rtw88, and the H5 UART driver). wlan0 is
 * there from boot, asked for as the Pixel 2 asks for it; one access() as
 * menus are built.
 *
 * Bluetooth is the hardware, always there, as on the Brick (brick.c says
 * true too), and never hci0: hci0 is Bluetooth ON. plastron's
 * /etc/init.d/bluetooth stop takes it away (the chip unbound from its
 * driver, as the Brick's has none while off), and a test for it hid the menu
 * once Bluetooth was off, so it couldn't be turned on again (2026-11-01).
 * Whether it is on is bt.c's to ask (bt_status). The Bluetooth menu and the
 * headsets are TortOS's own, as on the Brick (src/bt.c, src/btvol.c), with
 * the Brick's part of launch.sh. */
bool plat_has_wifi(void)      { return access("/sys/class/net/wlan0", F_OK) == 0; }
bool plat_has_bluetooth(void) { return true; }

/* No: with Bluetooth off there is no adapter (hci0 goes with it, above), and
 * A on the Bluetooth screen brings it up at once (bt_up, plastron's
 * /etc/init.d/bluetooth start, under a second), so the screen says "A: turn
 * on" and reads "off" rather than its "at the next boot" and "no adapter"
 * (bt_menu.h). */
bool plat_bt_on_needs_reboot(void) { return false; }

/* FUNCTION with volume up or down (key_event). */
bool plat_brightness_on_volume(void) { return true; }

/* No: the ARC-S's lights are plastron's batleds' (charging, low battery,
 * power), so the level is shown on screen. */
bool plat_battery_lights(void) { return false; }

/* ---- battery ---- */

/* A level written to /tmp/tortos_fake_batt stands in for the gauge, off the
 * charger, for testing the low and empty battery: written from a shell, so it
 * can change while a game runs, and gone at power-off. */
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
