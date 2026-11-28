/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TORTOS_PLATFORM_H
#define TORTOS_PLATFORM_H

#include <SDL.h>
#include <stdbool.h>
#include <time.h>

/* Everything that knows which device it is running on sits behind this file:
 * the display, the buttons, the panel backlight, the codec, the battery, and
 * the pipe to the resident emulator. The rest of TortOS talks to this file and
 * to SDL, and to nothing else.
 *
 * Behind it: platform.c and resident.c, which every device shares, and one
 * device file, src/device/<name>.c, chosen by DEVICE= at build time (the
 * Brick's is brick.c). device.h is the seam between those two halves. */

#define TORTOS_SCREEN_W 1024
#define TORTOS_SCREEN_H 768

/* launch.sh polls for this and powers the device down when it appears. */
#define TORTOS_POWEROFF_FLAG "/tmp/tortos_poweroff"

/* Overridable at runtime so the launcher can be pointed at a test tree. */
extern const char *P_ROOT;     /* /mnt/SDCARD/TortOS      */
extern const char *P_CARD;     /* /mnt/SDCARD             */
extern const char *P_ROMS;     /* /mnt/SDCARD/Roms        */
extern const char *P_USERDATA; /* RikuGame: /mnt/SDCARD/.userdata/brick, pixel2 or arcs */
extern const char *P_SHARED;   /* /mnt/SDCARD/.userdata/shared */
extern const char *P_WEB;      /* /mnt/SDCARD/TortOS/res/web - Hare's page */
extern const char *P_FONT;     /* the UI typeface          */
void paths_init(void);

typedef enum {
	IN_LEFT, IN_RIGHT, IN_UP, IN_DOWN,
	IN_ACCEPT, IN_BACK, IN_X, IN_Y,
	IN_L1, IN_R1, IN_START, IN_SELECT, IN_MENU,
	IN_VOLUP, IN_VOLDN, IN_BRIGHTUP, IN_BRIGHTDN,
	IN_POWER,
	IN_COUNT,
	IN_NONE = -1,
} in_button;

typedef struct {
	bool   down[IN_COUNT];
	bool   pressed[IN_COUNT];   /* this frame only */
	Uint32 down_since[IN_COUNT];
	Uint32 last_repeat[IN_COUNT];
	bool   quit_requested;
} in_state;

bool plat_video_init(void);
void plat_video_quit(void);
SDL_Renderer *plat_renderer(void);
unsigned plat_now_ms(void);

/* The screen, as TortOS draws it: always TORTOS_SCREEN_W x TORTOS_SCREEN_H,
 * landscape. Every frame is shown with plat_present, and drawing goes back to
 * the screen from an offscreen texture with plat_draw_to_screen - never
 * SDL_RenderPresent or SDL_SetRenderTarget(r, NULL) directly. On the Brick
 * the screen is the window and those two are exactly the SDL calls. A device
 * whose panel is another size or turned draws into a texture of this size
 * instead, and fits it to the panel at present. */
void plat_present(void);
void plat_draw_to_screen(void);

bool plat_input_init(void);
void plat_input_quit(void);
void plat_input_poll(in_state *st);
void plat_input_flush(void);
/* Once, just before the shelf's first frame: throw away whatever input the
 * boot produced, so nothing pressed while the device came up is honored, and
 * leave `st` empty. How long that takes depends on the device - on one whose
 * input arrives in bursts as it starts, settling means waiting them out. */
void plat_input_settle(in_state *st);
bool in_repeat(in_state *st, in_button b);

/* Tell the input layer the process is going away. The next plat_input_poll
 * raises quit_requested, which every loop already checks. */
void plat_terminate(void);

/* Run a child to completion, watching the power button while it runs.
 * envkv is a NULL-terminated array of "KEY=value" strings added to this
 * process's own environment, or NULL for that environment alone. */
int  plat_run(char *const argv[], const char *const envkv[], const char *workdir);
bool plat_run_power_pressed(void);
/* Say that something equivalent to a power press has happened, for the paths
 * the evdev watchdog cannot see: a screen the launcher is drawing over a
 * paused game, where plat_resident_wait is not running and so nothing is
 * reading the power key. Auto Off expiring in the in-game menu is exactly
 * that. Cleared with the flag, at the start of the next game. */
