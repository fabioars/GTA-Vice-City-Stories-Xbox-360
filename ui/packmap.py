"""The finer map -> data/game/maps.dat, and hd.lst told of it. ui/packmap.py: after mapsheet.py and mkmap.py"""
import struct,sys,re,xxhash,numpy as np,cv2,os
src=open('ui/mkfonts.py').read(); a=src.index('def dxt5'); exec(src[a:src.index('def outline')])
exec(open('ui/mapsheet.py').read().split('for k in range(64)')[0].replace('import sys,',"import sys as _s,"))
H='/home/claude/vcs/hdtool/hd.lst'; L=open(H+'.keep' if os.path.exists(H+'.keep') else H,'rb').read(); open(H+'.keep','wb').write(L)
nk,nt=struct.unpack('>II',L[4:12]); KEYS={struct.unpack('>II',L[12+i*12:20+i*12]):struct.unpack('>I',L[20+i*12:24+i*12])[0] for i in range(nk)}; q=12+nk*12; T=L[q:q+nt*16]; rest=L[q+nt*16:]
o=open('data/game/maps.dat','wb'); n=nt; had=new=0
def put(im):
    global T,n
    at=o.tell(); w=im.shape[0]; lv=0; m=im.astype('f4')
    while w>=4: o.write(dxt5(m.round().astype('u1'))); w//=2; lv+=1; m=cv2.resize(m,(max(1,w),max(1,w)),interpolation=cv2.INTER_AREA) if w else m
    sz=o.tell()-at; o.write(bytes(-o.tell()%2048)); T+=struct.pack('>HHBBHII',im.shape[1],im.shape[0],1,lv,0,at//2048|0x80000000,sz); n+=1; return n-1
rd=lambda p:cv2.cvtColor(cv2.imread(p,-1),cv2.COLOR_BGRA2RGBA)
R=rd('/tmp/map/radar.png')
for k in range(64):
    s,d,im=piece(k); r=0x16f7800+k*0x2800+int(d[0],16); key=(xxhash.xxh32(b[r+0x2000+d[1]:][:64],0xC0108888).intdigest()^0xc500ff03^0x707,xxhash.xxh64(b[r:r+0x2000],0xBACD7814).intdigest()&0xffffffff)
    if key in KEYS: had+=1
    else: new+=1
    if KEYS.get(key,0)>=nt: continue
    KEYS[key]=put(R[k//8*512:k//8*512+512,k%8*512:k%8*512+512])
KEYS[(0x18d164d2,0xfeb2e548)]=put(rd('/tmp/map/menu.png'))
open(H,'wb').write(struct.pack('>4sII',b'VHD1',len(KEYS),n)+b''.join(struct.pack('>III',*k,v) for k,v in sorted(KEYS.items()))+T+rest); print(had,'known',new,'not;',n-nt,'pictures',o.tell()>>10,'KB')
