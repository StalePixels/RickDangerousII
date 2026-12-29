#!/usr/bin/env python3
"""Paints the sprites, and writes their masks: gfx/sprites/levelN.msk.

A sprite has the original's shape: its ink, its paper, and holes. Here each
part of it has a material, and the light comes from the top left. A mask file
is one block of the game's own data (src/play/main.c): 512 bytes of palette,
then for each sprite its group of 16 colours and 21 rows of 24 pixels of 4
bits, each XOR the original's ink. Behind a hole the mask has any value.

    tools/art/paint_sprites.py            all levels
    tools/art/paint_sprites.py sheet      also build/art/spritesN.png
"""
import random
import sys
from PIL import Image

sys.path.insert(0, __file__.rsplit('/', 1)[0])
from source import ROOT, Level  # noqa: E402

BLOCK, SPRITES = 17920, 68
RAMPS = {               # dark, middle, light
    'blond': '530 751 774', 'skin': '521 643 765', 'red': '300 610 743', 'blue': '013 136 367',
    'steel': '223 445 777', 'white': '446 667 777', 'gold': '420 740 774', 'brass': '310 532 765',
    'cyan': '036 167 677', 'lime': '030 262 574', 'green': '020 142 474', 'violet': '203 426 647',
    'pink': '403 626 757', 'ice': '135 467 777', 'wood': '210 432 654', 'bark': '110 321 543',
    'stone': '222 444 666', 'orange': '400 730 763', 'navy': '002 124 356', 'fire': '500 740 776',
    'rust': '200 421 643', 'teal': '022 144 466', 'slime': '120 350 673',
}
OUTLINE = '001'
MACHINE = ('steel', 'red', 'gold', 'cyan')
RICK = ('blond', 'skin', 'red', 'blue')

STAND = [(0, 'red'), (11, 21, 0, 5, 'blue'), (0, 5, 'blond'), (5, 11, 5, 24, 'skin'), (5, 17, 0, 5, 'blue'),
         (17, 21, 'blue')]
