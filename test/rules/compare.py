'''Plays the rules of the game and the original side by side, with the same
random keys, and compares the state after every pass. test/README.md says how.

    compare.py LEVEL [SEED [PASSES]]

SECS is how long it runs, 25 if not set. BOSS=1 stays in the last fight.'''
import os, random, sys, time
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from original import *
from ctypes import *
from source import Level
class Obj(Structure): _fields_=[(n,t) for n,t in zip('type x y sprite flip w h state wait anim_lo anim_hi trigger step path path2 anim2_lo anim2_hi type2 dx dy'.split(),[c_uint8,c_uint8,c_uint16]+[c_uint8]*8+[c_uint16,c_uint8,c_uint16,c_uint16]+[c_uint8]*3+[c_int8]*2)]
class En(Structure): _fields_=[(n,t) for n,t in zip('type x y sprite dx anim trigger vy frac climb dist dist_max dead dead_dx stun sdx sdy'.split(),[c_uint8,c_uint8,c_uint16,c_uint8,c_int8,c_uint8,c_uint16,c_int16]+[c_uint8]*5+[c_int8,c_uint8,c_int8,c_int8])]
LV=int(sys.argv[1]);SEED=int(sys.argv[2]) if len(sys.argv)>2 else 1;N=int(sys.argv[3]) if len(sys.argv)>3 else 400
R=CDLL(str(ROOT/'build/test/rules.so'))
assert sizeof(Obj)==R.host_object_size() and sizeof(En)==R.host_enemy_size(),(sizeof(Obj),R.host_object_size(),sizeof(En),R.host_enemy_size())
def v(n,t=c_uint8): return t.in_dll(R,n)
class Tab(Structure): _fields_=[('start',c_uint8*30),('scores',c_uint8*42),('bang',c_uint8*6),('walk',c_uint8*7),('ew',c_uint8*3)]
T=Tab.in_dll(R,'tables');spr=lambda a:((MAIN[a-0x6000]|MAIN[a-0x5fff]<<8)-0xc26d)>>7
T.start[:]=MAIN[0x1c7e:0x1c9c];T.scores[:]=MAIN[0x1edb:0x1f05];T.bang[:]=[spr(0x92ed+2*i)&255 for i in range(6)];T.walk[:]=[spr(0x99d6+2*i) for i in range(7)];T.ew[:]=[spr(0x9e7d+2*i) for i in range(3)]
objs=(Obj*6).in_dll(R,'objects');ens=(En*4).in_dll(R,'enemies')
o=start(LV);M=o.mem
v('level').value=LV;mem=(c_uint8*0x5500).in_dll(R,'level_mem')
b=sectors(MAIN[0x240e+2*(LV-1)],MAIN[0x240f+2*(LV-1)],0x5500);mem[:]=b
R.level_ready();v('rnd_seed',c_uint16).value=0
assert bytes(mem)[0x600:0xa00] is not None
ticks=lambda:M[0x81b8]|M[0x81b9]<<8|M[0x81ba]<<16|M[0x81bb]<<24
sprn=lambda a:0xff if a==0 else (a-0xc26d)>>7
def ostate():
    w=o.w;s={}
    for n,a in dict(room=0x9ac0,top=0x87fc,px=0x9ad9,pfrac=0x9ac4,pfacing=0x9ade,crouch=0x9ac5,climb=0x9ac6,flying=0x938a,dying=0x9ac9,fallen=0x9ac8,bomb_xfrac=0x92fb,bomb_yfrac=0x92fc,poke_time=0x9ad0,laser_on=0x9ae1,bomb_on=0x9aea,bomb_time=0x9af3,ammo=0x8a69,bombs=0x8a6a,lives=0x8a68,boss=0x8951,timer_on=0x9ad6,probe_flags=0x908b).items(): s[n]=M[a]
    s['py']=w(0x9ada);s['pvy']=w(0x9ac2);s['psprite']=sprn(w(0x9adc));s['seed']=w(0x81b6);s['score']=bytes(M[0x7f05:0x7f0b]).hex()
    if s['laser_on']: s['laser']=(M[0x9ae2],w(0x9ae3))
    if s['bomb_on']: s['bomb']=(M[0x9aeb],w(0x9aec),sprn(w(0x9aee)),w(0x92f9),w(0x92f7))
    bs=s['boss']
    for i in range(6):
        a=0x7b7e+24*i;t=M[a]
        s['o%d'%i]=0 if not t else (t,M[a+1],w(a+2),sprn(w(a+4)))+(() if bs else (M[a+6]&0x7f,)+((M[a+14],w(a+15)) if w(a+15)>=0xa800 else (0,0)))
    for i in range(4):
        a=0x7c0f+23*i;t=M[a]
        s['e%d'%i]=0 if not t else (t,M[a+1],w(a+2),sprn(w(a+4)))+(() if bs else (M[a+6],M[a+9],w(a+14),M[a+16],M[a+17],M[a+20],M[a+22]))
    return s