void plat_note_power_pressed(void);

/* Start a child and forget it: it outlives this process and leaves no zombie
 * behind. This is how a resident emulator that has died gets started again. */
bool plat_spawn_detached(char *const argv[], const char *const envkv[],
                         const char *workdir);

/* The resident emulator. plat_resident_send() hands over a game and returns
 * at once - the launcher draws nothing over the load, because it and the
 * emulator presenting together wedges the display (see launch() in main.c),
 * and a warm launch leaves nothing to cover anyway; plat_resident_wait()
 * blocks until the game is over - or, on the Diatom transport, until the
 * player opens the in-game menu, which the launcher draws (the emulator hands
 * the display over rather than drawing its own).
 *
 * One transport: Diatom's socket protocol, where peer death is EOF, the stop
 * signal is a message, and the reply is a line saying what actually happened.
 * TORTOS_DIATOM_SOCKET overrides the path for tests. */
#define RES_DEAD   0   /* emulator missing, dead, or the game never started */
#define RES_EXIT   1   /* the game ran and is over */
#define RES_PAUSED 2   /* Diatom only: menu open, the launcher owns the display */
const char *plat_resident_socket(void);
bool plat_resident_ready(void);
/* plat_resident_ready, waiting up to max_ms for a Diatom that is running but
 * not answering yet (still starting); false at once when none is running. */
bool plat_resident_await(unsigned max_ms, unsigned *waited_ms);
/* `console` is a RetroAchievements console id and `cheevos` a set file for
 * Diatom to watch; 0 and NULL mean the game has no achievements, which is the
 * ordinary case.
 *
 * Eight positional arguments, five of them paths, is one past comfortable -
 * the call already passes the same state path twice in a row. A struct is the
 * next change to this function, not a further parameter. */
bool plat_resident_send(const char *tag, const char *core, const char *rom,
                        const char *resume, const char *exit_state,
                        const char *preview,
                        int console, const char *cheevos);
int  plat_resident_wait(void);

/* Called from inside plat_resident_wait when Diatom reports an achievement
 * unlocked. A callback rather than a queue because the wait blocks: anything
 * buffered would have to be sized against a play session, and this has nothing
 * to size. NULL to stop. */
void plat_resident_on_unlock(void (*fn)(int id));

/* Called from inside plat_resident_wait when Diatom reports its fast-forward
 * step, 1 to 4: RikuGame: while Select+R1 is held, and 1 when let go. A
 * callback for the unlock's reason. NULL to stop. */
void plat_resident_on_speed(void (*fn)(int x));

/* RikuGame: rewind-speed callback, 0 off or 1-4. NULL unregisters it. */
void plat_resident_on_rewind(void (*fn)(int x));

/* RikuGame: Diatom's lines that are ours to read: HOTKEY (quick saves, the
 * performance overlay), the SAVED, LOADED and ERROR replies to a quick save
 * (src/rikugame_quicksave.h) and DISCS (src/rikugame_discs.h). NULL
 * unregisters it. */
void plat_resident_on_quick(void (*fn)(const char *line));

/* Called from inside plat_resident_wait roughly ten times a second, which is
 * the rate its socket poll already runs at. For work the launcher wants to do
 * WHILE a game is running and cannot do anywhere else, because this process is
 * blocked here for the whole session.
 *
 * Must not block. This loop is also the power button's watchdog, and the one
 * control that always has to work stops working for as long as anything here
 * takes. NULL to stop. */
void plat_resident_on_tick(void (*fn)(void));
/* Asked from the same loop: whether the battery is too low to go on. When it
 * says so the game is ended exactly as by the power button: STOP, so it saves
 * on its way out, and the launcher's after-the-game check powers the device
 * off. Must not block, for the same reason. NULL to stop. */
void plat_resident_on_battery_empty(bool (*fn)(void));
/* Diatom only: one protocol line (RESUME, STOP, SAVE\tpath=...), newline added. */
bool plat_resident_line(const char *fmt, ...);
/* Whether the game should be heard - Diatom's QUIET. Sent when it changes, and
 * before every RUN whether it changed or not, so it is safe to call as often
 * as the answer might have moved. */
