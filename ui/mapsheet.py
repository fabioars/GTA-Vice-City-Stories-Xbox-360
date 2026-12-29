# mapsheet.py out.png: the radar's sixty-four pieces out of the disc's archive, laid together
import sys,numpy as np
from PIL import Image
b=open('data/game/PSP_GAME/USRDIR/RUNDATA/GTA3PSP.IMG','rb').read(); O=Image.new('RGBA',(1024,1024))
K=np.array([[253,249,191],[0,0,0],[126,172,221],[253,253,253],[53,169,36],[160,155,133]])
def piece(k):
    o=0x16f7800+k*0x2800; e=b[o:o+0x2800]; best=None
    for d in range(0x40,0xc0,4):
        r=np.frombuffer(e[d:d+0x2000],'u1').reshape(16,4,8,16).transpose(0,2,1,3).reshape(128,64); ix=np.stack([r&15,r>>4],2).reshape(128,128); j=ix.astype(int); u=np.bincount(ix.ravel(),minlength=16)/16384
        for g in range(-32,36,4):
            pal=np.frombuffer(e[d+0x2000+g:d+0x2040+g],'u1').reshape(16,4); near=np.stack([abs(pal[:,:3].astype(int)-c).sum(1) for c in K]).min(0); im=pal[ix]; c=im[:,:,:3].astype(int)
            s=float((abs(np.diff(c,axis=0)).sum(2)>90).mean()+(abs(np.diff(c,axis=1)).sum(2)>90).mean())+float((u*np.minimum(near,200)).sum())/20+(float((u*(pal[:,3]<90)).sum())*5)
            if best is None or s<best[0]-1e-6: best=(s,(hex(d),g,round(s,2)),im)
    return best
for k in range(64):
    s,d,im=piece(k); O.paste(Image.fromarray(im.astype('u1')),(k%8*128,k//8*128)); print(k,*d,round(s,2),end='; ')
O.save(sys.argv[1]); O.convert('RGB').save('/tmp/c.png')
