"""BOXXY's pictures: the thirteen artworks, the page of the languages, the notices in ten languages -> <game folder>/backgrounds. ui/mkart.py <folder with art2, av> <game folder>"""
import cv2,numpy as np,sys,glob,os
src,game=sys.argv[1:3]; O=game+'/backgrounds/'
for f in glob.glob(O+'*'): os.remove(f)
def save(a,n):
    t=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16; d=np.tile(t,(180,320)); a=a.astype(np.float32); q=lambda c,b:np.minimum((c*((1<<b)-1)/255+d).astype(int),(1<<b)-1)
    (q(a[:,:,2],5)<<11|q(a[:,:,1],6)<<5|q(a[:,:,0],5)).astype('<u2').tofile(O+n+'.bin')
R=lambda f:cv2.resize(cv2.imread(f),(1280,720),interpolation=cv2.INTER_AREA)
A=sorted(glob.glob(src+'/art2/*.png'))
for i,f in enumerate(A): save(R(f),'loading%d'%(i+1))
a=R(A[11]).astype(np.float32); b=cv2.GaussianBlur(a,(0,0),14)*.42; m=np.zeros((720,1280),np.float32); cv2.rectangle(m,(49,46),(531,684),1,-1); m=cv2.GaussianBlur(m,(0,0),2.2)[...,None]; save(a*(1-m)+b*m,'language')      # blurred behind the words only
for l,n in enumerate(('PT-BR','EN','ES','FR','DE','IT','JA','RU','FIL','PL')):      # the ring is taken out: the game turns its own
    a=R(src+'/av/PNG/VCS-Avisos-%s.png'%n); y0,y1,x0,x1=632,692,1172,1206; p=a[y0:y1,x0:x1]; L=a[y0:y1,x0-2:x0-1].astype(np.float32); Q=a[y0:y1,x1:x1+1].astype(np.float32); k=np.linspace(0,1,x1-x0)[None,:,None]
    if l==0: cv2.imwrite('/tmp/ring0.png',a[610:712,1000:1260])
    a[y0:y1,x0:x1]=(cv2.GaussianBlur(L,(1,9),3).reshape(-1,1,3)*(1-k)+cv2.GaussianBlur(Q,(1,9),3).reshape(-1,1,3)*k).round(); a.tofile(O+'notice%d.bin'%l)
    if l in (0,6): cv2.imwrite('/tmp/ring%d.png'%(l+1),a[610:712,1000:1260])