void plat_resident_quiet(bool on);
/* Whether Diatom draws the low-battery disc over the game - its LOWBATTERY:
 * 0 none, 1 steady, 2 blinking. Sent like quiet: on a change, and before
 * every RUN. */
void plat_resident_low_battery(int level);
/* Which ears hear what - Diatom's CHANNELS: "stereo", "mono", "left" or
 * "right", already decided for where Diatom's sound goes (src/audioout.h).
 * Sent like quiet: on a change, and before every RUN. */
void plat_resident_channels(const char *mode);
/* Where Diatom says its sound actually is, which may not be where it was asked
 * to put it - a sink that will not open, or one that died, makes the port fall
 * back and report the fallback. False until it has said. */
bool plat_resident_audio(char *out, size_t cap);
/* Forget that report: a SETAUDIO has just gone, and until Diatom answers it -
 * its audio_set always does - what it said last describes the moment before. */
void plat_resident_audio_asked(void);
/* The volume Diatom last reported while a game runs - an index on its own
 * ladder, with the ladder's length in *count - or -1 when it has said nothing
 * since the game started. It is applied to this side only when the game ends
 * (see d_apply_levels), so a headset that has to follow the keys DURING a game
 * reads it here. */
int  plat_resident_volume(int *count);
/* Increments each time the launcher connects to a resident emulator. Anything
 * the launcher pushed into the last one has to be pushed into a new one. */
unsigned plat_resident_generation(void);
/* Path from the most recent PREVIEW message, or "" - the menu's backdrop. */
const char *plat_resident_last_preview(void);
/* Core options the launcher wants applied to every game, read once from
 * the coreopt. namespace. Diatom keeps no per-core knowledge (its register
 * section 12), so the per-core opinions live here. Each entry is a whole
 * "key=value" string; a core that does not declare the key ignores it.
 * Applied BEFORE the game loads, because options marked (Restart) are read at
 * retro_load_game and setting one afterwards does nothing until next launch. */
int         plat_coreopt_count(const char *tag);
/* RikuGame: after a coreopt.* row changed: they are read again before the next launch */
void        plat_coreopts_changed(void);
/* Device-selected Display options for a tag/core: key, label, default and
 * labeled values. Default: none. */
/* Optional semicolon-separated companion key=value settings. The preset
 * key is kept for the menu; companions apply live and before each launch. */
typedef struct { const char *value, *label, *more; } plat_opt_value;
typedef struct {
	const char *key, *label, *dflt;
	int nvalues;
	const plat_opt_value *values;
} plat_opt;
const plat_opt *plat_options(const char *tag, const char *core, int *count);
const char *plat_coreopt(const char *tag, int i);
/* The turbo map for this system, or NULL. */
const char *plat_turbo_map(const char *tag);
/* Optional tag/core-specific input map replacing the turbo map; NULL keeps
 * the existing fallback. */
const char *plat_input_map(const char *tag, const char *core);

/* The Looks this device's Diatom draws, for the in-game menu's Look row (each
 * system's default is plat_look_default's): each one's name in SETDISPLAY's filter field and its label.
 * Optional, with a weak default in platform.c: none, and no row. */
typedef struct { const char *name, *label; } plat_look;
const plat_look *plat_looks(int *count);
/* Which of them a system starts on until the player chooses one. */
int plat_look_default(const char *tag);
/* Optional BMP of the composed paused output, including shader and overlay.
 * NULL uses the core-frame fallback. */
const char *plat_pause_screen(void);
/* The paused image, drawn dimmed outside TortOS's 4:3 frame; NULL clears it
 * when the menu closes. */
void plat_pause_sides(const char *path);
/* The running core's name and version, as the emulator gave them, for the
 * in-game Info; false when the device doesn't know. */
bool plat_core_named(char *buf, size_t n);

/* RikuGame: controller-option descriptors for shelf/game Controllers screens.
 * Default: none. */
const plat_opt *plat_pad_options(const char *tag, const char *core, int *count);

/* RikuGame: fill up to max player label/device rows and return the count.
 * NULL rows counts only; return 0 with no external controllers or claims. */
