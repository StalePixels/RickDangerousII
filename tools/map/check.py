#!/usr/bin/env python3
"""Decodes every item of map.json from the original, and says what is in none.

    tools/map/check.py          pictures and texts go to build/map-check/

It stops when an item is outside the file, when two items overlap, when a
pointer in a level leads outside the data it should lead to, or when a script
does not end. Needs Pillow."""
import json
import sys
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/art'))
from source import Level  # noqa: E402

OUT = ROOT / 'build/map-check'
disk = next((ROOT / 'original').glob('*.dsk')).read_bytes()
items = json.loads((ROOT / 'tools/map/map.json').read_text())
owner = [None] * len(disk)


def stop(text):
    sys.exit(f'check.py: {text}')


def data_of(item):
    return b''.join(disk[p['offset']:p['offset'] + p['length']] for p in item['pieces'])


def cells(data, width, height, count, name):
    """Images one below the other, 32 to a row of the picture."""
    rows = (count + 31) // 32
    image = Image.new('L', (32 * (width * 8 + 1), rows * (height + 1)), 90)
    size = width * height
    for n in range(count):
        for y in range(height):
            for x in range(width * 8):
                on = data[n * size + y * width + (x >> 3)] >> (7 - (x & 7)) & 1
                image.putpixel((n % 32 * (width * 8 + 1) + x, n // 32 * (height + 1) + y), 255 * on)
    image.save(OUT / (name.replace('/', '_') + '.png'))


def level_check(number):
    level = Level(number)
    get = {i['id'].split('/')[1]: i for i in items if i['id'].startswith(f'level{number}/')}

    def span(name):
        i = get[name]
        a = int(i['address'], 16)
        return a, a + sum(p['length'] for p in i['pieces'])

    rooms, rooms_end = span('rooms')
    records = span('records')
    things = span('things')
    scripts = span('scripts')
    boss = span('boss') if 'boss' in get else (0, 0)
    count = (rooms_end - rooms) // 8

    def inside(a, s):
        return s[0] <= a < s[1]

    def follow(a, movement):
        """A script to its end or its loop."""
        seen = set()
        while a not in seen:
            if not (inside(a, scripts) or inside(a, boss)):
                stop(f'level {number}: a script is at 0x{a:04X}')
            seen.add(a)
            b = level.at(a)[0]
            if b == 0xFF and movement or b == 0xFD and not movement:
                a += 2
            elif b == (0 if movement else 0xFF):
                a = level.word(a + 1)
            elif movement:
                a += 2
            else:
                a += 1

    table, used = level.word(0xC200), set()
    for n in range(count):
        r = level.at(rooms + 8 * n, 8)
        a = rooms + (r[4] << 8 | r[5])
        while level.at(a)[0] & 0x0B:
            if not inside(a, records) or level.at(a + 2)[0] >= count:
                stop(f'level {number}: a way out of room {n} leads nowhere')
            a += 4
        a = rooms + (r[6] << 8 | r[7])
        while level.at(a)[0]:
            if not inside(a, records):
                stop(f'level {number}: a record of room {n} is outside')
            kind = level.at(a)[0]
            if kind < 0x74:
                used.add((kind, level.at(a + 3)[0] & 0x3C))
            a += 4 + 4 * (level.at(a + 3)[0] & 3)
    for kind, how in used:
        d = level.word(table + 2 * kind)
        if not inside(d, things):
            stop(f'level {number}: thing {kind} is at 0x{d:04X}')
        if how not in (0x20, 0x28, 0x2C):       # the pickups have no script
            follow(level.word(d + 3), True)
            if level.at(d + 6)[0]:
                follow(level.word(d + 5), False)
    c = level.sprite_count()
    sheet = Image.new('RGB', (12 * 25, (c + 11) // 12 * 22), (80, 60, 120))
    for n in range(c):
        for y, row in enumerate(level.sprite(n)):
            for x, v in enumerate(row):
                if v is not None:
                    sheet.putpixel((n % 12 * 25 + x, n // 12 * 22 + y), (255,) * 3 if v else (0,) * 3)
    sheet.save(OUT / f'level{number}_sprites.png')
    for n, (base, blocks) in enumerate(level.rooms()):
        image = Image.new('L', (256, blocks * 32))
        for y in range(blocks):
            for x, b in enumerate(level.map_row(base, y)):
                for k, ch in enumerate(level.block(b)):
                    for r, v in enumerate(level.rows(ch)):
                        for q in range(8):
                            image.putpixel((x * 32 + k % 4 * 8 + q, y * 32 + k // 4 * 8 + r), 255 * (v >> (7 - q) & 1))
        image.save(OUT / f'level{number}_room{n}.png')
    print(f'level {number}: {count} rooms, {len(used)} kinds of thing, {c} sprites')


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    texts = []
    for item in items:
        for p in item['pieces']:
            for n in range(p['offset'], p['offset'] + p['length']):
                if n >= len(disk):
                    stop(f'{item["id"]} is outside the file')
                if owner[n]:
                    stop(f'{item["id"]} and {owner[n]} share offset {n}')
                owner[n] = item['id']
        data = data_of(item)
        if item['kind'] == 'font':
            if len(data) != 8 * item['count']:
                stop(f'{item["id"]} has {len(data)} bytes')
            cells(data, 1, 8, item['count'], item['id'])
        elif item['kind'] == 'screen':
            rows = b''.join(data[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2:][:32] for y in range(192))
            image = Image.frombytes('1', (256, 192), rows)
            image.save(OUT / 'loading_screen.png')
        elif item['kind'] == 'text':
            texts.append(item['id'] + ': ' + ''.join(chr(c) if 32 <= c < 91 else '|' for c in data))
        elif item['kind'] == 'zero' and any(data):
            stop(f'{item["id"]} is not all zero')
    (OUT / 'texts.txt').write_text('\n'.join(texts) + '\n')
    for n in range(1, 6):
        level_check(n)
    start, free = None, []
    for n in range(len(disk) + 1):
        if n < len(disk) and owner[n] is None:
            start = n if start is None else start
        elif start is not None:
            free.append((start, n - start, len(set(disk[start:n])) == 1))
            start = None
    print(f'{len(items)} items')
    for a, n, blank in free:
        print(f'in no item: {a}:{n}' + (' all one value' if blank else ''))


main()
