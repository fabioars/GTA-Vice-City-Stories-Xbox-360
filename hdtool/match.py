import struct,numpy as np,cv2,io
from PIL import Image
from lamps import unpack,n
T=[tuple(map(int,l.split())) for l in open('hd.idx')]; D=np.memmap('hd.dat',np.uint8,'r')
def level(t,want):
    w,h,f,lv,at,sz=t; bs=16 if f else 8; p=at; l=0
    while max(w,h)>want and l+1<lv: p+=((w+3)//4)*((h+3)//4)*bs; w=max(1,w//2); h=max(1,h//2); l+=1
    d=np.array(D[p:p+((w+3)//4)*((h+3)//4)*bs]).reshape(-1,2)[:,::-1].tobytes()
    hd=struct.pack('<4s7I44x','DDS '.encode(),124,0x1007,h,w,0,0,0)+struct.pack('<II4s5I',32,4,b'DXT5' if f else b'DXT1',0,0,0,0,0)+struct.pack('<5I',0x1000,0,0,0,0)
    return np.array(Image.open(io.BytesIO(hd+d)).convert('RGBA'))
if __name__=='__main__':
    S=[];I=[]
    for i,t in enumerate(T):
        if t[3]==0 or t[0]!=t[1] or t[0]<64: continue
        S.append(cv2.resize(level(t,32)[:,:,:3],(32,32),interpolation=cv2.INTER_AREA).astype(np.float32).ravel()); I.append(i)
    S=np.array(S); N=S-S.mean(1,keepdims=True); N/=np.linalg.norm(N,axis=1,keepdims=True)+1e-6; names=[l.split('\t')[0].split('ULUS10160/')[1] for l in open('list')]; rows=[]; out={}
    for c in range(n):
        o=unpack(c)[0]; q=cv2.resize(o[:,:,:3],(32,32),interpolation=cv2.INTER_AREA).astype(np.float32).ravel(); q-=q.mean(); q/=np.linalg.norm(q); s=N@q; k=np.argsort(-s)[:4]; out[c]=[(I[j],float(s[j])) for j in k]; print(c,o.shape[:2],['%s %.3f %dx%d'%(names[I[j]][-20:-6],s[j],*T[I[j]][:2]) for j in k[:3]])
        rows.append(np.hstack([cv2.resize(o[:,:,:3],(100,100))]+[cv2.resize(level(T[I[k[0]]],256)[:,:,:3],(100,100))]))
    G=[np.vstack(rows[i::12]) for i in range(12)]; m=max(g.shape[0] for g in G); cv2.imwrite('/tmp/a.jpg',np.hstack([np.pad(g,((0,m-g.shape[0]),(0,4),(0,0))) for g in G])[:,:,::-1]); import json; json.dump(out,open('match.json','w'))