def rstate():
    s={}
    for n in 'room top px pfrac pfacing crouch climb flying dying fallen bomb_xfrac bomb_yfrac poke_time laser_on bomb_on bomb_time ammo bombs lives boss timer_on probe_flags'.split(): s[n]=v(n).value
    s['py']=v('py',c_uint16).value;s['pvy']=v('pvy',c_uint16).value;s['psprite']=v('psprite').value;s['seed']=v('rnd_seed',c_uint16).value;s['score']=bytes((c_uint8*6).in_dll(R,'score')).hex()
    if s['laser_on']: s['laser']=(v('laser_x').value,v('laser_y',c_uint16).value)
    if s['bomb_on']: s['bomb']=(v('bomb_x').value,v('bomb_y',c_uint16).value,v('bomb_sprite').value,v('bomb_vy',c_uint16).value,v('bomb_vx',c_uint16).value)
    bs=s['boss']
    for i,q in enumerate(objs): s['o%d'%i]=0 if not q.type else (q.type,q.x,q.y,q.sprite)+(() if bs else (q.state,)+((q.step,q.path) if q.path>=0xa800 else (0,0)))
    for i,q in enumerate(ens): s['e%d'%i]=0 if not q.type else (q.type,q.x,q.y,q.sprite)+(() if bs else (q.dx&255,q.anim,q.vy&0xffff,q.frac,q.climb,q.dead,q.stun))
    return s
def tick(): v('rnd_ticks',c_uint32).value=ticks()
fails=0;passes=int(sys.argv[4]) if len(sys.argv)>4 else 0;seen=set(map(int,sys.argv[6].split(','))) if len(sys.argv)>6 else set()
prev=[None]
def diff(tag,h):
    global fails
    pv=prev[0];prev[0]=ostate()
    a,b=ostate(),rstate();a.pop('probe_flags');pf=b.pop('probe_flags')
    d={k:(a.get(k),b.get(k)) for k in sorted(set(a)|set(b)) if a.get(k)!=b.get(k)}
    x=bytes(M[0xc200:0xfd00]);y=bytes(mem)[0x1a00:]
    if x!=y and not d: d={'mem':[(hex(0xc200+i),x[i],y[i]) for i in range(len(x)) if x[i]!=y[i]][:5]}
    if d:
        fails+=1
        if fails<=4:
            print('L%d'%LV,tag,'ticks',ticks(),'orig,ours:',d);print('   last keys',h[-3:],'orig px,py',a['px'],a['py'],'pf %02x/%02x'%(M[0x908b],pf))
        return True
def begin():
    R.game_new();v('rnd_seed',c_uint16).value=o.w(0x81b6);tick();R.level_begin()
random.seed(SEED*10+LV);t0=float(sys.argv[5]) if len(sys.argv)>5 else time.time()
# the start used interrupts; seed is unused so far
begin()
v('pvy',c_uint16).value=o.w(0x9ac2);v('py',c_uint16).value=o.w(0x9ada);v('pfrac').value=M[0x9ac4];v('psprite').value=sprn(o.w(0x9adc));diff('start',[])
def rooms(L):
    t=L.word(0xc202);out=[];end=65535;n=0
    while t+8*n<end:
        r=L.at(t+8*n,8);w=lambda i:t+(r[i]<<8|r[i+1]);end=min(end,w(4),w(6));out.append((r[0]<<8|r[1],r[2],r[3],w(4),w(6)));n+=1
    return out