COMMON = {
    (0, 5): (RICK, STAND),
    (6, 7): (RICK, [(0, 'red'), (0, 10, 'blond'), (10, 16, 9, 24, 'skin'), (12, 21, 0, 8, 'blue')]),
    (8, 8): (RICK, STAND + [(11, 21, 0, 4, 'red'), (14, 21, 14, 24, 'blue')]),
    (9, 9): (RICK, STAND + [(5, 16, 18, 24, 'skin')]),
    (10, 10): (RICK, STAND + [(11, 21, 17, 24, 'skin')]),
    (11, 11): (RICK, STAND),
    (12, 12): (('blond', 'skin', 'red', 'steel'),
               [(0, 'red'), (0, 5, 'blond'), (5, 10, 4, 17, 'skin'), (4, 21, 17, 24, 'steel'), (18, 21, 'steel'),
                (8, 21, 0, 4, 'steel')]),
    (13, 14): (RICK, [(0, 'blue'), (0, 12, 'blond'), (4, 14, 0, 4, 'skin'), (4, 14, 16, 24, 'skin'), (18, 21, 'red')]),
    (15, 16): (RICK, [(0, 'red'), (0, 3, 'blond'), (3, 11, 6, 18, 'skin'), (4, 14, 0, 6, 'skin'), (4, 14, 18, 24, 'skin'),
                      (15, 21, 'blue')]),
    (17, 17): (('cyan',), [(0, 'cyan')]),
    (18, 19): (MACHINE, [(0, 'red'), (0, 8, 'steel')]),
    (20, 24): (('fire', 'orange', 'red'), 'burst'),
    (25, 25): (MACHINE, [(0, 'steel'), (7, 18, 5, 18, 'gold')]),
    (26, 26): (MACHINE, [(0, 'steel'), (6, 18, 4, 21, 'red')]),
}
LEVELS = {
    1: {
        (27, 27): (MACHINE, [(0, 'steel'), (8, 18, 3, 20, 'gold')]),
        (28, 33): (('steel', 'lime', 'navy', 'red'),
                   [(0, 'navy'), (0, 7, 'steel'), (7, 14, 9, 21, 'lime'), (18, 21, 'red')]),
        (34, 39): (('violet', 'pink', 'gold'), [(0, 'violet'), (0, 10, 'pink'), (17, 21, 'gold')]),
        (40, 47): (('cyan',), [(0, 'cyan')]),
        (48, 48): (MACHINE, [(0, 'gold'), (0, 21, 0, 3, 'steel'), (0, 21, 17, 24, 'steel')]),
        (49, 52): (MACHINE, [(0, 'steel'), (4, 10, 5, 13, 'red'), (17, 21, 'gold')]),
        (53, 58): (('fire', 'orange', 'red'), [(0, 'fire')]),
        (59, 60): (('cyan',), [(0, 'cyan')]),
        (61, 63): (MACHINE, [(0, 'steel'), (0, 13, 8, 15, 'red')]),
        (64, 65): (MACHINE, [(0, 'steel')]),
        (66, 67): (('brass', 'steel'), [(0, 'brass'), (15, 21, 'steel')]),
    },
    2: {
        (27, 27): (('ice', 'gold'), [(0, 'ice'), (7, 17, 6, 17, 'gold')]),
        (28, 30): (('red', 'skin', 'green', 'wood'),
                   [(0, 'green'), (0, 6, 'red'), (6, 11, 8, 24, 'skin'), (11, 16, 0, 9, 'skin'), (18, 21, 'wood')]),
        (31, 31): (('red', 'skin', 'green', 'wood'),
                   [(0, 'green'), (0, 5, 'red'), (5, 11, 6, 18, 'skin'), (11, 16, 0, 6, 'skin'), (11, 16, 18, 24, 'skin'),
                    (18, 21, 'wood')]),
        (32, 33): (('red', 'skin', 'green', 'wood'), [(0, 'green'), (0, 6, 'red'), (18, 21, 'wood')]),
        (34, 37): (('navy', 'white', 'orange'),
                   [(0, 'navy'), (7, 18, 8, 17, 'white'), (6, 13, 17, 24, 'orange'), (18, 21, 'orange')]),
        (38, 46): (('ice', 'white'), [(0, 'ice')]),
        (47, 54): (('ice', 'cyan'), [(0, 'cyan')]),
        (55, 57): (('white',), [(0, 'white')]),
        (58, 58): (('ice', 'white'), [(0, 'ice')]),
        (59, 61): (('gold', 'red'), [(0, 'gold'), (10, 21, 8, 16, 'red')]),
        (62, 64): (('steel',), [(0, 'steel')]),
        (65, 67): (('gold', 'red'), [(0, 'gold'), (0, 7, 8, 16, 'red')]),
    },
    3: {
        (27, 27): (('violet', 'gold', 'cyan'), [(0, 'violet'), (0, 12, 'gold'), (0, 21, 10, 14, 'cyan')]),
        (28, 33): (('wood', 'green', 'gold', 'red'),
                   [(0, 'gold'), (0, 8, 'wood'), (8, 13, 10, 24, 'green'), (18, 21, 'red')]),
        (34, 36): (('violet', 'pink', 'gold'), [(0, 'violet'), (7, 15, 8, 24, 'pink'), (17, 21, 'gold')]),
        (37, 37): (('violet', 'pink', 'gold'), [(0, 'violet'), (3, 10, 'pink'), (17, 21, 'gold')]),
        (38, 39): (('violet', 'pink', 'gold'), [(0, 'violet'), (0, 8, 'pink'), (17, 21, 'gold')]),
        (40, 41): (('wood', 'bark'), [(0, 'wood')]),
        (42, 43): (('wood', 'bark'), [(0, 'bark')]),
        (44, 45): (('stone',), [(0, 'stone')]),
        (46, 48): (('wood', 'bark'), [(0, 'wood')]),
        (49, 50): (('brass', 'steel'), [(0, 'brass')]),
        (51, 52): (('stone',), [(0, 'stone')]),
        (53, 54): (('green', 'lime', 'red'), [(0, 'green')]),
        (55, 55): (('red', 'orange', 'green'), [(0, 'red'), (0, 6, 'green')]),
        (56, 57): (('wood', 'bark'), [(0, 'wood')]),
        (58, 61): (('green', 'lime', 'red'), [(0, 'lime'), (17, 21, 'green'), (8, 16, 11, 24, 'red')]),
        (62, 64): (('green', 'lime', 'red'), [(0, 'green')]),
    },
    4: {
        (27, 27): (('gold', 'skin', 'blue'), [(0, 'gold'), (5, 12, 8, 14, 'skin'), (18, 21, 'blue')]),
        (28, 33): (('gold', 'skin', 'blue', 'white'),
                   [(0, 'blue'), (0, 9, 'gold'), (9, 17, 0, 6, 'white'), (9, 17, 11, 19, 'white'), (18, 21, 'gold')]),
        (34, 37): (('steel', 'red', 'cyan'),
                   [(0, 'steel'), (1, 7, 'cyan'), (8, 17, 5, 13, 'red')]),
        (38, 42): (('steel', 'rust', 'gold'), [(0, 'steel'), (0, 21, 0, 4, 'gold'), (11, 21, 'rust')]),
        (43, 44): (('steel', 'gold'), [(0, 'steel'), (0, 13, 'gold')]),
        (45, 48): (('slime', 'lime'), [(0, 'slime')]),
        (49, 50): (('stone', 'rust'), [(0, 'stone')]),
        (51, 52): (('slime', 'lime'), [(0, 'lime')]),
        (53, 56): (('gold', 'blue', 'red'), [(0, 'gold'), (0, 21, 11, 24, 'blue'), (3, 9, 5, 11, 'red')]),
        (57, 58): (('steel', 'gold'), [(0, 'gold'), (4, 13, 4, 14, 'steel')]),
        (59, 59): (('violet', 'gold', 'cyan'), [(0, 'violet'), (8, 12, 'gold')]),
        (60, 60): (('slime', 'lime'), [(0, 'lime')]),
        (61, 62): (('gold', 'red'), [(0, 'gold')]),
    },
    5: {
        (27, 27): (('cyan', 'gold'), [(0, 'cyan'), (17, 21, 'gold')]),
        (28, 33): (('violet', 'steel', 'red', 'gold'),
                   [(0, 'steel'), (0, 8, 'violet'), (13, 17, 'red'), (18, 21, 'gold')]),
        (34, 37): (('blue', 'skin', 'gold', 'red'),
                   [(0, 'blue'), (0, 9, 'skin'), (14, 17, 'gold'), (18, 21, 'red')]),
        (38, 39): (('steel', 'red'), [(0, 'steel')]),
        (40, 44): (('steel', 'red', 'gold', 'cyan'),
                   [(0, 'steel'), (16, 21, 'red')]),
        (45, 45): (('skin', 'cyan', 'red', 'steel'),
                   [(0, 'cyan'), (6, 15, 7, 24, 'skin'), (15, 21, 'steel')]),
        (46, 46): (('skin', 'cyan', 'red', 'steel'), [(0, 'steel'), (0, 8, 'red'), (10, 15, 7, 17, 'skin')]),
        (47, 48): (('brass', 'steel'), [(0, 'brass'), (0, 7, 'steel')]),
        (49, 56): (('steel',), [(0, 'steel')]),
        (57, 57): (('steel', 'cyan'), [(0, 'steel'), (0, 11, 'cyan')]),
        (58, 61): (('fire', 'orange', 'red'), 'burst'),
        (62, 62): (('fire', 'orange', 'red'), [(0, 'fire')]),
        (63, 66): (('cyan',), [(0, 'cyan')]),
    },
}


