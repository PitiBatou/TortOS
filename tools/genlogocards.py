#!/usr/bin/env python3
"""RikuGame: the Console Logos card sets, res/cards/logos-jp, -eu and -us.

The logos are Dan Patrick's "Platform Logos (Professionally Redrawn + Official
Versions)", v2.1 Recommended Versions (Normal), Light - Color:
https://forums.launchbox-app.com/files/file/3402-v2-platform-logos-professionally-redrawn-official-versions-new-bigbox-defaults/
The pack is not in this repository; point this at its Light - Color folder.

The card: 640x820, Plain Jane's stock (its gradient sampled down the SNES card's
left edge, its rounded corners taken from that card's alpha), the logo fitted
into a 600x340 box centred a little above the middle, and the system's accent
(systems.cfg) as a 90x6 rule centred under it. No name: the logo names it.

    python3 -I tools/genlogocards.py <pack>/"Light - Color"

writes every set. The pack's folders are Consoles, Handhelds and Arcade; each
logo is looked for in all three.
"""
import os
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SNES = os.path.join(ROOT, 'res/cards/classic/SNES.png')
SYSTEMS = os.path.join(ROOT, 'sd/arcs/systems.cfg')

# Each region's logos for our shelves, by tag. The pack has one 32X logo, and
# no "Super 32X" or "Mega Drive 32X". Europe had the PC Engine (imported, and
# sold in France) far more than the TurboGrafx, so its set takes the PC Engine.
COMMON = {
        'GB': 'Nintendo Game Boy',
        'GBC': 'Nintendo Game Boy Color',
        'GBA': 'Nintendo Game Boy Advance',
        'GG': 'Sega Game Gear',
        '32X': 'Sega 32X',
        'PS': 'Sony Playstation',
        'NGP': 'SNK Neo Geo Pocket',
        'NGPC': 'SNK Neo Geo Pocket Color',
        'ARC': 'Arcade Classics',
        # Japan only: the same logo in every set
        'FDS': 'Nintendo Famicom Disk System',
}
SETS = {
    'jp': dict(COMMON, **{
        'NES': 'Nintendo Famicom',
        'SFC': 'Nintendo Super Famicom',
        'MD': 'Sega Mega Drive',
        'SMS': 'Sega Mark III',
        'SCD': 'Sega Mega-CD',
        'PCE': 'NEC PC Engine',
        'PCECD': 'NEC PC Engine CD',
    }),
    'eu': dict(COMMON, **{
        'NES': 'Nintendo Entertainment System',
        'SFC': 'Super Nintendo Entertainment System',
        'MD': 'Sega Mega Drive',
        'SMS': 'Sega Master System',
        'SCD': 'Sega Mega-CD',
        'PCE': 'NEC PC Engine',
        'PCECD': 'NEC PC Engine CD',
    }),
    'us': dict(COMMON, **{
        'NES': 'Nintendo Entertainment System',
        'SFC': 'Super Nintendo Entertainment System',
        'MD': 'Sega Genesis',
        'SMS': 'Sega Master System',
        'SCD': 'Sega CD',
        'PCE': 'NEC TurboGrafx-16',
        'PCECD': 'NEC TurboGrafx-CD',
    }),
}

W, H = 640, 820
BOX_W, BOX_H, BOX_CY = 600, 340, 380
RULE_W, RULE_H, RULE_GAP = 90, 6, 44


def systems():
    """tag -> (card file, accent)"""
    out = {}
    for line in open(SYSTEMS):
        f = line.rstrip('\n').split('|')
        if f[0] == 'sys' and len(f) >= 7:
            out[f[4]] = (f[5], tuple(int(f[6][i:i + 2], 16) for i in (0, 2, 4)))
    return out


def blank():
    ref = Image.open(SNES).convert('RGBA')
    top, bot = ref.getpixel((320, 5))[:3], ref.getpixel((320, 815))[:3]
    card = Image.new('RGBA', (W, H))
    px = card.load()
    for y in range(H):
        k = y / (H - 1)
        c = tuple(round(top[i] + (bot[i] - top[i]) * k) for i in range(3))
        for x in range(W):
            px[x, y] = c + (255,)
    card.putalpha(ref.getchannel('A'))
    return card


def logo_path(pack, logo):
    for d in ('Consoles', 'Handhelds', 'Arcade'):
        p = os.path.join(pack, d, logo + '.png')
        if os.path.isfile(p):
            return p
    sys.exit(f'no {logo}.png in {pack}')


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    pack = sys.argv[1]
    sysmap = systems()
    base = blank()
    for name, logos in SETS.items():
        out = os.path.join(ROOT, 'res/cards', 'logos-' + name)
        os.makedirs(out, exist_ok=True)
        for tag, logo in sorted(logos.items()):
            card_file, accent = sysmap[tag]
            im = Image.open(logo_path(pack, logo)).convert('RGBA')
            im = im.crop(im.getbbox())
            k = min(BOX_W / im.width, BOX_H / im.height)
            im = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
            card = base.copy()
            y = BOX_CY - im.height // 2
            card.alpha_composite(im, ((W - im.width) // 2, y))
            ry = y + im.height + RULE_GAP
            card.alpha_composite(Image.new('RGBA', (RULE_W, RULE_H), accent + (230,)),
                                 ((W - RULE_W) // 2, ry))
            card.putalpha(base.getchannel('A'))
            card.save(os.path.join(out, card_file), optimize=True)
            print(f'{name} {tag:6} {card_file:12} {logo}')


main()