LEVEL=Level(LV)
rs=[(i,r) for i,r in enumerate(rooms(LEVEL)) if i==0 or r[0] or r[2]]
arr=[]
for i,(m,z,h,ex,ob) in rs:
    bb=LEVEL.data;a=ex
    while bb[a-0xa800]&0xf:
        f,row,to,off=bb[a-0xa800:a-0xa800+4];a+=4
        if f&0x80: continue
        # arrive in the other room at the side of the exit
        tt=(off)&0xff
        arr.append((to,(1 if f&3==1 else 2),off,f))
random.shuffle(arr)
KS={1:'X',2:'Z',4:'K',8:'O',16:'SP'}
for case in range(9999):
    if case and os.environ.get('BOSS'): arr=[(7,2,0,0x40)]
    if time.time()-t0>float(os.environ.get('SECS','25')) or fails>=4: break
    # places: the start, or the way into a room from a neighbour; row is near the player's row
    if arr and case:
        to,side,off,f=arr[case%len(arr)]
        row=20;
        room,ntop,x,y=to,(off-(row-0))&0xf8 if off>=0 else 0,(0xe8 if side==1 else 0),0
        mx=[q for q in rs if q[0]==to];mx=mx[0][1][2] if mx else 0
        cand=[t for t in range(0,mx+1,8)]
        ntop=random.choice(cand);y=random.choice([0x60,0x70,0x84,0x94,0xa4,0xb4,0xc4])+3
        if random.random()<.75: x=random.randrange(4,0xe0)
        fl=0xff if f&0x20 else 0;bs=20 if f&0x40 else 0
        for a,n,val in ((0x938a,'flying',fl),(0x8951,'boss',bs),(0x9ac6,'climb',0),(0x9ac5,'crouch',0)): o.m.set_memory_block(a,bytes([val]));v(n).value=val
        tick();call(o,0x899a,room,ntop,x,y);r=o.go(40000000)
        if r is None: print('hang orig');break
        R.host_enter(room,ntop,x,y)
        if diff('enter room %d top %d x %d y %d'%(room,ntop,x,y),[]): continue
    h=[];k=set()
    for p in range(N):
        if random.random()<.12: k=set(random.sample([1,2,4,8,16],random.choice([0,1,1,2,2,3])))
        if {1,2}<=k: k.discard(random.choice([1,2]))
        if {4,8}<=k: k.discard(random.choice([4,8]))
        kb=0xff
        for q in k: kb&=~q
        o.keys={KS[q] for q in k}
        o.m.set_memory_block(0x7253,bytes([kb]));o.m.set_memory_block(0x8a68,b'\6');v('lives').value=6
        if random.random()<.03:
            o.m.set_memory_block(0x8a69,b'\6\6');v('ammo').value=v('bombs').value=6
        v('keys').value=kb;h.append('%02x'%(kb&31));tick();v('sound_count').value=0;o.sfx=[]
        R['pass']();r=R.pass_after();
        s1=[x for x in (c_uint8*8).in_dll(R,'sounds')][:v('sound_count').value]
        if r==1: 
            break
        if r in (4,5): v('keys').value=kb;R.respawn()
        if o.go(60000000) is None: print('orig stopped',hex(o.m.pc));sys.exit()
        if 300<o.w(0x9ada) and not M[0x9ac9] or M[0x9aea] and 325<o.w(0x9aec):   # out of the map: the original reads other memory
            os.execv(sys.executable,[sys.executable]+[sys.argv[0],str(LV),str(SEED+100),str(N),str(passes),str(t0),','.join(map(str,seen))])
        passes+=1;seen.add(M[0x9ac0])
        if diff('case %d pass %d room %d'%(case,p,M[0x9ac0]),h): break
        s2=[x for x in o.sfx if 1]
        s2=[x for x in s2];
        if s2[:8]!=s1 and r not in(4,5) and not any(x&0x80 for x in s2):
            print('sounds',case,p,s2,s1);fails+=1;break
        if M[0x8a68]<5: pass
    if r==1:
        if time.time()-t0<22: os.execv(sys.executable,[sys.executable]+[sys.argv[0],str(LV),str(SEED+100),str(N),str(passes),str(t0),','.join(map(str,seen))])
        break
print('L%d seed %d: %d passes, %d cases, %d different, rooms %s %.0fs'%(LV,SEED,passes,case,fails,sorted(seen),time.time()-t0))
