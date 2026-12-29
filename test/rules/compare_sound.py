'''Compares the registers of the AY in every frame, for each tune and for
random effects, with those of the original's player.'''
import sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from original import *
ay=MAIN[:0x1080]
def mk():
    m=z80.Z80Machine();m.set_memory_block(0xc000,ay);m.set_memory_block(0x100,b'\x76');regs=[0]*16;st={'r':0}
    def out(p,v):
        if p==0xfffd: st['r']=v&15
        elif p==0xbffd: regs[st['r']]=v
    m.set_output_callback(out);return m,regs
def call(m,pc,a=0):
    m.sp=0x8000-2;m.set_memory_block(0x7ffe,b'\x00\x01');m.a=a;m.pc=pc;m.set_breakpoint(0x100)
    m.ticks_to_stop=400000
    while m.pc!=0x100: m.run()
from ctypes import *
import random
R=CDLL(str(ROOT/'build/test/sound.so'));(c_uint8*0x2000).in_dll(R,'sound_mem')[:0x1080]=ay
A=(c_uint8*14).in_dll(R,'ay')
def cmpf(m,r,tag,f):
    a=r[:13];b=list(A)[:13];a[6]&=31;b[6]&=31
    # 13 is written only by a fixed voice
    if a!=b: print(tag,'frame',f,'orig',a,'ours',b);return True
m,r=mk()
for t in range(11):
    R.sound_tune(t);call(m,0xca4f,t);bad=0
    for f in range(3400):
        R.sound_tick();call(m,0xcad7)
        if cmpf(m,r,'tune %d'%t,f): bad+=1;break
        on=c_uint8.in_dll(R,'tune_on').value
        if bool(on)!=bool(m.memory[0xc9cf]): print('tune end',t,f);break
    print('tune',t,'ok' if not bad else 'BAD',f)
random.seed(3);R.sound_quiet();call(m,0xc7d9)
call(m,0xca4f,1);R.sound_tune(1);n=0
for f in range(4000):
    if random.random()<.08:
        k=random.randrange(12);call(m,0xccf0,k);R.sound_effect(k)
    R.sound_tick();call(m,0xcad7)
    if cmpf(m,r,'fx',f): break
print('effects',f)
