# the photos of the people (and cars) taken by the parade (rt/story.cpp), without their green background: 16 bits a dot, the top one says it is there
import pickle,numpy as np,sys
from PIL import Image
kind=sys.argv[1]; L=dict((k,(b,s)) for k,b,s in pickle.load(open(sys.argv[2],'rb')))
W,H=(128,272) if kind=='people' else (320,180)
ids=[0]+list(range(155,168)) if kind=='people' else []
ids=[i for i in ids if i in L]+[i for i in sorted(L) if i not in ids]
o=b''
for i in ids:
    b,s=L[i]; a=np.frombuffer(b,np.uint8).reshape(s[1],s[0],3).astype(np.float32)
    g=(a[...,1]>200)&(a[...,0]<70)&(a[...,2]<70); m=Image.fromarray(np.where(g,0,255).astype(np.uint8))
    r=a.copy(); r[g]=0; pre=np.dstack([r,np.where(g,0,255)]).astype(np.uint8)
    q=np.asarray(Image.fromarray(pre).resize((W,H),Image.LANCZOS)).astype(np.float32); al=q[...,3]; c=np.where(al[...,None]>0,q[...,:3]*255/np.maximum(al[...,None],1),0); c=np.clip(c*1.15,0,255); c[...,1]=np.minimum(c[...,1],np.maximum(c[...,0],c[...,2])*1.25+20)
    v=(c[...,0].astype(int)>>3<<10)|(c[...,1].astype(int)>>3<<5)|(c[...,2].astype(int)>>3)|((al>110).astype(int)<<15); o+=v.astype('<u2').tobytes()
open('data/game/%s.bin'%kind,'wb').write(o); print(len(ids),len(o))
if kind=='people': open('rt/skins.inc','w').write('// everyone in the city, by the number of the model: Vic in his clothes first\nconst short kSkins[] = {%s}; const int kSkinsN = %d;\n'%(', '.join(map(str,ids)),len(ids)))
else: print(ids)
