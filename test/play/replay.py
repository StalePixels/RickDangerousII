#!/usr/bin/env python3
"""Takes a trace of the game on the Next, gives the same keys to the rules on
this computer, and compares every pass. So the Next's build of the rules does
what test/rules has compared with the original.

    replay.py TRACE          after test/rules/run.sh has made build/test/rules.so
"""
import shutil
import sys
import tempfile
from ctypes import CDLL, c_uint8, c_uint16, c_uint32
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'test/rules'))
from original import MAIN, sectors  # noqa: E402

R = None


def var(name, kind=c_uint8):
    return kind.in_dll(R, name)


def block(name, n):
    return (c_uint8 * n).in_dll(R, name)


def number(address):
    return ((MAIN[address - 0x6000] | MAIN[address - 0x5FFF] << 8) - 0xC26D) >> 7 & 0xFF


def low(text):
    return int.from_bytes(bytes.fromhex(text), 'little')


def change(rows):
    for _, name, offset, value in rows:
        data = bytes.fromhex(value)
        block(name, int(offset) + len(data))[int(offset):] = data


def run(late):
    """The first difference: (line, text), or None. late says for the line of a
    change when it came: 0 before the game decided what the last pass leads to,
    1 before the next pass, 2 in or after it."""
    global R
    copy = Path(tempfile.mkdtemp()) / 'rules.so'
    shutil.copy(ROOT / 'build/test/rules.so', copy)
    R = CDLL(str(copy))
    shutil.rmtree(copy.parent)
    block('tables', 88)[:] = (MAIN[0x1C7E:0x1C9C] + MAIN[0x1EDB:0x1F05]
                              + bytes(number(0x92ED + 2 * i) for i in range(6))
                              + bytes(number(0x99D6 + 2 * i) for i in range(7))
                              + bytes(number(0x9E7D + 2 * i) for i in range(3)))
    place = MAIN[0x240E + 2 * (level - 1):][:2]
    block('level_mem', 0x5500)[:] = sectors(place[0], place[1], 0x5500)
    var('level').value = level
    R.level_ready()
    R.game_new()
    R.level_begin()
    names = 'n keys ticks level room top px py pvy psprite seed score lives objects enemies'.split()
    last, compared, waiting = None, 0, ([], [], [])
    for index, r in enumerate(rows):
        if r[0] == 'poke':
            if index:
                waiting[late.get(index, 0)].append(r)
            continue
        t = dict(zip(names, r))
        n = low(t['n'])
        if last is not None and n != (last + 1) & 255:
            return index, 'a pass is missing from the trace'
        last = n
        change(waiting[0])
        if compared:
            after = R.pass_after()
            if after in (4, 5):
                R.respawn()
            elif after == 1:
                break
        var('keys').value = low(t['keys'])
        var('rnd_ticks', c_uint32).value = low(t['ticks'])
        change(waiting[1])
        getattr(R, 'pass')()
        change(waiting[2])
        waiting = ([], [], [])
        if not compared:                    # what the menus leave behind: take it over
            for name, kind in (('pvy', c_uint16), ('rnd_seed', c_uint16), ('py', c_uint16)):
                var(name, kind).value = low(t['seed' if name == 'rnd_seed' else name])
        ours = {'room': var('room').value, 'top': var('top').value, 'px': var('px').value,
                'py': var('py', c_uint16).value, 'pvy': var('pvy', c_uint16).value,
                'psprite': var('psprite').value, 'seed': var('rnd_seed', c_uint16).value,
                'lives': var('lives').value}
        theirs = {k: low(t[k]) for k in ours}
        objects, enemies = block('objects', 6 * R.host_object_size()), block('enemies', 4 * R.host_enemy_size())
        for name, mem, size, step, count in (('object', objects, R.host_object_size(), 24, 6),
                                             ('enemy', enemies, R.host_enemy_size(), 20, 4)):
            for k in range(count):
                a, b = bytes(mem[k * size:k * size + 5]), bytes.fromhex(t[name + 's' if name == 'object' else 'enemies'])[k * step:k * step + 5]
                ours[f'{name}{k}'], theirs[f'{name}{k}'] = (a.hex() if a[0] else 0), (b.hex() if b[0] else 0)
        ours['score'], theirs['score'] = bytes(block('score', 6)).hex(), t['score']
        wrong = {k: (theirs[k], ours[k]) for k in ours if ours[k] != theirs[k]}
        if wrong and compared:
            return index, f'the Next and here differ: {wrong}'
        compared += 1
    print(f'level {level}: {compared} passes are the same')
    return None


rows = [line.split() for line in open(sys.argv[1])]
level = low(next(r for r in rows if r[0] != 'poke')[3])
# The trace has a change between two passes, and cannot tell where between them.
# So try all three moments where a difference follows one.
late = {}
while True:
    wrong = run(late)
    if not wrong:
        break
    n = wrong[0] - 1
    group = []
    while n > 0 and (rows[n][0] == 'poke' or not group and wrong[0] - n < 4):
        if rows[n][0] == 'poke':
            group.append(n)
        n -= 1
    if not group or late.get(group[0], 0) == 2:
        sys.exit(f'line {wrong[0] + 1}: {wrong[1]}')
    for n in group:
        late[n] = late.get(n, 0) + 1
