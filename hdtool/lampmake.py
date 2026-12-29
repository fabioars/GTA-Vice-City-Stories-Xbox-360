import struct,json,io,os,numpy as np,cv2
from PIL import Image
from lamps import unpack,n
import match; from match import level,T
names=[l.split('\t')[0] for l in open('list')]; M=json.load(open('match.json'))
o34=unpack(34)[0]; best=(-1,0)      # the one that is not square
for i,t in enumerate(T):
    if t[3] and t[0]==2*t[1] and t[0]>=64 and t[1]>=32 and i<5945:
        a=cv2.resize(level(t,64)[:,:,:3],(64,32)).astype(float).ravel(); b=cv2.resize(o34[:,:,:3],(64,32),interpolation=cv2.INTER_AREA).astype(float).ravel(); best=max(best,(np.corrcoef(a,b)[0,1],i))
print('34:',best); M['34']=[(best[1],best[0])]
def dxt(im,a):
    b=io.BytesIO(); Image.fromarray(im if a else im[:,:,:3]).save(b,'DDS',pixel_format='DXT5' if a else 'DXT1'); return np.frombuffer(b.getvalue()[128:],np.uint8).reshape(-1,2)[:,::-1].tobytes()
L=open('hd.lst','rb').read(); K,N=struct.unpack('>II',L[4:12]); N=5945; body=L[12:12+K*12+N*16]; f=open('hd.dat','r+b'); f.seek(0,2); at=f.tell(); at=sum(1 for _ in ()) or max(t[4]+(t[5]+2047&~2047) for t in T); f.seek(at); f.truncate(); rec=b''; tab=[0xffffffff]*(72*8); show=[]; m_=0
for c in range(n):
    v=unpack(c); i,s=M[str(c)][0]; art=[x.copy() for x in v]
    if s>.76: base=level(T[i],512); a=T[i][2]
    else: base=cv2.resize(v[0],None,fx=2,fy=2,interpolation=cv2.INTER_CUBIC); a=0; print('own art',c,s)
    h,w=base.shape[:2]; off=cv2.resize(v[0][:,:,:3],(w,h),interpolation=cv2.INTER_LINEAR).astype(np.int16); made={}
    for k in range(1,8):
        key=v[k].tobytes()
        if (v[k]==v[0]).all(): continue
        if key in made: tab[c*8+k]=made[key]; continue
        lit=cv2.resize(v[k][:,:,:3],(w,h),interpolation=cv2.INTER_CUBIC); d=np.abs(cv2.resize(v[k][:,:,:3],(w,h),interpolation=cv2.INTER_LINEAR).astype(np.int16)-off).max(2)
        m=(d>14).astype(np.uint8)*255; m=cv2.morphologyEx(m,cv2.MORPH_CLOSE,np.ones((9,9),np.uint8)); m=cv2.GaussianBlur(m,(5,5),0)[:,:,None]/255.
        out=base.copy(); out[:,:,:3]=np.clip(base[:,:,:3]*(1-m)+lit*m,0,255).astype(np.uint8)
        data=b''; q=out; lv=0; ww,hh=w,h
        while 1:
            p=q
            if ww<4 or hh<4: p=np.pad(q,((0,max(0,4-hh)),(0,max(0,4-ww)),(0,0)),'edge')
            data+=dxt(np.ascontiguousarray(p),a); lv+=1
            if ww==1 and hh==1: break
            ww=max(1,ww//2); hh=max(1,hh//2); q=cv2.resize(out,(ww,hh),interpolation=cv2.INTER_AREA)
        tid=N+m_; m_+=1; made[key]=tid; tab[c*8+k]=tid; rec+=struct.pack('>HHBBHII',w,h,a,lv,0,at//2048,len(data)); f.write(data); pad=-len(data)%2048; f.write(b'\0'*pad); at+=len(data)+pad
        if k in(5,6) and c%6==0: show.append(cv2.resize(out[:,:,[2,1,0]],(200,200)))
f.close(); open('hd.lst','wb').write(struct.pack('>4sII',b'VHD1',K,N+m_)+body+rec+struct.pack('>4s576I',b'LAMP',*tab)); print('lit pictures',m_,at)
cv2.imwrite('/tmp/a.jpg',np.vstack([np.hstack(show[i:i+8]) for i in range(0,len(show)//8*8,8)]))
