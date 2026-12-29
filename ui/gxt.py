import struct
def load(p):
    d=open(p,'rb').read(); n=struct.unpack('<I',d[4:8])[0]//12; R=[]
    for i in range(n):
        nm,o=struct.unpack('<8sI',d[8+i*12:20+i*12]); pre=b''
        if d[o:o+4]!=b'TKEY': pre=d[o:o+8]; o+=8
        k=struct.unpack('<I',d[o+4:o+8])[0]; q=o+8+k; L=[]
        for j in range(k//12):
            off,key=struct.unpack('<I8s',d[o+8+j*12:o+20+j*12]); s=e=q+8+off
            while d[e:e+2]!=b'\0\0': e+=2
            L.append([key,d[s:e].decode('utf-16le')])
        R.append((nm,pre,L))
    return R
def save(p,R):
    out=b''; tab=b''; at=8+12*len(R)
    for nm,pre,L in R:
        out+=b'\0'*(-(at+len(out))%4); tab+=struct.pack('<8sI',nm,at+len(out)); ks=b''; ds=b''; seen={}
        for key,t in L:
            if t not in seen: seen[t]=len(ds); ds+=t.encode('utf-16le')+b'\0\0'
            ks+=struct.pack('<I8s',seen[t],key)
        ds+=b'\0'*(-len(ds)%4); out+=pre+struct.pack('<4sI',b'TKEY',len(ks))+ks+struct.pack('<4sI',b'TDAT',len(ds))+ds
    open(p,'wb').write(struct.pack('<4sI',b'TABL',len(tab))+tab+out)
