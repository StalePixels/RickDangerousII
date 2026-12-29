#!/usr/bin/env python3
"""Shows the rooms of a level with the painted characters: build/art/levelN.png.
Usage: tools/art/sheet.py LEVEL [ROOM ...]"""
import sys
from PIL import Image

sys.path.insert(0, __file__.rsplit('/', 1)[0])
from source import ROOT, Level  # noqa: E402

number, level = int(sys.argv[1]), Level(int(sys.argv[1]))
halves = [Image.open(ROOT / f'art/level{number}/chars{h}.png').convert('RGB') for h in (0, 1)]
rooms = level.rooms()
wanted = [int(a) for a in sys.argv[2:]] or range(len(rooms))
pictures = []
for r in wanted:
    base, blocks = rooms[r]
    image = Image.new('RGB', (256, blocks * 32))
    for y in range(blocks):
        for x, b in enumerate(level.map_row(base, y)):
            for k, c in enumerate(level.block(b)):
                cell = halves[c >> 7].crop((0, (c & 127) * 8, 8, (c & 127) * 8 + 8))
                image.paste(cell, (x * 32 + k % 4 * 8, y * 32 + k // 4 * 8))
    pictures.append(image)
sheet = Image.new('RGB', (264 * len(pictures), max(p.height for p in pictures)), (60, 60, 60))
for i, p in enumerate(pictures):
    sheet.paste(p, (i * 264, 0))
(ROOT / 'build/art').mkdir(parents=True, exist_ok=True)
sheet.save(ROOT / f'build/art/level{number}.png')
