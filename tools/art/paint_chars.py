#!/usr/bin/env python3
"""Paints the characters of the levels: art/levelN/chars0.png and chars1.png.

A character has one ink and one paper. Each colour is a material here, with a
ramp from dark to light. The light comes from the top left: an edge of the ink
that faces it is lighter, and one that faces away is darker. A character is
painted in every place where the rooms have it, and gets the colour that most
places give each pixel. What nothing can touch is behind, and darker.

Run it from the folder of the game, then:
    tools/masks.py palette levelN art/levelN/chars0.png
    tools/masks.py make levelN
"""
import sys
from collections import Counter, defaultdict
from PIL import Image

sys.path.insert(0, __file__.rsplit('/', 1)[0])
from source import ROOT, Level  # noqa: E402

STEPS = 7
RAMPS = {           # 3 bits each of red, green and blue
    'steel':  '001 112 123 234 345 456 667',
    'navy':   '000 001 002 013 024 135 246',
    'hull':   '001 012 013 124 235 346 457',
    'ice':    '012 023 134 245 366 577 777',
    'snow':   '123 234 345 456 567 677 777',
    'teal':   '011 022 033 144 255 366 577',
    'plum':   '000 101 102 203 214 325 436',
    'wine':   '000 100 101 201 312 423 534',
    'violet': '001 102 203 314 425 536 647',
    'gold':   '100 210 320 430 541 652 764',
    'copper': '100 200 310 420 531 642 753',
    'rust':   '100 200 300 410 520 631 742',
    'red':    '100 200 300 400 511 622 733',
    'leaf':   '010 020 120 030 141 252 463',
    'grass':  '010 021 031 141 251 362 573',
    'jade':   '011 021 032 143 254 365 476',
    'stone':  '111 112 223 334 445 556 667',
    'bark':   '100 110 210 321 432 543 654',
    'wood':   '100 210 311 421 532 643 754',
    'sand':   '100 210 321 432 543 654 765',
    'straw':  '110 210 320 431 542 653 764',
    'panel':  '000 011 012 022 033 134 245',
    'clay':   '100 200 310 410 520 631 742',
    'dusk':   '000 001 101 102 112 213 324',
    'earth':  '000 100 110 210 321 421 532',
    'steam':  '222 333 444 555 666 777 777',
}

# For each level: what the colours of the Spectrum are made of. The second
# table is for what is behind: characters that touch nothing.
FRONT = {
    1: {1: 'hull', 2: 'rust', 3: 'violet', 4: 'grass', 5: 'teal', 6: 'gold', 7: 'steel'},
    2: {1: 'ice', 2: 'copper', 3: 'violet', 4: 'teal', 5: 'ice', 6: 'gold', 7: 'snow'},
    3: {1: 'stone', 2: 'wood', 3: 'violet', 4: 'leaf', 5: 'teal', 6: 'straw', 7: 'stone'},
    4: {1: 'steel', 2: 'clay', 3: 'violet', 4: 'jade', 5: 'teal', 6: 'gold', 7: 'snow'},
    5: {1: 'hull', 2: 'rust', 3: 'violet', 4: 'jade', 5: 'teal', 6: 'sand', 7: 'snow'},
}
BEHIND = {
    1: {1: 'navy', 2: 'rust', 3: 'plum', 4: 'grass', 5: 'panel', 6: 'gold', 7: 'steel'},
    2: {1: 'navy', 2: 'copper', 3: 'dusk', 4: 'teal', 5: 'teal', 6: 'gold', 7: 'steel'},
    3: {1: 'navy', 2: 'earth', 3: 'dusk', 4: 'leaf', 5: 'teal', 6: 'wood', 7: 'steel'},
    4: {1: 'navy', 2: 'earth', 3: 'plum', 4: 'jade', 5: 'teal', 6: 'gold', 7: 'steel'},
    5: {1: 'dusk', 2: 'wine', 3: 'plum', 4: 'jade', 5: 'teal', 6: 'gold', 7: 'steel'},
}
# Where one ink and paper together are one material, such as a wall drawn with
# two bright colours: (ramp, step of the paper, step of the ink).
PAIRS = {
    1: {0x4F: ('hull', 2, 4), 0x4D: ('panel', 2, 4), 0x56: ('gold', 2, 4)},
    2: {0x4F: ('ice', 1, 4), 0x56: ('copper', 2, 4), 0x57: ('copper', 2, 5)},
    3: {0x4F: ('stone', 1, 4), 0x56: ('straw', 2, 4), 0x16: ('straw', 1, 3), 0x4C: ('grass', 1, 4)},
    4: {0x56: ('clay', 2, 4), 0x57: ('clay', 3, 6), 0x46: ('clay', 0, 4)},
    5: {0x56: ('sand', 2, 4), 0x4D: ('hull', 2, 3), 0x4F: ('hull', 2, 6)},
}


def rgb(text):
    return tuple(int(c) for c in text)


