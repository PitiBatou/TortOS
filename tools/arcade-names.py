#!/usr/bin/env python3
"""RikuGame: the Arcade shelf's names, from FinalBurn Neo's own dat.

Reads "FinalBurn Neo (ClrMame Pro XML, Arcade only).dat" from libretro/FBNeo
at the commit the shipped core was built from, and writes res/names/ARC.txt:
one line per set, `set.zip`, a tab, the game's name, in the format of
NextUI's map.txt. A BIOS set's name starts with a dot, which hides it from
the shelf. TortOS reads it in src/rikugame_names.c; a map.txt in the Roms
folder wins over it, line by line.

The dat is read with a regular expression rather than an XML parser: it is
downloaded data, and this only needs two attributes and one element.

    python3 -I tools/arcade-names.py <dat> <fbneo commit> > res/names/ARC.txt
"""
import html
import re
import sys

GAME = re.compile(r'<game\s+([^>]*)>(.*?)</game>', re.S)
ATTR = re.compile(r'(\w+)="([^"]*)"')
DESC = re.compile(r'<description>(.*?)</description>', re.S)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    path, commit = sys.argv[1], sys.argv[2]
    with open(path, encoding='utf-8') as f:
        dat = f.read()
    out = []
    for m in GAME.finditer(dat):
        attrs = dict(ATTR.findall(m.group(1)))
        d = DESC.search(m.group(2))
        name = attrs.get('name', '')
        if not name or not d:
            continue
        title = ' '.join(html.unescape(d.group(1)).split())
        if not re.fullmatch(r'[0-9A-Za-z_]+', name) or '\t' in title:
            sys.exit(f'unexpected set {name!r}')
        if attrs.get('isbios') == 'yes':
            title = '.' + title
        out.append(f'{name}.zip\t{title}')
    if len(out) < 1000:
        sys.exit(f'only {len(out)} sets: not the arcade dat?')
    print('# Arcade set names, from FinalBurn Neo\'s "FinalBurn Neo (ClrMame Pro XML,')
    print(f'# Arcade only).dat", libretro/FBNeo {commit}; tools/arcade-names.py.')
    print('# One per line: the set\'s file, a tab, its name; a leading dot hides it.')
    print('# A map.txt beside the games, in the same form, wins over this file.')
    for line in sorted(out):
        print(line)


main()
