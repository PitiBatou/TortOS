#!/bin/sh
# TortOS on the Anbernic RG ARC-S. plastron's init starts this once the
# card's games partition is mounted at /mnt/SDCARD.
#
# The Pixel 2's launch.sh (sd/pixel2/launch.sh), with the ARC-S's own user
# data and Mesa's shader cache on the card, and the Brick's Bluetooth
# (sd/brick/launch.sh): the ARC-S has Wi-Fi and Bluetooth on the board.

TORTOS_DIR=/mnt/SDCARD/TortOS
SDCARD=/mnt/SDCARD

export BIOS_PATH=$SDCARD/Bios
export ROMS_PATH=$SDCARD/Roms
export SAVES_PATH=$SDCARD/Saves
export CORES_PATH=$TORTOS_DIR/cores
export USERDATA_PATH=$SDCARD/.userdata/arcs
export SHARED_USERDATA_PATH=$SDCARD/.userdata/shared
export LOGS_PATH=$USERDATA_PATH/logs
export HOME=$USERDATA_PATH
export TORTOS_DIATOM_SOCKET=/tmp/diatom.sock
# RikuGame: external pads' layouts, read by SDL in TortOS and diatom alike
# (src/device/arcs_pads.h)
export SDL_GAMECONTROLLERCONFIG_FILE=$TORTOS_DIR/res/controllers/gamecontrollerdb.txt
# Mesa keeps the shaders it compiles here, for the launcher and Diatom alike,
# so they aren't compiled again at every start: the root is read-only, where
# its own default would be. Kept to 64 MB (Mesa's default limit is 1 GB).
export MESA_SHADER_CACHE_DIR=$USERDATA_PATH/mesa-shader-cache
export MESA_SHADER_CACHE_MAX_SIZE=64M
# .asoundrc named as a top-level ALSA config file, and not only reached through
# alsa.conf's @hooks load: alsa-lib re-reads its config at the next open when a
# file in this list changes, and never checks files a hook loaded. So a headset
# paired after Diatom or Muse started, whose PCM bt_write_asoundrc has just
# added, was `Unknown PCM` to both until they restarted (measured 2026-09-25).
export ALSA_CONFIG_PATH=/usr/share/alsa/alsa.conf:$HOME/.asoundrc

# Everything up to the launcher is on the boot's critical path, so it is done
# with the shell's own built-ins wherever one will do: every helper program
# (mkdir, pidof, rm, cut) is a process start, 5 to 15 ms each on this CPU
# while the rest of the boot runs, and they added up to 93 ms before the
# launcher started (measured 2026-10-01).

# Only on a fresh card are any of these missing
for d in "$BIOS_PATH" "$ROMS_PATH" "$SAVES_PATH" "$USERDATA_PATH" "$LOGS_PATH" \
         "$SHARED_USERDATA_PATH"; do
	[ -d "$d" ] || mkdir -p "$d"
done

# The shipped Filters (Sharp, Scanlines, LCD Grid, Modern), from this payload to where shaders live,
# each only if it's gone, so one a player changed stays theirs
for f in "$SDCARD/TortOS/looks/"*.glsl; do
	[ -f "$f" ] || continue
	[ -f "$USERDATA_PATH/looks/${f##*/}" ] && continue
	mkdir -p "$USERDATA_PATH/looks" && cp "$f" "$USERDATA_PATH/looks/"
done

# One log per boot, carrying the launcher and everything it starts. Ten boots
# kept: this one and tortos.log.1 to .9, newest first. One wasn't enough: a
# player's report can come several reboots after the fault. Only the last
# boot's log is moved out of the way here; the older ones shift along in the
# background, where nothing waits on them (in line, the renames took 260 ms of
# the boot on TrimUI's firmware, measured 2026-10-02).
LOG=$LOGS_PATH/tortos.log
[ -f "$LOG" ] && mv -f "$LOG" "$LOG.prev"
: > "$LOG"
(
	i=9
	while [ $i -gt 1 ]; do
		[ -f "$LOG.$((i - 1))" ] && mv -f "$LOG.$((i - 1))" "$LOG.$i"
		i=$((i - 1))
	done
	[ -f "$LOG.prev" ] && mv -f "$LOG.prev" "$LOG.1"
) &

