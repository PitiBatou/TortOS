#!/bin/sh
# Starts TortOS after plastron mounts /mnt/SDCARD, with ARC-S userdata/cache
# paths and onboard Wi-Fi/Bluetooth.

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
# diatom opens only the cores TortOS names, the edition's in use
export DIATOM_CORES_NAMED=1
# External pads' layouts, read by SDL in TortOS and diatom alike
# (src/device/arcs_pads.h)
export SDL_GAMECONTROLLERCONFIG_FILE=$TORTOS_DIR/res/controllers/gamecontrollerdb.txt
# The shared Mesa shader cache, on writable storage, capped at 64 MB.
export MESA_SHADER_CACHE_DIR=$USERDATA_PATH/mesa-shader-cache
export MESA_SHADER_CACHE_MAX_SIZE=64M
# .asoundrc is named directly in ALSA_CONFIG_PATH, so later headset PCM
# updates are seen on the next open; hook-loaded files are not monitored.
export ALSA_CONFIG_PATH=/usr/share/alsa/alsa.conf:$HOME/.asoundrc

# Shell built-ins before launcher startup: helper processes add measurable
# boot latency.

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

# Ten boot logs: the previous one moves synchronously, older ones rotate in
# the background.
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

# When Wi-Fi is enabled, rejoin saved networks and start a persistent
# renewing DHCP client using src/wifi.c's PID file to prevent duplicates.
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

# The Bluetooth stack starts when enabled, then headset PCM definitions are
# refreshed. The startup wrapper handles the disabled case.
bt_on() {
	/etc/init.d/bluetooth start > /dev/null 2>&1 || {
		echo "bt: Bluetooth did not come up" >> "$LOG"
		return 1
	}
	# Headset PCMs refresh after Bluetooth mounts its persistent bonds;
	# ALSA rereads the config on the next open.
	command -v bt_write_asoundrc > /dev/null && bt_write_asoundrc
	# The reconnect loop is bt_follow's (below), not started here: on the
	# ARC-S the stack is as often started later, from TortOS's menu
}

# A headset is published only once bluealsa lists an A2DP PCM beneath that
# device; a link alone isn't enough.
bt_a2dp_ready() {
	bluealsa-aplay -l 2> /dev/null |
		awk -v m="$1" '/^hci/ { on = index($0, m) > 0 } on && /A2DP/ { f = 1 } END { exit !f }'
}

# Reconnects trusted, bonded audio devices and publishes /tmp/tortos_btsink.
# The connection is checked through info, because connect may report failure
# after the link succeeds.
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
			# A stored bond key is required: Trusted alone can survive
			# an incomplete pairing and cause reconnect loops.
			grep -q '^\[LinkKey\]' "$d/info" 2> /dev/null || continue
			# Reconnect audio sinks only. Polling
			# sleeping HID controllers monopolizes radio paging
			# and interferes with discovery.
			grep -q '^Services=.*00001124-' "$d/info" 2> /dev/null &&
				! grep -q '^Services=.*0000110b-' "$d/info" 2> /dev/null && continue
			bonds="$bonds $(basename "$d")"
		done
		# Connected headsets come before dialing offline ones. With
		# several connected, the most recently connected or
		# reconnected link wins, by transitions rather than handle
		# magnitude.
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
		# No sink is published before slow reconnect attempts, so
		# clients can route audio promptly.
		[ -n "$connected" ] || rm -f /tmp/tortos_btsink
		for mac in $bonds; do
			[ -z "$connected" ] || break
			bluetoothctl connect "$mac" > /dev/null 2>&1
			# info confirms the connection: a misleading connect
			# result can trigger repeated audio-device reopening.
			sleep 1
			bluetoothctl info "$mac" 2> /dev/null | grep -q 'Connected: yes' &&
				connected=$mac
		done
		# A file rather than TortOS asking, because asking means forking
		# bluetoothctl out of a large process. This loop already knows.
		if [ -n "$connected" ] && ! bt_a2dp_ready "$connected"; then
			# While waiting for A2DP readiness, preserve the
			# current published sink and retry each second, at
			# most 15 times.
			soon=$((soon + 1))
		elif [ -n "$connected" ]; then
			soon=0
			# The .asoundrc PCM name and ACL handle are published;
			# a changed handle marks a reconnection even when the
			# headset name is the same.
			link=$(hcitool con 2> /dev/null |
				sed -n "s/.*ACL $connected handle \([0-9]*\).*/\1/p" | head -1)
			printf '%s\n%s\n' "$(bt_pcm_name "$connected")" "$link" \
				> /tmp/tortos_btsink.tmp && mv /tmp/tortos_btsink.tmp /tmp/tortos_btsink
		else
			soon=0
			rm -f /tmp/tortos_btsink
		fi
		# Link changes are checked every two seconds, with a full
		# reconnect pass every 20 seconds or when tortos_btpass is
		# touched: a file trigger, because this watcher has no
		# safely addressable PID.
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

# Source the shared headset-config helper only if present; a missing dot-
# sourced file would terminate this shell.
[ -f "$TORTOS_DIR/bt-alsa.sh" ] && . "$TORTOS_DIR/bt-alsa.sh"

# Waits for bluetoothd, then runs the headset reconnect watcher; back to
# waiting if no adapter was available, so Bluetooth can be enabled after
# boot.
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

# After the first frame, Bluetooth starts if enabled or stops and unbinds if
# disabled; the watcher always starts. The splash wait is bounded to 20 s.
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

# Before start_resident, so the emulator's first PCM open already finds the
# headsets' PCMs. Later writes reach a running process at its next open:
# alsa-lib re-reads a changed file on ALSA_CONFIG_PATH (above). Only when
# bt-alsa.sh was there to source.
command -v bt_write_asoundrc > /dev/null && bt_write_asoundrc
start_resident
[ -e /tmp/tortos_poweroff ] && rm -f /tmp/tortos_poweroff

# Wi-Fi follows wlan0, with the Brick's loop; the ARC-S's Wi-Fi is on the
# board, so wlan0 is there from boot. Looked for every 2 seconds with the
# shell's own test, no process started for it. When it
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
	# The other edition was chosen (src/rikugame_edition.h): diatom, told to
	# quit, has 3 seconds to be gone, then both start again
	if [ -f /tmp/tortos_restart ]; then
		rm -f /tmp/tortos_restart
		i=0
		while [ $i -lt 30 ] && diatom_running; do
			sleep 0.1
			i=$((i + 1))
		done
		FAILS=0
		start_resident
		continue
	fi
	now_s; END=$NOW
	if [ $((END - START)) -lt 5 ]; then
		FAILS=$((FAILS + 1))
		[ $FAILS -ge 5 ] && break
	else
		FAILS=0
	fi
	sleep 1
	# diatom restarts after the launcher exits, past the initial
	# fork/exec window where its process still resembles this shell.
	start_resident
done
sync
poweroff