class Paint:
    def __init__(self, number):
        self.level = Level(number)
        self.number = number
        self.names = []
        self.index = {}
        self.colours = [(0, 0, 0)]

    def colour(self, ramp, step):
        step = max(0, min(STEPS - 1, step))
        key = (ramp, step)
        if key not in self.index:
            value = rgb(RAMPS[ramp].split()[step])
            if value in self.colours:
                self.index[key] = self.colours.index(value)
            else:
                if len(self.colours) == 99:         # 99 + 128 is 227
                    self.colours.append((0, 0, 0))
                self.index[key] = len(self.colours)
                self.colours.append(value)
        return self.index[key]

    def material(self, c):
        """(ink ramp, ink step, paper ramp, paper step, contrast) of a character."""
        attr, flags, n = self.level.attr(c) & 0x7F, self.level.flags(c), self.number
        ink, paper, bright = attr & 7, attr >> 3 & 7, attr >> 6
        behind = not flags & 0xBF
        if ink == paper:                            # the original hides the ink
            table = BEHIND[n] if behind else FRONT[n]
            ramp = table.get(ink, 'steel')
            step = 0 if not ink else 3 if bright else 2
            return ramp, step, ramp, step, 0
        if attr in PAIRS[n] and not behind:
            ramp, low, high = PAIRS[n][attr]
            return ramp, high, ramp, low, 1
        table = BEHIND[n] if behind else FRONT[n]
        if attr in PAIRS[n] and n == 1:
            ramp, low, high = PAIRS[n][attr]
            return ramp, high, ramp, low, 1
        if ink == 0:
            ink_ramp, ink_step = table.get(paper, 'steel'), 0
        else:
            ink_ramp, ink_step = table[ink], (4 if bright else 3) - (1 if behind and ink in (1, 2, 3) else 0)
        if paper == 0:
            return ink_ramp, ink_step, ink_ramp, 0, 2
        return ink_ramp, ink_step, table[paper], 3 if bright else 2, 1

    def run(self):
        level = self.level
        votes = defaultdict(Counter)
        for base, blocks in level.rooms():
            height, width = blocks * 4, 32
            grid = [[0] * width for _ in range(height)]
            for y in range(blocks):
                for x, b in enumerate(level.map_row(base, y)):
                    for k, c in enumerate(level.block(b)):
                        grid[y * 4 + k // 4][x * 4 + k % 4] = c
            bits = [[0] * 256 for _ in range(height * 8)]
            kind = [[None] * width for _ in range(height)]
            for y in range(height):
                for x in range(width):
                    c = grid[y][x]
                    kind[y][x] = self.material(c)
                    for r, v in enumerate(level.rows(c)):
                        for q in range(8):
                            bits[y * 8 + r][x * 8 + q] = v >> (7 - q) & 1
            for y in range(height):
                for x in range(width):
                    self.shade(votes, grid[y][x], kind, bits, x, y)
        for c in range(256):
            if (c, 0) not in votes:
                k = self.material(c)
                rows = level.rows(c)
                for i in range(64):
                    on = rows[i >> 3] >> (7 - (i & 7)) & 1
                    votes[c, i][self.colour(k[0], k[1]) if on else self.colour(k[2], k[3])] += 1
        return [[votes[c, i].most_common(1)[0][0] for i in range(64)] for c in range(256)]

    def shade(self, votes, c, kind, bits, x, y):
        ink, ink_step, paper, paper_step, contrast = kind[y][x]
        top = len(bits)

        def bit(px, py):
            """The pixel, or None in another material."""
            if not (0 <= px < 256 and 0 <= py < top):
                return None
            other = kind[py >> 3][px >> 3]
            if other[0] != ink and other[2] != paper:
                return None
            return bits[py][px]

        for i in range(64):
            px, py = x * 8 + (i & 7), y * 8 + (i >> 3)
            on = bits[py][px]
            if contrast == 0:
                votes[c, i][self.colour(ink, ink_step)] += 1
                continue
            around = [bit(px + dx, py + dy) for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1))]
            up, left, right, down = [v == on or v is None for v in around]
            alone = not (up or left or right or down)
            if on:
                step = ink_step
                if alone or not (up or down) and not (left or right):
                    step -= 0 if contrast == 1 else 1
                elif not up or not left:
                    step += 1 if down and right else 0
                elif not down or not right:
                    step -= 1
                if up and left and right and down and contrast == 2:
                    step += 0 if (py % 8) < 4 else -1
                votes[c, i][self.colour(ink, step)] += 1
            else:
                step = paper_step
                # the shadow that the ink throws to the right and below
                if not up or not left:
                    step -= 1
                votes[c, i][self.colour(paper, max(step, 0))] += 1


def main():
    for number in map(int, sys.argv[1:] or '12345'):
        paint = Paint(number)
        cells = paint.run()
        if len(paint.colours) > 128:
            sys.exit(f'level {number}: {len(paint.colours)} colours')
        palette = []
        for i in range(256):
            r, g, b = paint.colours[i] if i < len(paint.colours) else (0, 0, 0)
            palette += [round(v * 255 / 7) for v in (r, g, b)]
        folder = ROOT / f'art/level{number}'
        folder.mkdir(parents=True, exist_ok=True)
        for half in (0, 1):
            image = Image.new('P', (8, 1024))
            image.putpalette(palette)
            image.putdata([v for c in cells[half * 128:half * 128 + 128] for v in c])
            image.save(folder / f'chars{half}.png')
        print(f'level {number}: {len(paint.colours)} colours')


main()