# The settings this script needs before TortOS runs, which TortOS writes out
# for it, as on the Brick. The default is for a fresh card's first boot.
WIFI=0
BLUETOOTH=0
BOOT_ENV=$USERDATA_PATH/boot.env
[ -f "$BOOT_ENV" ] && . "$BOOT_ENV"

# Wi-Fi on, as the Brick does at boot, when it was left on and an adapter is
# in (wifi_follow, below): the supplicant rejoins a saved network by itself,
# and once it has, the DHCP client, started exactly as src/wifi.c starts it
# (the same PID file, no -q, so it stays and renews the lease), so TortOS
# finds it running rather than starting a second. /etc/init.d/wpa_supplicant
# stops it with Wi-Fi.
WPA_SOCK=/var/run/wpa_supplicant
DHCP_PID=/var/run/udhcpc.wlan0.pid
wifi_on() {
	/etc/init.d/wpa_supplicant start > /dev/null 2>&1 || {
		echo "wifi: no adapter, or it did not come up" >> "$LOG"
		return 1
	}
	i=0
	while [ $i -lt 25 ]; do
		if wpa_cli -p $WPA_SOCK -i wlan0 status 2> /dev/null |
		   grep -q '^wpa_state=COMPLETED'; then
			p=$(cat $DHCP_PID 2> /dev/null)
			[ -n "$p" ] && [ -d "/proc/$p" ] && return 0
			udhcpc -i wlan0 -S -t 5 -T 7 -b -p $DHCP_PID > /dev/null 2>&1
			return 0
		fi
		sleep 1
		i=$((i + 1))
	done
	echo "wifi: no saved network joined after ${i}s" >> "$LOG"
}

# Bluetooth at boot, when it was left on, as on the Brick (sd/brick/launch.sh,
# where this section comes from): the system's script brings it up (dbus,
# bluetoothd, bluealsa; the kernel attached the chip at boot), then the
# reconnect loop below. Off needs nothing: the radio is off from power-on.
bt_on() {
	/etc/init.d/bluetooth start > /dev/null 2>&1 || {
		echo "bt: Bluetooth did not come up" >> "$LOG"
		return 1
	}
	# The headsets' PCMs again, now that their bonds can be read: they live on
	# plastron's state partition, which Bluetooth's start mounts, so the write
	# before start_resident found none. The emulator and Muse see the new
	# file at their next open (ALSA_CONFIG_PATH, above)
	command -v bt_write_asoundrc > /dev/null && bt_write_asoundrc
	# The reconnect loop is bt_follow's (below), not started here: on the
	# ARC-S the stack is as often started later, from TortOS's menu
}

# Whether bluealsa has an A2DP stream for this address yet. The link comes up
# first and the stream a moment after, and a headset published in between
# is one that nothing can open: Muse got `No such device` and fell back to
# the speaker, and stayed there until something happened to re-send the
# route (seen 2026-09-26, switching to the OpenFit). -l lists each device's
# PCMs under its own line, so the A2DP line has to be under THIS one's.
bt_a2dp_ready() {
	bluealsa-aplay -l 2> /dev/null |
		awk -v m="$1" '/^hci/ { on = index($0, m) > 0 } on && /A2DP/ { f = 1 } END { exit !f }'
}

