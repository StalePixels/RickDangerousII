#!/usr/bin/env python3
"""Paints the picture behind the menus: gfx/back/back.bin, 256 x 192 bytes,
and gfx/back/back.nxp, its palette. It is all this program's own: a planet, a
moon, and stars, dark where the text goes."""
import math
import random
import sys
from PIL import Image

sys.path.insert(0, __file__.rsplit('/', 1)[0])
from source import ROOT  # noqa: E402

SKY = '000 000 001 001 002 012 102 103'.split()
PLANET = '000 001 001 011 012 012 022 123 133 244 355'.split()
MOON = '000 100 110 210 221 332 443 554'.split()
STARS = '112 223 334 556 777 764 467'.split()

rng = random.Random(2)
colours = [(0, 0, 0)]


def colour(text):
    value = tuple(int(c) for c in text)
    if value not in colours:
        colours.append(value)
    return colours.index(value)


def ball(pixels, cx, cy, radius, ramp, bands):
    light = (-.55, -.6, .58)
    for y in range(max(0, int(cy - radius)), min(192, int(cy + radius) + 1)):
        for x in range(max(0, int(cx - radius)), min(256, int(cx + radius) + 1)):
            dx, dy = (x - cx) / radius, (y - cy) / radius
            r = dx * dx + dy * dy
            if r > 1:
                continue
            dz = math.sqrt(1 - r)
            lit = max(0, dx * light[0] + dy * light[1] + dz * light[2])
            band = 0
            if bands:
                q = dy * .94 + dx * .34
                band = .06 * math.sin(q * 23) + .05 * math.sin(q * 51 + 3 * dx)
            step = int((lit * .93 + band * (lit > .1)) * (len(ramp) - 1) + .5)
            pixels[y][x] = colour(ramp[max(0, min(len(ramp) - 1, step))])


def main():
    pixels = [[0] * 256 for _ in range(192)]
    for y in range(192):
        for x in range(256):
            glow = math.exp(-((x - 60 - y * .8) / 70) ** 2) * (1 - y / 260)
            glow *= .75 + .25 * math.sin(x / 19 + math.sin(y / 23) * 2)
            pixels[y][x] = colour(SKY[int(glow * 6.4)])
    for _ in range(230):
        x, y = rng.randrange(256), rng.randrange(192)
        pixels[y][x] = colour(rng.choice(STARS[:4] if 30 < y < 170 else STARS))
    for x, y in ((22, 30), (232, 24), (201, 60), (14, 120)):
        for d, c in ((0, '777'), (1, '355'), (2, '123')):
            for dx, dy in ((d, 0), (-d, 0), (0, d), (0, -d)):
                pixels[y + dy][(x + dx) % 256] = colour(c)
    ball(pixels, 214, 214, 92, PLANET, True)
    ball(pixels, 38, 62, 15, MOON, False)
    for x, y, r in ((33, 57, 3), (42, 66, 2), (36, 69, 2)):
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if dx * dx + dy * dy <= r * r:
                    pixels[y + dy][x + dx] = colour('210' if dx + dy < 1 else '443')
    folder = ROOT / 'gfx/back'
    folder.mkdir(parents=True, exist_ok=True)
    (folder / 'back.bin').write_bytes(bytes(v for row in pixels for v in row))
    table = bytearray()
    for i in range(256):
        r, g, b = colours[i] if i < len(colours) else (0, 0, 0)
        table += bytes((r << 5 | g << 2 | b >> 1, b & 1))
    (folder / 'back.nxp').write_bytes(table)
    if 'sheet' in sys.argv:
        image = Image.new('RGB', (256, 192))
        image.putdata([tuple(v * 255 // 7 for v in colours[c]) for row in pixels for c in row])
        image.save(ROOT / 'build/art/back.png')
    print(len(colours), 'colours')


main()
