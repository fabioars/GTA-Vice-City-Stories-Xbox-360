"""The town's map drawn four times as fine, for the radar and for the menu -> /tmp/map/*.png. ui/mkmap.py <sheet 1024> <menu 512>"""
import sys,os,numpy as np,cv2
S=cv2.cvtColor(cv2.imread(sys.argv[1],-1),cv2.COLOR_BGRA2RGBA) if cv2.imread(sys.argv[1],-1).shape[2]==4 else None
M=cv2.cvtColor(cv2.imread(sys.argv[2],-1),cv2.COLOR_BGRA2RGBA); os.makedirs('/tmp/map',exist_ok=True)
C=np.array([[253,253,253],[0,0,0],[53,169,36],[160,155,133],[253,249,191],[127,174,224],[92,131,170]],'f4'); A=np.array([255,255,255,255,255,147,150],'f4'); K=8; N=1024
S[384:512,0:128]=S[300,60]
d=((S[:,:,None,:3].astype('f4')-C[None,None])**2).sum(3); W=np.exp(-d/2200); W/=W.sum(2,keepdims=True)+1e-9; W[:,:,1]*=1.08
e=np.ones((3,3),'u1')
for k in (2,4):      # the soft edges between two others are not a third
    m=(W.argmax(2)==k).astype('u1'); m=cv2.dilate(cv2.morphologyEx(m,cv2.MORPH_OPEN,e if k==4 else np.ones((2,2),'u1')),e); W[:,:,k]*=np.where(m>0,1,.05)
W/=W.sum(2,keepdims=True)
def fine(W,cols,pad=8,step=128):      # each kind of ground grown by itself; the strongest takes the point
    out=np.zeros((N*4,N*4,cols.shape[1]),'u1'); P=np.pad(W,((pad,pad),(pad,pad),(0,0)),'edge')
    for y in range(0,N,step):
        for x in range(0,N,step):
            p=P[y:y+step+2*pad,x:x+step+2*pad]; q=np.stack([cv2.resize(cv2.GaussianBlur(p[:,:,k],(0,0),.62),None,fx=K,fy=K,interpolation=cv2.INTER_CUBIC) for k in range(p.shape[2])],2).argmax(2); im=cols[q][pad*K:-pad*K,pad*K:-pad*K]; out[y*4:(y+step)*4,x*4:(x+step)*4]=np.round(cv2.resize(im,None,fx=.5,fy=.5,interpolation=cv2.INTER_AREA))
    return out
F=fine(W,np.hstack([C,A[:,None]])); cv2.imwrite('/tmp/map/radar.png',cv2.cvtColor(F,cv2.COLOR_RGBA2BGRA))
# where the menu's map lies on the sheet
land=((W[:,:,:5].sum(2)>.5)*1).astype('f4'); cyan=((abs(M[:,:,:3].astype(int)-[24,205,228]).sum(2)<130)&(M[:,:,3]>60)); ml=((M[:,:,3]>128)&~cyan).astype('f4'); g=cv2.GaussianBlur(S[:,:,:3].astype('f4').mean(2)*land,(0,0),1); mg=M[:,:,:3].astype('f4').mean(2)*ml; best=None
for rng in (np.arange(1.78,1.86,.01),None):
    if rng is None: rng=np.arange(best[1]-.01,best[1]+.0101,.001)
    for s in rng:
        for sy in ([s] if best is None or True else []):
            z=cv2.resize(g,None,fx=1/s,fy=1/s,interpolation=cv2.INTER_AREA); z=cv2.copyMakeBorder(z,80,80,80,80,cv2.BORDER_CONSTANT); r=cv2.matchTemplate(z,mg[20:500,20:480],cv2.TM_CCOEFF_NORMED); _,v,_,l=cv2.minMaxLoc(r)
            if best is None or v>best[0]: best=(v,s,(l[0]-100)*s,(l[1]-100)*s)
print('menu on the sheet',best)

v,s,ox,oy=best; T=np.array([[s*4*512/2048,0,ox*4],[0,s*4*512/2048,oy*4]],'f8')
L=fine(np.dstack([W[:,:,:5],W[:,:,5:].sum(2)]),np.eye(6,5,dtype='f4')*255)      # which ground is where, the water left out
w=[cv2.warpAffine(cv2.GaussianBlur(L[:,:,k],(0,0),.8),T,(2048,2048),flags=cv2.INTER_LINEAR|cv2.WARP_INVERSE_MAP).astype('f4')/255 for k in range(5)]; al=np.clip(sum(w),0,1); rgb=sum(w[k][:,:,None]*C[k] for k in range(5))
cw=cv2.resize(cv2.GaussianBlur(((M[:,:,3]>128)*1.).astype('f4'),(0,0),.8),(2048,2048),interpolation=cv2.INTER_CUBIC); ca=np.clip((cw-.5)*4+.5,0,1); ca=np.maximum(ca,al); out=(rgb+(1-al)[:,:,None]*np.array([26,203,226],'f4')); o=np.dstack([np.clip(out,0,255),ca*255]).round().astype('u1'); cv2.imwrite('/tmp/map/menu.png',cv2.cvtColor(o,cv2.COLOR_RGBA2BGRA))