def rgb(text):
    return tuple(int(c) for c in text)


def ramp_at(parts, x, y):
    name = None
    for p in parts:
        if len(p) == 2:
            y0, y1, x0, x1 = p[0], 21, 0, 24
        elif len(p) == 3:
            y0, y1, x0, x1 = p[0], p[1], 0, 24
        else:
            y0, y1, x0, x1 = p[:4]
        if y0 <= y < y1 and x0 <= x < x1:
            name = p[-1]
    return name


def paint(shape, ramps, parts):
    """Rows of colours 0 (hole) to 15. Colour 1 is the outline."""
    def ink(x, y):
        return 0 <= x < 24 and 0 <= y < 21 and shape[y][x] == 1

    out = [[0] * 24 for _ in range(21)]
    for y in range(21):
        for x in range(24):
            v = shape[y][x]
            if v is None:
                continue
            if v == 0:
                out[y][x] = 1
                continue
            up, left, right, down = ink(x, y - 1), ink(x - 1, y), ink(x + 1, y), ink(x, y + 1)
            if parts == 'burst':
                far = ((x - 11.5) ** 2 + (y - 10) ** 2) ** .5
                out[y][x] = (4 if far < 4 else 3 if far < 7 else 6 if far < 9 else 9 if far < 11 else 8)
                continue
            name = ramp_at(parts, x, y)
            near = up + left + right + down
            if near == 0:
                tone = 1
            elif (not up or not left) and (down or right):
                tone = 2
            elif not down or not right:
                tone = 0
            else:
                tone = 1
            if near == 4 and ink(x - 1, y - 1) and ink(x + 1, y + 1):
                tone = 1
            out[y][x] = 2 + 3 * ramps.index(name) + tone
    return out


