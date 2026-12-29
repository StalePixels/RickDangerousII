"""The levels of the original, for the programs that paint. It takes them from
original/ by the regions in gfx/pictures.json."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SPRITES = 0xC26D


def region(name):
    table = json.loads((ROOT / 'gfx/pictures.json').read_text())
    disk = next((ROOT / 'original').glob('*.dsk')).read_bytes()
    entry = next(r for r in table['regions'] if r['name'] == name)
    data = b''.join(disk[p['offset']:p['offset'] + p['length']] for p in entry['pieces'])
    return data, int(entry['first'], 16)


class Level:
    def __init__(self, number):
        self.number = number
        data, self.first = region(f'level{number}')
        self.data = bytearray(data)
        a, key = self.word(0xC204) + 0x600, 0
        for n in range(a, a + 0x300):               # a part of the map is changed in place
            self.data[n - self.first] ^= key
            key = ((key ^ (n & 255)) + 1) & 255

    def at(self, a, n=1):
        return self.data[a - self.first:a - self.first + n]

    def word(self, a):
        return self.at(a)[0] | self.at(a + 1)[0] << 8

    def flags(self, c):
        return self.at(0xA800 + c)[0]

    def attr(self, c):
        return self.at(0xB100 + c)[0]

    def block(self, b):
        return self.at(0xB200 + 16 * b, 16)

    def rows(self, c):
        return self.at(0xA900 + 8 * c, 8)

    def rooms(self):
        """(map, rows of blocks) of each room."""
        table, out, end = self.word(0xC202), [], None
        n = 0
        while end is None or table + 8 * n < end:
            r = self.at(table + 8 * n, 8)
            objects = table + (r[4] << 8 | r[5])
            end = min(end or 0xFFFF, objects)
            if n and not (r[0] | r[1]):
                break
            out.append((self.word(0xC204) + (r[0] << 8 | r[1]), (r[3] + 32) // 4))
            n += 1
        return out

    def map_row(self, a, row):
        return self.at(a + 8 * row, 8)

    def sprite_count(self):
        return min(68, (self.word(0xC204) - SPRITES) // 128)

    def sprite(self, n):
        """21 rows of 24: None is a hole, 0 paper, 1 ink."""
        d = self.at(SPRITES + 128 * n, 128)
        out = [[None] * 24 for _ in range(21)]
        for i in range(d[1]):
            r, y = d[2 + 6 * i:8 + 6 * i], d[0] + i
            if len(r) < 6 or y > 20:
                break
            for part, (ink, hole) in enumerate(((r[2], r[3]), (r[1], r[5]), (r[0], r[4]))):
                for x in range(8):
                    if ink >> (7 - x) & 1:
                        out[y][part * 8 + x] = 1
                    elif not hole >> (7 - x) & 1:
                        out[y][part * 8 + x] = 0
        return out
