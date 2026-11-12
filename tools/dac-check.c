/* RikuGame: check the USB DAC pick (src/device/arcs_dac.h) on made-up sound
 * cards and pads. No device. */
#include <stdio.h>

#include "../src/device/arcs_dac.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
	const arcs_usb_id ds4 = { 0x054c, 0x09cc }, dualsense = { 0x054c, 0x0ce6 };
	const arcs_snd_card hdmi = { 0, 0, 0, true }, codec = { 1, 0, 0, true };
	const arcs_snd_card dac2 = { 2, 0x31b2, 0x0011, true }, dac3 = { 3, 0x31b2, 0x0011, true };
	const arcs_snd_card ds4_2 = { 2, 0x054c, 0x09cc, true }, mic2 = { 2, 0x0d8c, 0x0014, false };
	arcs_usb_id pads[2] = { ds4, dualsense }, id;

	{
		arcs_snd_card c[] = { hdmi, codec, dac2 };
		CHECK(arcs_dac_pick(c, 3, NULL, 0) == 2, "a DAC alone on card 2");
	}
	{
		arcs_snd_card c[] = { hdmi, codec, ds4_2 };
		CHECK(arcs_dac_pick(c, 3, pads, 1) == -1, "a wired DS4 alone is not a DAC");
		CHECK(arcs_dac_pick(c, 3, NULL, 0) == 2, "before SDL sees the pad, it looks like one");
	}
	{
		arcs_snd_card c[] = { hdmi, codec, ds4_2, dac3 };
		CHECK(arcs_dac_pick(c, 4, pads, 2) == 3, "a pad on card 2, the DAC on card 3");
	}
	{
		arcs_snd_card c[] = { hdmi, codec, mic2 };
		CHECK(arcs_dac_pick(c, 3, NULL, 0) == -1, "a USB card that only records is not a DAC");
	}
	{
		arcs_snd_card c[] = { hdmi, codec };
		CHECK(arcs_dac_pick(c, 2, pads, 2) == -1, "no USB card, no DAC");
	}
	CHECK(arcs_guid_usb_id("03008fe54c050000cc09000000016800", &id) && id.vendor == 0x054c &&
	      id.product == 0x09cc, "a wired DS4's GUID gives 054c:09cc");
	CHECK(arcs_guid_usb_id("05009b514c050000cc09000000810000", &id) && id.vendor == 0x054c &&
	      id.product == 0x09cc, "a Bluetooth DS4's GUID gives the same ids");
	CHECK(!arcs_guid_usb_id("0300", &id), "a short GUID gives none");
	CHECK(!arcs_guid_usb_id("xx008fe54c050000cc09000000016800", &id), "a malformed GUID gives none");

	if (fails) { printf("%d DAC check(s) failed\n", fails); return 1; }
	printf("ok: a USB DAC is told from a controller's sound card\n");
	return 0;
}
