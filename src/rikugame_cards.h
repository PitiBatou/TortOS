/* RikuGame: our card sets, in place of upstream's CARD_SETS (src/cards.h).
 *
 * Console Logos, in three regions: Plain Jane's frame with the system's logo
 * where its mark is, from Dan Patrick's platform logos, made by the
 * workspace's shelf-art/cards/genlogocards.py into res/cards/logos-jp, -eu and
 * -us (SOURCE.md in each). Each names its system, so `labeled`.
 *
 * Upstream's own two, Plain Jane and Fancy Pants, are left out (Bap,
 * 2026-11-08), and EU is first: the default, and where an unknown or removed
 * set's setting lands (cards_index). Their files stay in res/cards for
 * merging; the payload ships neither, but copies Plain Jane's Favorites and
 * Muse cards into each Console Logos folder (mk/payload.sh), as those two
 * have no logo. */
#ifndef RIKUGAME_CARDS_H
#define RIKUGAME_CARDS_H

#define RG_NO_UPSTREAM_SETS 1
#define RG_CARDS_DEFAULT "logos-eu"
#define RG_CARD_SETS \
	{ "logos-eu", "logos-eu", "Console Logos (EU)", true, 0.00f }, \
	{ "logos-jp", "logos-jp", "Console Logos (JP)", true, 0.00f }, \
	{ "logos-us", "logos-us", "Console Logos (US)", true, 0.00f },

#endif
