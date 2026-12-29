#!/usr/bin/env python3
"""Paints the loading screen: art/loading/screen.png. Each colour of the
Spectrum is a material, and the density of the original's dots is the light.

Then: tools/masks.py palette loading art/loading/screen.png
      tools/masks.py make loading
"""
import configparser
import sys
from PIL import Image

sys.path.insert(0, __file__.rsplit('/', 1)[0])
from source import ROOT  # noqa: E402

RAMPS = {
    1: '000 001 002 012 013 124 135 246 357',                       # cape
    2: '000 100 200 300 400 500 611 722 744',                       # suit
    3: '000 100 210 321 421 532 643 754 765',                       # skin
    4: '000 010 020 030 130 141 251 362 573',
    5: '000 001 012 122 133 244 355 466 677',                       # metal
    6: '000 100 210 320 430 541 652 763 775',                       # hair, letters
    7: '000 111 222 223 334 445 556 667 777',
}


def main():
    config = configparser.ConfigParser()
    config.read(ROOT / 'game.cfg')
    disk = (ROOT / 'original' / config['file1']['name']).read_bytes()
    screen = b''.join(disk[int(a):int(a) + int(n)] for a, n in
                      (p.split(':') for p in config['loading']['place'].split()))
    ink = [[screen[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3] >> (7 - (x & 7)) & 1
            for x in range(256)] for y in range(192)]
    attr = [[screen[6144 + (y << 5) + x] for x in range(32)] for y in range(24)]
    colours, index = [(0, 0, 0)], {}
    image = Image.new('P', (256, 192))
    for y in range(192):
        for x in range(256):
            a = attr[y >> 3][x >> 3]
            front, back = a & 7, a >> 3 & 7
            hue = front or back or 7
            on = ink[y][x] if front else 1 - ink[y][x]
            total = weight = 0
            for dy in range(-2, 3):
                for dx in range(-2, 3):
                    px, py = x + dx, y + dy
                    if 0 <= px < 256 and 0 <= py < 192:
                        k = 3 - max(abs(dx), abs(dy))
                        v = ink[py][px] if attr[py >> 3][px >> 3] & 7 else 1 - ink[py][px]
                        total += v * k
                        weight += k
            light = total / weight
            up = ink[y - 1][x] if y else 1
            step = light * 6.2 + (1.1 if on else -1.4) + (0.7 if on and not up else 0)
            if not on and light < .34:
                step = 0
            if back and front:                      # two colours: no black
                if front == 7:
                    hue, step = back, 5 + 3 * light
                else:
                    hue, step = (front, 4) if ink[y][x] else (back, 6)
            key = (hue, max(0, min(8, round(step))))
            if key not in index:
                value = tuple(int(c) for c in RAMPS[hue].split()[key[1]])
                if value not in colours:
                    colours.append(value)
                index[key] = colours.index(value)
            image.putpixel((x, y), index[key])
    palette = []
    for i in range(256):
        palette += [round(v * 255 / 7) for v in (colours[i] if i < len(colours) else (0, 0, 0))]
    image.putpalette(palette)
    (ROOT / 'art/loading').mkdir(parents=True, exist_ok=True)
    image.save(ROOT / 'art/loading/screen.png')
    print(len(colours), 'colours')


main()