# Keep a remembered headset connected, so powering it on reconnects it wherever
# you are rather than only at a screen that happens to be watching. And tell
# TortOS where the sound can go, in /tmp/tortos_btsink.
#
# Trusted devices with a key only, from bluetoothd's own /var/lib/bluetooth/
# <adapter>/. Judge success by `info`, never by the return of `connect`:
# bluetoothctl reports Failed for a2dp even when the link came up.
bt_reconnect() {
	adapter=$(hciconfig hci0 2> /dev/null | sed -n 's/.*BD Address: \([0-9A-F:]*\).*/\1/p')
	[ -n "$adapter" ] || return 0
	latest=
	prev_links=
	soon=0
	while :; do
		connected=
		bonds=
		for d in /var/lib/bluetooth/"$adapter"/*:*; do
			[ -d "$d" ] || continue
			grep -q '^Trusted=true' "$d/info" 2> /dev/null || continue
			# And a key, or it is not a bond: a memory-only pairing leaves
			# Trusted behind with no key after a restart, and dialing that
			# every pass connected it for four seconds at a time and published
			# a sink each time. See bond_name in src/bt.c.
			grep -q '^\[LinkKey\]' "$d/info" 2> /dev/null || continue
			# RikuGame: and something to play sound on. A controller (HID,
			# 00001124, and no Audio Sink, 0000110b) reconnects by itself;
			# dialed every pass while it slept, the radio paged it so often
			# that a scan found nothing (2026-11-07, a DualShock 4 not seen),
			# and a connected one would be taken for the headset below
			grep -q '^Services=.*00001124-' "$d/info" 2> /dev/null &&
				! grep -q '^Services=.*0000110b-' "$d/info" 2> /dev/null && continue
			bonds="$bonds $(basename "$d")"
		done
		# Whoever is already connected first, and nobody dialed while one is:
		# `connect` takes about five seconds to give up on a headset that is
		# off, and walking in address order made a live headset wait on a dead
		# one (measured 2026-09-25).
		#
		# And with two connected, the one connected LAST, as a phone does. The
		# order is kept here, pass to pass: a bond connected now and not last
		# pass, or on a different link handle (a reconnect), is the latest. Not
		# the handle's value itself, which is reused. A connect from the
		# Bluetooth screen asks for a pass at once, so the headset chosen there
		# takes the sound within a second.
		cons=$(hcitool con 2> /dev/null)
		links=
		for mac in $bonds; do
			bluetoothctl info "$mac" 2> /dev/null | grep -q 'Connected: yes' || continue
			h=$(echo "$cons" | sed -n "s/.*ACL $mac handle \([0-9]*\).*/\1/p" | head -1)
			links="$links $mac/$h"
			case " $prev_links " in *" $mac/$h "*) ;; *) latest=$mac ;; esac
		done
		prev_links=$links
		# The latest while it stays connected; when it goes, one that has not.
		case "$links " in
		*" $latest/"*) connected=$latest ;;
		*) set -- $links; connected=${1%%/*} ;;
		esac
		# Nothing connected: say so NOW, before dialing. Dialing a headset that
		# is off takes about five seconds each, and a song that had failed over
		# to the speaker stayed there when its headset came back meanwhile
		# (seen 2026-09-25).
		[ -n "$connected" ] || rm -f /tmp/tortos_btsink
		for mac in $bonds; do
			[ -z "$connected" ] || break
			bluetoothctl connect "$mac" > /dev/null 2>&1
			# Judge by info, NEVER by the return. Trusting the return published
			# "no sink" while a headset was connected, and every flip reopens
			# Diatom's audio device: nine route changes and 407236 dropped
			# audio frames in one game (2026-09-05).
			sleep 1
			bluetoothctl info "$mac" 2> /dev/null | grep -q 'Connected: yes' &&
				connected=$mac
		done
		# A file rather than TortOS asking, because asking means forking
		# bluetoothctl out of a large process. This loop already knows.
		if [ -n "$connected" ] && ! bt_a2dp_ready "$connected"; then
			# Connected, its stream not there yet: leave what is published
			# (during a switch that is the old headset, still playing) and look
			# again in a second rather than twenty. Fifteen times at most, for
			# a bond that never gets an audio stream at all.
			soon=$((soon + 1))
		elif [ -n "$connected" ]; then
			soon=0
			# The PCM's name from .asoundrc, not a bluealsa device string,
			# which SDL opens and then never drains (measured 2026-09-05). And
			# the link's ACL handle on a second line, new on every connection:
			# a headset that dropped and came back between two looks keeps its
			# name, and without the handle whoever had fallen back to the
			# speaker meanwhile was never sent back to it.
			link=$(hcitool con 2> /dev/null |
				sed -n "s/.*ACL $connected handle \([0-9]*\).*/\1/p" | head -1)
			printf '%s\n%s\n' "$(bt_pcm_name "$connected")" "$link" \
				> /tmp/tortos_btsink.tmp && mv /tmp/tortos_btsink.tmp /tmp/tortos_btsink
		else
			soon=0
			rm -f /tmp/tortos_btsink
		fi
		# Twenty seconds, or less when the Bluetooth screen asks: it touches
		# /tmp/tortos_btpass after a connect, a disconnect or a forget, so the
		# sink moves with the screen rather than up to a pass later. A file
		# and not a signal: TortOS has no pid for this loop, and a signal to
		# the wrong shell would be launch.sh itself.
		#
		# And at once when a link comes or goes: the links are looked at every
		# two seconds (hcitool's list, which dials nothing), so a headset
		# switched off is withdrawn, and one switched back on, which connects
		# by itself, is published on its new link, within about two seconds.
		# A headset turned off and on inside one pass was never seen to go,
		# so the song that had fallen back to the speaker was never sent back
		# to it (2026-10-22).
		cons=$(hcitool con 2> /dev/null)
		n=0
		wait=20
		[ $soon -gt 0 ] && [ $soon -le 15 ] && wait=1
		while [ $n -lt $wait ] && [ ! -e /tmp/tortos_btpass ]; do
			sleep 1
			n=$((n + 1))
			[ $((n % 2)) -eq 0 ] &&
				[ "$(hcitool con 2> /dev/null)" != "$cons" ] && break
		done
		rm -f /tmp/tortos_btpass
	done
}

