/* Regional Console Logos and Segata White sets, generated from Dan Patrick's
 * platform logos; see each SOURCE.md for provenance. Segata White's colours
 * are in src/rikugame_themes.c. The ChaOS Pixel Cards sets load no files:
 * their cards are drawn (pixname.c), and the directory is never read. EU is the default and unknown-
 * setting fallback. Package shared Favorites/Muse cards from Plain Jane;
 * retain other upstream assets only in source. */
#ifndef RIKUGAME_CARDS_H
#define RIKUGAME_CARDS_H

#define RG_NO_UPSTREAM_SETS 1
#define RG_CARDS_DEFAULT "logos-eu"
#define RG_CARD_SETS \
	{ "logos-eu", "logos-eu", "Console Logos (EU)", true, 0.00f }, \
	{ "logos-jp", "logos-jp", "Console Logos (JP)", true, 0.00f }, \
	{ "logos-us", "logos-us", "Console Logos (US)", true, 0.00f }, \
	{ "segata-white-jp", "segata-white-jp", "Segata White (JP)", true, 0.00f }, \
	{ "segata-white-eu", "segata-white-eu", "Segata White (EU)", true, 0.00f }, \
	{ "segata-white-us", "segata-white-us", "Segata White (US)", true, 0.00f }, \
	{ "chaos-pixel", "chaos-pixel", "ChaOS Pixel Cards", true, 0.00f }, \
	{ "chaos-pixel-light", "chaos-pixel", "ChaOS Pixel Cards (Light)", true, 0.00f },

#endif
