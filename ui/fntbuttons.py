"""The controller's buttons into the letters of a language that has its own (game/fonts/russian.fnt, polish.fnt, japanese.fnt, made by ui/mkfonts.py):
the four it has are drawn anew and the port's other ones (ui/mkbuttons.py, GAME) are added under the last letters. ui/fntbuttons.py <in.fnt> <out.fnt>
Only the blocks of the picture that change are packed again; the letters stay as they were."""
import sys,struct,io,numpy as np
from PIL import Image
import mkbuttons
def dxt5(a):      # as in ui/mkfonts.py
    h,w=a.shape[:2]; b=a.reshape(h//4,4,w//4,4,4).transpose(0,2,1,3,4).reshape(-1,16,4).astype(np.int32); n=len(b)
    al=b[:,:,3]; hi=al.max(1); lo=al.min(1); same=hi==lo; r=np.maximum(hi-lo,1)[:,None]; q=np.rint((hi[:,None]-al)*7/r).astype(np.int64); q=np.where(q==0,0,np.where(q==7,1,q+1)); q[same]=0
    bits=np.zeros(n,np.uint64)
    for i in range(16): bits|=q[:,i].astype(np.uint64)<<np.uint64(3*i)
    c=b[:,:,:3].astype(np.float32); vis=al>8; g=c.mean(2); I=np.arange(n); M=np.where(vis,g,-1).argmax(1); N=np.where(vis,g,999).argmin(1); hi3=c[I,M]; lo3=np.where(vis.any(1)[:,None],c[I,N],hi3); hi3=np.where(vis.any(1)[:,None],hi3,255); lo3=np.where(vis.any(1)[:,None],lo3,255)
    c565=lambda v:((v[:,0].astype(int)>>3)<<11|(v[:,1].astype(int)>>2)<<5|v[:,2].astype(int)>>3).astype(np.uint16); c0=c565(hi3); c1=c565(lo3); sw=c0<c1; c0,c1=np.where(sw,c1,c0),np.where(sw,c0,c1); hi3,lo3=np.where(sw[:,None],lo3,hi3),np.where(sw[:,None],hi3,lo3)
    d=hi3-lo3; dd=np.maximum((d*d).sum(1),1)[:,None]; s=np.rint(((hi3[:,None]-c)*d[:,None]).sum(2)*3/dd).clip(0,3).astype(np.int64); s=np.array([0,2,3,1])[s]; s[c0<=c1]=0; cb=np.zeros(n,np.uint32)
    for i in range(16): cb|=s[:,i].astype(np.uint32)<<np.uint32(2*i)
    o=np.zeros((n,8),np.uint16); o[:,0]=hi|lo<<8
    for i in range(3): o[:,1+i]=(bits>>np.uint64(16*i))&np.uint64(0xffff)
    o[:,4]=c0; o[:,5]=c1; o[:,6]=cb&0xffff; o[:,7]=cb>>16; return o
def undxt(words,w):      # big-endian words of one level -> the picture
    hd=struct.pack('<4s7I44x',b'DDS ',124,0x1007,w,w,0,0,0)+struct.pack('<II4s5I',32,4,b'DXT5',0,0,0,0,0)+struct.pack('<5I',0x1000,0,0,0,0); return Image.open(io.BytesIO(hd+words.astype('<u2').tobytes())).convert('RGBA')
def main(src,dst):
    d=open(src,'rb').read(); assert d[:4]==b'VFNT'; nl,nb=struct.unpack('>II',d[4:12]); F=[list(struct.unpack('>IIIII',d[12+k*20:32+k*20])) for k in range(3)]; n=nl+nb; cb=(n*2+3)&~3; gb=(n*42+3)&~3
    codes=list(struct.unpack('>%dH'%n,d[72:72+n*2])); recs=np.frombuffer(d,'>u2',n*21,72+cb).reshape(3,n,7).astype(np.int64); body=d[72+cb+gb:]
    P,L=F[0][1],F[0][3]; S=P/L; lv=[np.frombuffer(body,'>u2',(P>>l)**2//2,sum((P>>i)**2 for i in range(l))).reshape(-1,8).copy() for l in range(F[0][2])]; im=undxt(lv[0],P); was=np.asarray(im).copy()
    have={c-0xe000:i for i,c in enumerate(codes) if c>=0xe000}; old=recs[0,nl:]; step=int(old[1][5]-old[0][5]) if nb>1 else 23; h=int(old[0][3]); z=round(21*S)
    used=np.where(np.asarray(im)[:,:,3].max(1)>16)[0].max()/S; y=int(np.ceil(used))+3; x=0; add=[]
    def draw(k,x,y): im.paste((255,255,255,0),(round(x*S),round(y*S),round((x+22)*S),round((y+h)*S))); im.paste(mkbuttons.make(mkbuttons.FILES[mkbuttons.NAMES.index(k)],z),(round(x*S),round(y*S)+max(0,round(.6*S))))
    for c,k in mkbuttons.GAME:
        if ord(c) in have: r=recs[0,have[ord(c)]]; draw(k,int(r[5]),int(r[6])); continue
        if x+step>L: x=0; y+=h+1
        assert y+h<=L,'no room left'; draw(k,x,y); add.append((ord(c),x,y)); x+=step
    # the records: the first font's, and in the others what the old buttons have there (the same places counted in their measure, or an empty one)
    out=[]
    for f in range(3):
        o=recs[f,nl:]; same=F[f][4]==0 and f>0; R=[list(r) for r in recs[f]]
        for c,x,y in add: R.append([0,22,0,h,0xe000+c,x,y] if f==0 else [0,max(1,round(22*F[f][3]/L)),0,int(o[0][3]),0xe000+c,round(x*F[f][3]/L),round(y*F[f][3]/L)] if same else list(o[0][:4])+[0xe000+c]+list(o[0][5:]))
        out.append(R)
    codes+=[0xe000+c for c,_,_ in add]; n2=len(codes); assert n2*42<=0x30000
    # the picture: only the blocks that are no longer what they were, at each size
    now=np.asarray(im); w=P
    for l in range(len(lv)):
        a=now if l==0 else np.asarray(Image.fromarray(now).convert('RGBa').resize((w,w),Image.BOX).convert('RGBA')); b=was if l==0 else np.asarray(Image.fromarray(was).convert('RGBa').resize((w,w),Image.BOX).convert('RGBA'))
        ch=(a!=b).any(2).reshape(w//4,4,w//4,4).any((1,3)).ravel(); lv[l][ch]=dxt5(a)[ch]; w//=2
    hd=struct.pack('>4sII',b'VFNT',nl,len(codes)-nl)+b''.join(struct.pack('>IIIII',*f) for f in F)+struct.pack('>%dH'%n2,*codes); hd+=b'\0'*(-len(hd)%4)
    for R in out: hd+=b''.join(struct.pack('>7H',*(int(v)&0xffff for v in r)) for r in R)
    hd+=b'\0'*(-len(hd)%4); rest=body[sum(v.size for v in lv)*2:]; open(dst,'wb').write(hd+b''.join(v.astype('>u2').tobytes() for v in lv)+rest); print(dst.split('/')[-1],len(codes)-nl,'buttons,',len(add),'new, from line',add[0][2] if add else '-','of',L)
if __name__=='__main__': main(*sys.argv[1:3])
