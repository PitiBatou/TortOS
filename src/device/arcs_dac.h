/* RikuGame: pick the ARC-S's USB DAC among the sound cards. A USB sound card
 * is not always a DAC: a DualShock 4 or DualSense by cable is one too, for
 * its headset jack. Pure, so tools/dac-check.c can run it on made-up cards;
 * src/device/arcs.c reads /proc/asound and the connected pads into it. */
#ifndef ARCS_DAC_H
#define ARCS_DAC_H

#include <stdbool.h>

typedef struct {
	int num;               /* ALSA card number */
	unsigned vendor, product;   /* from usbid; 0:0 when not USB */
	bool playback;         /* has a playback device, /dev/snd/pcmC<num>D0p */
} arcs_snd_card;

typedef struct { unsigned vendor, product; } arcs_usb_id;

/* Return the first card that is USB, plays back, and is not a connected
 * controller (matched by USB vendor and product), or -1. */
static inline int arcs_dac_pick(const arcs_snd_card *cards, int n,
                                const arcs_usb_id *pads, int npads)
{
	int i, j;

	for (i = 0; i < n; i++) {
		bool pad = false;

		if (!cards[i].vendor || !cards[i].playback) continue;
		for (j = 0; j < npads; j++)
			if (pads[j].vendor == cards[i].vendor && pads[j].product == cards[i].product)
				pad = true;
		if (!pad) return cards[i].num;
	}
	return -1;
}

/* Read a pad's USB vendor and product from its SDL GUID (32 hex digits,
 * little-endian 16-bit fields: bus, crc, vendor, 0, product, ...). False when
 * the GUID carries none. */
static inline bool arcs_guid_usb_id(const char *guid, arcs_usb_id *out)
{
	unsigned b[16];
	int i;

	for (i = 0; i < 16; i++) {
		unsigned hi, lo;
		char c1 = guid[2 * i], c2 = c1 ? guid[2 * i + 1] : 0;

		if (!c1 || !c2) return false;
		hi = c1 <= '9' ? (unsigned)(c1 - '0') : (unsigned)((c1 | 0x20) - 'a' + 10);
		lo = c2 <= '9' ? (unsigned)(c2 - '0') : (unsigned)((c2 | 0x20) - 'a' + 10);
		if (hi > 15 || lo > 15) return false;
		b[i] = hi << 4 | lo;
	}
	out->vendor = b[4] | b[5] << 8;
	out->product = b[8] | b[9] << 8;
	return out->vendor != 0;
}

#endif