#define PLAT_PLAYER_TEXT 64
int  plat_players(char (*rows)[2][PLAT_PLAYER_TEXT], int max);
/* Disconnected-player bitmask; bit 0 is player 1. */
int  plat_players_off(void);
/* Up to max connected, unclaimed controller names, and their count.
 * Claims begin on an in-game press; default: none. */
int  plat_pads_unjoined(char (*names)[PLAT_PLAYER_TEXT], int max);
/* A newly pressed external controller's key/name for reassignment, or
 * false. */
#define PLAT_PLAYER_KEY 96
bool plat_pad_pressed(char *key, size_t kn, char *name, size_t nn);
/* RikuGame: a controller that just went, once, as a line to show on the
 * shelf ("Player 2's controller lost connection"); false if none. None by
 * default. */
bool plat_pad_gone_note(char *msg, size_t n);
/* RikuGame: a game is about to start, its system's tag, its core and its
 * file: for core options that depend on the game, added through
 * plat_output_coreopts (the 4-Player Adapter's Auto, by the ROM's CRC32), and
 * the core's disc mark. Nothing by default. */
void plat_game_starting(const char *tag, const char *core, const char *rom);
/* RikuGame: the game has ended and the shelf is back (after a crash too).
 * Nothing by default. */
void plat_game_ended(void);
/* Connected external-controller count, excluding built-in controls. */
int  plat_pads_connected(void);
/* RikuGame: the Controllers page's "Ext. Cont. Joins As": 1 (the
 * first external controller pressed joins player 1, beside the device's own)
 * or 2 (player 2: the device alone is player 1); 0 where there is no such
 * row. Set: kept, and told to the game. None by default. */
int  plat_pads_first(void);
/* RikuGame: whether the device has a performance overlay (its emulator's
 * port draws one; src/rikugame_perf.h), and the choices changed: told to
 * the emulator. None by default. */
bool plat_perf(void);
/* RikuGame: a recording asked to be replayed, taken (src/rikugame_replay.h).
 * None by default. */
struct rg_replay_req;
bool plat_replay_request(struct rg_replay_req *rq);
/* RikuGame: the recording the next plat_resident_send replays (RUN's
 * replay=), NULL or "" for none; that send takes it */
void plat_resident_replay(const char *base);
void plat_perf_changed(void);
/* RikuGame: the disc mark a shelf's core can drive (rg_core_disc_mark), 0
 * for none; whether it is shown (Disc Access), kept on the device and told to
 * the emulator. None by default. */
int  plat_disc_mark(const char *tag, const char *core);
bool plat_disc_access(void);
void plat_disc_access_set(bool on);
/* RikuGame: whether this device can update itself from the release feed.
 * False hides System Update and stops the background check. True by default. */
bool plat_system_update(void);
void plat_pads_first_set(int player);
/* Controller keys for players; keys[0] joins built-in player 1, empty meaning
 * local only. They apply when gameplay resumes. */
void plat_players_assign(char (*keys)[PLAT_PLAYER_KEY], int n);
/* Takes the last controller-loss player bitmask; bit 0 is player 1, 0 means
 * none. */
int  plat_players_lost(void);
/* A display mode this device doesn't offer, by DMODES' name: left out of the cycle. */
bool plat_dmode_hidden(const char *name);
/* RikuGame: display settings kept per output (src/rikugame_output.h). On
 * the output whose settings are its own (HDMI), turn a plain key such as
 * "look.SFC" into that output's key, in place, and say so; false for a key
 * the device keeps the same everywhere. None by default. */
bool plat_output_key(char *key, size_t n);
/* RikuGame: what that output starts from for a plain key never set there;
 * false for none. None by default. */
bool plat_output_default(const char *key, char *out, size_t n);
/* RikuGame: the core options the current output sets on its own, each
 * through add(tag, "option=value"), for the list sent at launch; the
 * device's others come from library.db as before. None by default. */
void plat_output_coreopts(void (*add)(const char *tag, const char *kv));
/* Current overlay label, including Off; NULL when unavailable on this output
 * or system. */
