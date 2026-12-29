#!/usr/bin/env python3
"""Compares the registers of the AY that tune.plan has logged with those of the
original: the same states in the same order.

    tune.py LOG [TUNE]        TUNE is 0, the title, if not given
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'test/rules'))
from original import MAIN  # noqa: E402
import z80  # noqa: E402

regs, chosen = [0] * 16, [0]
m = z80.Z80Machine()
m.set_memory_block(0xC000, MAIN[:0x1080])


def out(port, value):
    if port == 0xFFFD:
        chosen[0] = value & 15
    elif port == 0xBFFD:
        regs[chosen[0]] = value


def call(pc, a=0):
    m.sp = 0x7FFE
    m.set_memory_block(0x7FFE, b'\x00\x01')
    m.a, m.pc, m.ticks_to_stop = a, pc, 400000
    while m.pc != 0x100:
        m.run()


m.set_output_callback(out)
m.set_breakpoint(0x100)
call(0xCA4F, int(sys.argv[2]) if len(sys.argv) > 2 else 0)
want = []
for _ in range(3000):
    call(0xCAD7)
    state = bytes(regs[:6] + [regs[6] & 31] + regs[7:13]).hex()
    if not want or want[-1] != state:
        want.append(state)
got = [line.strip() for line in open(sys.argv[1])]
got = [bytes(b & 31 if i == 6 else b for i, b in enumerate(bytes.fromhex(g))).hex() for g in got]
start = next(i for i, g in enumerate(got) if g == want[1])
got = got[start:]
n = next((i for i, g in enumerate(got) if g != want[i + 1]), len(got))
print(f'{n} of {len(got)} states are the same')
sys.exit(n != len(got))
