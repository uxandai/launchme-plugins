"""Makes boxes/boxes.zip: which scans of a game's box (front, back, spine) and of what lay in it (its cartridge or disc)
the LaunchBox Games Database has.

Only names of files, no pictures: launchme fetches a picture from images.launchbox-app.com when a player looks at a box of
a game they have. Run: python3 tools/box_index.py Metadata.zip boxes/boxes.zip
(Metadata.zip: https://gamesdb.launchbox-app.com/Metadata.zip)

Each platform is a file <platform>.tsv of lines "key<TAB>front<TAB>back<TAB>spine<TAB>medium" sorted by key; an empty column: no scan
(medium: the cartridge's or card's front, or the disc; launchme before 1.4.1 reads the first four columns only).
The key is the title as launchme's box_scans::key makes it (src/artwork/box_scans.cpp).
"""
import collections, re, sys, unicodedata, zipfile
from xml.etree.ElementTree import iterparse

PLATFORMS = {
    'Windows': 'PC', 'MS-DOS': 'DOS', 'Windows 3.X': 'PC', 'Commodore Amiga': 'Amiga',
    'Sony Playstation': 'PS1', 'Sony Playstation 2': 'PS2', 'Sony Playstation 3': 'PS3', 'Sony Playstation 4': 'PS4', 'Sony Playstation 5': 'PS5',
    'Sony PSP': 'PSP', 'Sony Playstation Vita': 'PS Vita',
    'Microsoft Xbox': 'Xbox', 'Microsoft Xbox 360': 'Xbox 360', 'Microsoft Xbox One': 'Xbox One', 'Microsoft Xbox Series X/S': 'Xbox Series',
    'Nintendo GameCube': 'GameCube', 'Nintendo Wii': 'Wii', 'Nintendo Wii U': 'Wii U', 'Nintendo Switch': 'Switch', 'Nintendo Switch 2': 'Switch 2',
    'Nintendo DS': 'DS', 'Nintendo 3DS': '3DS', 'Nintendo 64': 'N64', 'Super Nintendo Entertainment System': 'SNES',
    'Nintendo Entertainment System': 'NES', 'Nintendo Game Boy': 'Game Boy', 'Nintendo Game Boy Color': 'Game Boy Color', 'Nintendo Game Boy Advance': 'Game Boy Advance',
    'Sega Genesis': 'Mega Drive', 'Sega Dreamcast': 'Dreamcast', 'Sega Saturn': 'Saturn', 'Sega Master System': 'Master System',
    'Atari 2600': 'Atari 2600', 'NEC TurboGrafx-16': 'PC Engine', 'SNK Neo Geo AES': 'Neo Geo', 'Nintendo Famicom Disk System': 'Famicom Disk System',
    'Commodore 64': 'Commodore 64', 'Sinclair ZX Spectrum': 'ZX Spectrum', 'Amstrad CPC': 'Amstrad CPC',
}
# What a platform's games came on, as the database calls its scan; diskettes are drawn, not scanned.
CARTRIDGES = {'DS', '3DS', 'N64', 'SNES', 'NES', 'Game Boy', 'Game Boy Color', 'Game Boy Advance', 'Mega Drive', 'Master System', 'Switch', 'Switch 2', 'PS Vita',
              'Atari 2600', 'PC Engine', 'Neo Geo', 'Famicom Disk System', 'Commodore 64', 'ZX Spectrum', 'Amstrad CPC'}
MEDIUM = {table: 'Cart - Front' if table in CARTRIDGES else '' if table in ('DOS', 'Amiga') else 'Disc' for table in PLATFORMS.values()}
WEST = ['Europe', 'United Kingdom', 'North America', 'United States', 'World', None, 'Australia', 'Canada', 'Oceania']
SIDES = {'Box - Front': 0, 'Box - Back': 1, 'Box - Spine': 2, 'Cart - Front': 3, 'Disc': 3}
NAME = re.compile(r'^[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}\.(jpg|png)$')

def key(title):
    text = unicodedata.normalize('NFKD', title).lower().replace('&', ' and ')
    text = re.sub(r'\([^)]*\)|\[[^\]]*\]', ' ', text)
    words = re.sub(r"[^a-z0-9]+", ' ', re.sub(r"['\u2019\u0300-\u036f\u00ae\u2122]", '', text)).split()
    return ''.join(word for word in words if word not in ('the', 'a', 'an'))

def pick(scans):
    regions = collections.defaultdict(lambda: ['', '', '', ''])
    for side, region, name in scans:
        if not regions[region][side]: regions[region][side] = name
    rank = lambda region: WEST.index(region) if region in WEST else 50
    weight = lambda row: 3 * bool(row[1]) + 2 * bool(row[2]) + bool(row[0])
    order = sorted(regions, key=lambda region: (rank(region) >= 50, -weight(regions[region]), rank(region)))
    best = list(regions[order[0]])
    if rank(order[0]) < 50: # What it lacks from another western edition.
        for region in sorted(order[1:], key=rank):
            if rank(region) < 50: best = [have or other for have, other in zip(best, regions[region])]
    return best

def main(source, target):
    games, others, scans = {}, collections.defaultdict(list), collections.defaultdict(list)
    with zipfile.ZipFile(source).open('Metadata.xml') as data:
        steps = iterparse(data, events=('start', 'end')); _, root = next(steps)
        for event, item in steps:
            if event != 'end': continue
            if item.tag == 'Game': games[item.findtext('DatabaseID')] = (item.findtext('Name'), item.findtext('Platform'))
            elif item.tag == 'GameAlternateName': others[item.findtext('DatabaseID')].append(item.findtext('AlternateName') or '')
            elif item.tag == 'GameImage' and item.findtext('Type') in SIDES and NAME.match(item.findtext('FileName') or ''):
                scans[item.findtext('DatabaseID')].append((item.findtext('Type'), item.findtext('Region') or None, item.findtext('FileName')))
            else: 
                if item.tag != 'GameImage': continue
            root.clear()
    tables = collections.defaultdict(dict)
    for own in (True, False): # A game's own name before another's alternate one.
        for game, (title, platform) in games.items():
            table = PLATFORMS.get(platform)
            if not table: continue
            wanted = [(SIDES[kind], region, name) for kind, region, name in scans.get(game, []) if SIDES[kind] < 3 or kind == MEDIUM[table]]
            if not any(side for side, _, _ in wanted): continue
            row = pick(wanted)
            for name in [title] if own else others[game]:
                if (made := key(name or '')) and made not in tables[table]: tables[table][made] = row
    with zipfile.ZipFile(target, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as out:
        for table in sorted(tables):
            entry = zipfile.ZipInfo(table + '.tsv', (2025, 1, 1, 0, 0, 0)); entry.compress_type = zipfile.ZIP_DEFLATED
            out.writestr(entry, ''.join('\t'.join([made, *tables[table][made]]) + '\n' for made in sorted(tables[table])))
            print(table, len(tables[table]))

if __name__ == '__main__': main(*sys.argv[1:3])