const char *plat_overlay_label(const char *tag);
/* The longest label this system's row can show, for the menu's width. */
const char *plat_overlay_widest(const char *tag);
/* Next or previous for this system, kept, and told to the game. */
void plat_overlay_step(const char *tag, int d);
/* Sends the game this system's overlay, before each game and each change */
void plat_overlay_apply(const char *tag);
/* RikuGame: the game paused only so the settings could follow the screen (a
 * cable during play, on the RG ARC-S): true once, and the launcher, having
 * sent the new screen's settings, resumes it without the menu. False by
 * default, and when a controller went too (the menu says whose). */
bool plat_output_paused(void);
/* Current HDMI mode label, or NULL without a choice. Stepping requests
 * display rebuild through plat_display_changed. */
const char *plat_hdmi_mode_label(void);
void plat_hdmi_mode_step(void);

/* Where Diatom is actually drawing the game, from its DISPLAY message. False
 * until it has said, which is the standalone path and the first moments of a
 * launch. Cached rather than asked for: Diatom reports it from the one place
 * its mode or rect can change, settling included, so the last one heard is
 * current. */
bool plat_resident_rect(SDL_Rect *out);
/* Read replies for up to timeout_ms, stopping as soon as a DISPLAY arrives.
 * For changing the mode from the in-game menu: Diatom answers a SETDISPLAY with
 * the new rect, and the menu wants it now so its backdrop can redraw where the
 * game is about to be, rather than on the next wait after resuming. A missed
 * reply costs a stale backdrop, never a hang. */
bool plat_resident_sync_rect(int timeout_ms);

void plat_request_poweroff(void);

/* The two level scales, stated once. TortOS shares them verbatim with
 * launch.sh and with Diatom, so a level crossing the socket needs no
 * conversion - which only holds while every place that rescales a level agrees
 * on the top of the range, so they live here rather than beside the ladder
 * table that only the settings code can see. */
#define PLAT_VOL_MAX     20   /* 21 positions, 0..20 */
#define PLAT_BRIGHT_MAX  11   /* a 12-rung geometric ladder, 0..11 */

/* Levels come from the settings database: seeded from the shipped defaults on
 * first run, then overwritten by every nudge of the rocker. There is no longer
 * a saved value and a fallback to reconcile, which is why this takes nothing -
 * it used to be handed the config defaults so the precedence rule lived in one
 * place, and now the precedence has nowhere to disagree with itself. */
void plat_settings_init(void);
int  plat_volume_get(void);
int  plat_brightness_get(void);
void plat_volume_nudge(int delta);
void plat_brightness_nudge(int delta);
void plat_volume_set_pct(int pct);
void plat_brightness_set(int level);

/* The panel's backlight off or on, leaving the brightness level as it was -
 * Muse's pocket lock. Off is the display engine's own switch, not a black
 * frame: measured 2026-09-30, it takes a book playing from about 470 mA to
 * 300, where a dark picture would leave the light burning. On comes back at
 * the level it had. Nothing on the host. */
void plat_backlight(bool on);
/* Headphones and the speaker want different volume ladders - the jack covers
 * 61 dB where the speaker covers 45 - so the level has to be re-applied when a
 * plug goes in or comes out, not merely at the next volume press. Call from a
 * periodic path; it is one ioctl and writes nothing unless the state changed.
 * A no-op on the host. */
void plat_audio_jack_poll(void);

/* The hardware mute switch. plat_mute_poll reads it and returns true on the
 * frame it CHANGED, so a caller can tell a running game; plat_muted answers
 * the current position. Muting the launcher's own audio is handled inside. */
/* `own_volume` is false while a game is running: Diatom owns the level then,
 * so only the speaker switch may be touched and never the gain. */
bool plat_mute_poll(bool own_volume);
bool plat_muted(void);

/* Is a cable in the headphone jack? SW_HEADPHONE_INSERT on the codec's input
 * node, the same switch the volume ladder above already follows.
 *
 * Exposed because Diatom puts the choice of OUTPUT in the launcher, and a
 * cable outranks everything else (src/audioout.c). The port keeps reading the
 * switch for its own reason - which volume window to use - so both halves ask
 * the hardware rather than one telling the other something it could get wrong. */
bool plat_headphones_present(void);

/* A USB sound card is plugged in: a USB-C DAC, where the port can be a host.
 * False on a device whose port can't be one safely (the Brick). */
bool plat_usb_audio_present(void);

