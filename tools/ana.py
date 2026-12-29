import struct,collections
d=open('boot.elf','rb').read()
sh=[struct.unpack_from('<10I',d,4609516+i*40) for i in range(62)]
ss=sh[61]; nm=lambda o:d[ss[4]+o:d.index(b'\0',ss[4]+o)].decode()
R=collections.Counter(); ph=[struct.unpack_from('<8I',d,52+i*32) for i in range(2)]
print([list(map(hex,p)) for p in ph])
for s in sh:
    if s[1]==0x700000a0:
        n=nm(s[0])
        for i in range(s[5]//8):
            o,inf=struct.unpack_from('<II',d,s[4]+i*8); R[(n,inf&255,inf>>8)]+=1
for k,v in sorted(R.items()): print(k,v)
W=struct.unpack_from('<%dI'%(0x36ef1c//4),d,0x80)
C=collections.Counter()
for w in W:
    op=w>>26
    if op==0: C['spec',w&63,(w>>21&31) if w&63 in(2,) else (w>>6&31) if w&63==6 else 0]+=1
    elif op==1: C['regimm',w>>16&31]+=1
    elif op==17: 
        f=w>>21&31; C['cop1',f,(w&63) if f>=16 else (w>>16&31) if f==8 else 0]+=1
    elif op in(28,31): C[op,w&63,(w>>6&31) if w&63==32 else 0]+=1
    elif op==60: C['mat',w>>23&7,w>>21&3]+=1
    elif op==16: C['cop0',w]+=1
    else: C[op]+=1
print(sorted(C.items(),key=str))
print('k0/k1/gp use',sum(1 for w in W if (w>>21&31) in(26,27) and w>>26 in(35,43)))
