"""The original in the z80 package's emulator (pip install z80). It never runs
the disk: a call of its disk routine gives it the sectors at once. Interrupts
come only while it waits for them, so a run is the same each time."""
import sys
from pathlib import Path
import z80

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/art'))
DISK = next((ROOT / 'original').glob('*.dsk')).read_bytes()


def sectors(track, sector, count):
    """count bytes from a sector on. A track is 10 sectors of 512, the first has 9."""
    out = b''
    while len(out) < count:
        start = 256 if not track else 256 + 0x1300 + (track - 1) * 0x1500
        start += 256 + (sector - 1) * 512
        out += DISK[start:start + 512]
        sector += 1
        if sector > (10 if track else 9):
            track, sector = track + 1, 1
    return out[:count]


MAIN = sectors(4, 4, 0x9EFE)
KEYS = {'CS': (0, 0), 'Z': (0, 1), 'X': (0, 2), 'E': (2, 2), '1': (3, 0), '2': (3, 1), '3': (3, 2), '4': (3, 3),
        '5': (3, 4), '0': (4, 0), 'P': (5, 0), 'O': (5, 1), 'EN': (6, 0), 'K': (6, 2), 'SP': (7, 0)}


class Orig:
    def __init__(s,timed=False):
        s.m=m=z80.Z80Machine();s.keys=set();s.reg=0;s.regs=[0]*16;s.aylog=None;s.timed=timed;s.ints=0
        img=bytearray(65536);img[0:0x4000]=b'\1\0'*0x2000;img[0x6000:0x6000+len(MAIN)]=MAIN
        m.set_memory_block(0,bytes(img));s.other={};s.bank=0
        m.set_input_callback(s.inp);m.set_output_callback(s.out)
        m.pc=0x7b7e;m.sp=0x6000;m.set_breakpoint(0x8418);s.bps=set()
        if not timed: m.set_breakpoint(0x7a54)
        s.mem=m.memory;s.loads=0;s.t=0;s.sfx=[]
        for a in (0x7a77,): m.set_breakpoint(a)
    def bp(s,a): s.m.set_breakpoint(a);s.bps.add(a)
    def inp(s,p):
        if p&1==0:
            v=0xbf
            for k in s.keys:
                r,b=KEYS[k]
                if not (p>>(8+r))&1: v&=~(1<<b)
            return v
        return 0xff
    def out(s,p,v):
        if p==0xfffd: s.reg=v&15
        elif p==0xbffd: s.regs[s.reg]=v
        elif p==0x7ffd and v&7!=s.bank:
            s.other[s.bank]=bytes(s.mem[0xc000:0x10000])
            s.m.set_memory_block(0xc000,s.other.get(v&7,bytes(16384)));s.bank=v&7
    def w(s,a): return s.mem[a]|s.mem[a+1]<<8
    def fire(s):
        if s.m.iff1 or 1: s.m.on_handle_active_int()
        s.ints+=1
    def go(s,limit=20000000):
        "run to one of our breakpoints; returns its address"
        m=s.m;over=True
        while True:
            if over and m._BREAKPOINT_MARK:
                m.ticks_to_stop=1000;m.step_over_breakpoint();s.t-=1000-m.ticks_to_stop;over=False
            if s.timed and s.t<=0: s.t+=70908;s.fire()
            n=min(limit,s.t if s.timed else limit);m.ticks_to_stop=n
            ev=m.run();used=n-(m.ticks_to_stop if m.ticks_to_stop<=n else 0);limit-=used
            if s.timed: s.t-=used
            if limit<=0: return None
            pc=m.pc
            if ev&m._BREAKPOINT_HIT:
                over=True
                if pc==0x8418:
                    b=sectors(m.a,m.c,m.de);m.set_memory_block(m.hl,b);s.loads+=1
                    m.pc=s.w(m.sp);m.sp=m.sp+2;over=False;continue
                if pc==0x7a77 and m.hl==0xccf0: s.sfx.append(m.a)
                elif pc==0x7a77: s.sfx.append(m.a|0x80)
                if pc==0x7a54:
                    if s.mem[0x7a60]<m.c: m.ticks_to_stop=100;m.step_over_breakpoint();s.fire();over=False
                if pc in s.bps: return pc
def start(level,timed=False):
    o=Orig(timed)
    for a in (0x7f85,0x810f,0x7d64): o.bp(a)
    k=0
    while True:
        if level==5: o.m.set_memory_block(0x804d,b'\xff')
        r=o.go(30000000);k+=1
        if r==0x7d64: break
        o.keys={'0' if r==0x810f else str(level)} if k%3 else set()
        assert k<900
    o.keys=set();o.m.clear_breakpoint(0x7f85);o.m.clear_breakpoint(0x810f);return o
def call(o,pc,a=0,c=0,e=0,hl=0):
    m=o.m;m.sp=(m.sp-2)&65535;m.set_memory_block(m.sp,bytes([0x64,0x7d]));m.a=a;m.c=c;m.e=e;m.hl=hl;m.pc=pc