def main():
    for number in range(1, 6):
        level, groups, chosen = Level(number), [], {}
        for span, look in {**COMMON, **LEVELS[number]}.items():
            for n in range(span[0], span[1] + 1):
                chosen[n] = look
        for look in chosen.values():
            if look[0] not in groups:
                groups.append(look[0])
        if len(groups) > 15:
            sys.exit(f'level {number}: {len(groups)} groups of colours')
        palette = [(0, 0, 0)] * 256
        for g, ramps in enumerate(groups):
            palette[g * 16 + 1] = rgb(OUTLINE)
            for r, name in enumerate(ramps):
                for t, value in enumerate(RAMPS[name].split()):
                    palette[g * 16 + 2 + 3 * r + t] = rgb(value)
        # group 15 has the letters of the menus: 8 rows and a shadow
        for i, value in enumerate('777 777 677 566 455 344 233 223 000'.split()):
            palette[241 + i] = rgb(value)
        block = bytearray()
        for r, g, b in palette:
            block += bytes((r << 5 | g << 2 | b >> 1, b & 1))
        noise = random.Random(number)
        sheet = Image.new('RGB', (12 * 26, 6 * 23), (64, 48, 96))
        for n in range(SPRITES):
            if n not in chosen or n >= level.sprite_count():
                block += bytes(253)
                continue
            ramps, parts = chosen[n]
            shape, group = level.sprite(n), groups.index(ramps)
            pixels = paint(shape, ramps, parts)
            block.append(group)
            for y in range(21):
                row = []
                for x in range(24):
                    v = shape[y][x]
                    row.append(noise.randrange(16) if v is None else pixels[y][x] ^ (15 if v else 0))
                    if v is not None:
                        c = palette[group * 16 + pixels[y][x]]
                        sheet.putpixel((n % 12 * 26 + 1 + x, n // 12 * 23 + 1 + y), tuple(k * 255 // 7 for k in c))
                block += bytes(row[i] << 4 | row[i + 1] for i in range(0, 24, 2))
        block += bytes(BLOCK - len(block))
        (ROOT / 'gfx/sprites').mkdir(parents=True, exist_ok=True)
        (ROOT / f'gfx/sprites/level{number}.msk').write_bytes(block)
        if 'sheet' in sys.argv:
            (ROOT / 'build/art').mkdir(parents=True, exist_ok=True)
            sheet.resize((sheet.width * 4, sheet.height * 4), 0).save(ROOT / f'build/art/sprites{number}.png')


main()