/* RikuGame: the picture is on HDMI, to a TV or monitor that takes sound: the system's
 * "hdmi" device reaches it (src/audioout.h, below Bluetooth, above the
 * speaker). Optional, with a weak default in platform.c that says no, for a
 * device with no HDMI output (the Brick, the GKD Pixel 2). */
bool plat_hdmi_audio_present(void);

/* The screen to draw on has changed under the launcher (an HDMI cable put in
 * or taken out): true until the screen is built again, which the main loop and
 * the menus then do, as after a game run without the resident, so
 * plat_video_init picks the new one. Polled every pass at the shelf and in the
 * menus; cheap. Optional, with a weak default in platform.c that says no, for
 * a device with one screen. */
bool plat_display_changed(void);

/* Files move over the USB cable rather than Wi-Fi: the device's USB port is a
 * network link to a computer (the GKD Pixel 2). True, with the address a
 * browser opens (addr may be NULL); false on a device that moves files over
 * Wi-Fi. */
bool plat_cable_link(char *addr, size_t n);
/* A fresh connection over that cable, as if it were plugged in again: the
 * transfer screen asks for one as it opens, since a computer can drop the
 * link while the device goes on believing it is up. Nothing on a device with
 * no cable link. */
void plat_cable_reconnect(void);
/* The charger held to a gentle rate while files move over that cable (on),
 * and back to what it was (off): for a device whose data over the cable breaks
 * while it charges hard (the Brick). Nothing elsewhere. */
void plat_cable_slow_charge(bool on);

/* This device's name as TortOS's releases spell it in their file names:
 * "brick", "pixel2". */
const char *plat_device_name(void);

/* Hand the device to the updater once .update/request is written: init runs
 * the shutdown and then the updater in its place (tools/tortos-update). True
 * once init has been told; false, with nothing done, where there is no
 * updater to hand to (a system from before it, or the desktop build). */
bool plat_update_handoff(void);
/* kind: 1 = brightness, 2 = volume */
void plat_osd_show(int kind, int val, int max);
void plat_draw_osd(SDL_Renderer *r);
/* When the volume or brightness line will next change on its own - the moment
 * it is due to disappear - or UINT32_MAX while none is showing.
 *
 * It does not fade: it is drawn solid until OSD_WINDOW_MS after the last press
 * and then simply not drawn. So a launcher that only redraws when something
 * changes needs exactly one more frame, at that moment, or the line would
 * stay on screen until the next unrelated redraw. */
Uint32 plat_osd_until(void);

bool plat_battery(int *pct, bool *charging);

/* The battery's voltage in mV, false if it can't be read. A voltage written
 * to /tmp/tortos_fake_batt_mv stands in for it, as /tmp/tortos_fake_batt does
 * for the level. */
bool plat_battery_mv(int *mv);

/* The device's last minutes by voltage, in mV: the low-battery dot blinks at
 * or below the first, and the device saves a running game and powers off at
 * or below the second. 0 where the device goes by the gauge's level instead
 * (BATT_CRITICAL_PCT, BATT_EMPTY_PCT in main.c). */
int plat_battery_critical_mv(void);
int plat_battery_empty_mv(void);

/* Whether the device has a Wi-Fi or Bluetooth radio at all - not whether it
 * is on. A radio that is off is the player's to turn on; a device without one
 * hides everything that needs it (src/sys_menu.h). */
bool plat_has_wifi(void);
bool plat_has_bluetooth(void);

/* Whether brightness is FUNCTION with the volume keys, the device having no
 * brightness keys of its own. What MENU > Controls calls them (controls.h). */
bool plat_brightness_on_volume(void);

/* Whether the device shows the battery on lights of its own, L2 with R2
 * flashing the level there outside a game (the Pixel 2's four side lights,
 * which plastron's gauge drives). What MENU > Controls says. */
bool plat_battery_lights(void);

/* Date & Time (src/clock.h). Set the clock to `t`, and the hardware clock with
 * it, which keeps the time while the device is off: the Pixel 2 has nothing
 * else to set it from. False if the system clock would not take it. */
bool plat_clock_set(time_t t);

/* Times read as local time in zone `id` from now on, in this process: a zone
 * database name such as "America/New_York". The setting itself is the
 * library database's "timezone". */
void plat_clock_zone(const char *id);

#endif
