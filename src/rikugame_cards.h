/* RikuGame: our card sets, appended to upstream's CARD_SETS (src/cards.h).
 *
 * Console Logos, in three regions: Plain Jane's frame with the system's logo
 * where its mark is, from Dan Patrick's platform logos, made by
 * the workspace's shelf-art/cards/genlogocards.py into res/cards/logos-jp, -eu and -us (SOURCE.md in
 * each). Each names its system, so `labeled`; a system without a file in a
 * set (Favorites, Muse) borrows Plain Jane's card. */
#ifndef RIKUGAME_CARDS_H
#define RIKUGAME_CARDS_H

#define RG_CARD_SETS \
	{ "logos-jp", "logos-jp", "Console Logos (JP)", true, 0.00f }, \
	{ "logos-eu", "logos-eu", "Console Logos (EU)", true, 0.00f }, \
	{ "logos-us", "logos-us", "Console Logos (US)", true, 0.00f },

#endif