# The headsets' ALSA config, bt_pcm_name and bt_write_asoundrc, in a file of
# its own so TortOS runs the same code after a pair or a forget. Tested first:
# `.` on a missing file ends a non-interactive shell, and this one ending
# would leave no TortOS. Without it the boot goes on, with game sound on the
# speaker.
[ -f "$TORTOS_DIR/bt-alsa.sh" ] && . "$TORTOS_DIR/bt-alsa.sh"

# The reconnect loop, which alone tells TortOS where the sound can go
# (/tmp/tortos_btsink), whenever Bluetooth's stack is running: started at boot
# by bt_on, or later from TortOS's Bluetooth menu (its bt_up runs
# /etc/init.d/bluetooth start itself). The Brick starts the loop only in
# bt_on, at boot, so a headset paired and connected after Bluetooth was
# turned on from the menu had no Audio Output until a reboot (seen on the
# ARC-S 2026-11-01). Waits for bluetoothd by its PID file, every 2 s, as the
# Wi-Fi follower below looks for wlan0. bt_reconnect loops for good once it
# has an adapter, and returns only if there was none when it started (hci0
# is there only while Bluetooth is on): then back to waiting, so a stack
# started again later still gets its loop.
bt_follow() {
	while :; do
		until [ -r /var/run/bluetoothd.pid ] && read p < /var/run/bluetoothd.pid &&
		      [ -n "$p" ] && [ -d "/proc/$p" ]; do
			sleep 2
		done
		sleep 3          # let both profiles register with BlueZ before any connect
		bt_reconnect
		sleep 2
	done
}

# Bluetooth once TortOS has drawn its first frame, when a splash would end,
# as the Brick's radios_after_splash (Wi-Fi follows wlan0 below, as on the
# Pixel 2): the stack when it was left on, and the follower either way.
# Bounded: a splash that never ends holds it 20 s at most.
#
# Left off, the system's stop, which on the ARC-S takes the chip away from
# its driver: the kernel attaches it at boot, where the Brick's comes up only
# with Bluetooth, and TortOS takes a hci0 that is there for Bluetooth on (and
# asked bluetoothctl, which waits for a bluetoothd that isn't running). And
# the radio is then off from boot, as on the Brick.
bt_after_splash() {
	i=0
	while [ $i -lt 200 ] && pidof splash > /dev/null; do
		sleep 0.1
		i=$((i + 1))
	done
	if [ "$BLUETOOTH" = 1 ]; then
		bt_on
	else
		/etc/init.d/bluetooth stop > /dev/null 2>&1
	fi
	bt_follow
}
bt_after_splash &

