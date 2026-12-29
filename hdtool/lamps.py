import struct,lz4.block,numpy as np,cv2,re,subprocess,os
b=open('../mods/fl/lights-hd.bin','rb').read(); n=struct.unpack('<I',b[4:8])[0]; off=struct.unpack('<%dI'%n,b[8:8+4*n])
def unpack(i):
    if not off[i]: return None
    raw,st=struct.unpack('<II',b[off[i]:off[i]+8]); d=lz4.block.decompress(b[off[i]+8:off[i]+8+st],uncompressed_size=raw)
    wl,hl,depth,lev,col,var,tex=struct.unpack('<BBBBHHI',d[:12]); w,h=1<<wl,1<<hl; p=12
    if depth==4: x=np.frombuffer(d,np.uint8,(tex+1)//2,p); idx=np.stack([x&15,x>>4],1).ravel()[:tex].copy(); p+=(tex+1)//2
    else: idx=np.frombuffer(d,np.uint8,tex,p).copy(); p+=tex
    pal=np.frombuffer(d,np.uint8,col*4,p).reshape(-1,4).copy(); p+=col*4; out=[pal[idx[:w*h]].reshape(h,w,4)]
    for v in range(1,8):
        k=struct.unpack_from('<H',d,p)[0]; p+=2; pp=pal.copy()
        for _ in range(k): pp[d[p]]=list(d[p+1:p+5]); p+=5
        rb=struct.unpack_from('<I',d,p)[0]; p+=4; e=p+rb; ii=idx.copy(); at=0
        while p<e: s,c=struct.unpack_from('<HH',d,p); p+=4; at+=s; ii[at:at+c]=np.frombuffer(d,np.uint8,c,p); at+=c; p+=c
        out.append(pp[ii[:w*h]].reshape(h,w,4))
    return out
if __name__=='__main__':
    c=0; rows=[]
    for i in range(n):
        o=unpack(i)
        if o is None: print('none',i); continue
        if i<6: rows.append(np.hstack([cv2.resize(x[:,:,[2,1,0]],(160,160)) for x in o]))
    print(n); cv2.imwrite('/tmp/a.jpg',np.vstack(rows))