# Running already? By the pid file and /proc, rather than pidof's walk of
# every process. A pid reused after a crash is caught by the name.
diatom_running() {
	local pid comm
	[ -f /tmp/diatom.pid ] && read pid < /tmp/diatom.pid || return 1
	[ -r "/proc/$pid/comm" ] && read comm < "/proc/$pid/comm" || return 1
	[ "$comm" = diatom ]
}

start_resident() {
	diatom_running && return
	[ -e "$TORTOS_DIATOM_SOCKET" ] && rm -f "$TORTOS_DIATOM_SOCKET"
	"$TORTOS_DIR/diatom" --socket "$TORTOS_DIATOM_SOCKET" \
		--cores "$CORES_PATH" \
		--save "$SAVES_PATH" --system "$BIOS_PATH" >> "$LOG" 2>&1 &
	echo $! > /tmp/diatom.pid
}

# Whole seconds since boot into NOW, for telling a crash loop from a normal
# exit. A variable rather than $(...), which would fork a subshell for it.
now_s() {
	local up rest
	read up rest < /proc/uptime
	NOW=${up%%.*}
}

# BEFORE start_resident, and that order is the whole point: alsa-lib caches
# its config at the first PCM open, so a definition written afterwards is
# invisible to that process for as long as it lives. Only when bt-alsa.sh
# was there to source.
command -v bt_write_asoundrc > /dev/null && bt_write_asoundrc
start_resident
[ -e /tmp/tortos_poweroff ] && rm -f /tmp/tortos_poweroff

# Wi-Fi follows the adapter as it comes and goes: it isn't the Pixel's own, so
# it can be plugged in or pulled at any time, a game included. Looked for every
# 2 seconds with the shell's own test, no process started for it. When it
# appears, and Wi-Fi was left on (boot.env, read again, as TortOS rewrites it
# when the setting changes), the same as at boot; when it goes, the
# supplicant and the DHCP client stop, so the next one starts clean. From when
# the splash ends, as on the Brick, so the adapter's driver and the supplicant
# stay out of TortOS's way to its first frame; a splash that never ends holds
# it 20 s at most.
wifi_follow() {
	i=0
	while [ $i -lt 200 ] && pidof splash > /dev/null; do
		sleep 0.1
		i=$((i + 1))
	done
	had=
	while : ; do
		if [ -d /sys/class/net/wlan0 ]; then
			if [ -z "$had" ]; then
				had=1
				WIFI=0
				[ -f "$BOOT_ENV" ] && . "$BOOT_ENV"
				[ "$WIFI" = 1 ] && wifi_on &
			fi
		elif [ -n "$had" ]; then
			had=
			/etc/init.d/wpa_supplicant stop > /dev/null 2>&1
		fi
		sleep 2
	done
}
wifi_follow &

# A Mac or PC leaves its own files on the card. Swept after the launcher is up,
# as on the Brick, so it costs the boot nothing.
( sleep 8
  rm -rf /mnt/SDCARD/.Trashes /mnt/SDCARD/.Spotlight-V100 /mnt/SDCARD/.fseventsd \
         /mnt/SDCARD/.TemporaryItems
  find /mnt/SDCARD \( -name '._*' -o -name '.DS_Store' -o -name 'Thumbs.db' \
       -o -name 'desktop.ini' \) -type f -exec rm -f {} \;
) > /dev/null 2>&1 &

# The launcher, restarted if it exits on its own; five fast failures in a row
# and the device powers off rather than looping on a broken build.
cd "$TORTOS_DIR"
FAILS=0
while : ; do
	now_s; START=$NOW
	./tortos.elf >> "$LOG" 2>&1
	[ -f /tmp/tortos_poweroff ] && break
	now_s; END=$NOW
	if [ $((END - START)) -lt 5 ]; then
		FAILS=$((FAILS + 1))
		[ $FAILS -ge 5 ] && break
	else
		FAILS=0
	fi
	sleep 1
	# Bring the emulator back if it died, before the launcher restarts. Here
	# and not at the top of the loop: the first pass would ask the instant
	# after the start above, while the new process is still a copy of this
	# shell, and start a second Diatom. Measured 2026-10-01, two of them.
	start_resident
done
sync
poweroff
