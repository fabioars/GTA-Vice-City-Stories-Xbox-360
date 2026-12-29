"""Letters for Russian and Japanese in the game's three fonts -> <out>/russian.fnt, japanese.fnt. ui/mkfonts.py <out> <json ru> <json jp>
"VFNT", glyphs, buttons, then for each font: the game picture's hash, real size, levels, size as the game counts it, bytes; codes; glyph records (seven 16-bit) for each font; pictures (DXT5, big-endian words)."""
import sys,json,struct,numpy as np
from PIL import Image,ImageDraw,ImageFont,ImageFilter
F='/home/claude/vcs/fonts/'; out=sys.argv[1]; HASH=[0x4253fa88,0x976129dd,0xfbebfff3]; HT=[23,30,40]
fs=[]
for l in open(F+'glyphs.txt'):
    p=l.split('dev: ')[1].split()
    if p[0]=='font': fs.append({})
    else: v=list(map(int,p[2:])); fs[-1][(int(p[1]),v[4])]=v
PG=[Image.open(F+'page%d.png'%(i+1)).convert('RGBA') for i in range(3)]; CJK='/usr/share/fonts/opentype/noto/NotoSansCJK-%s.ttc'
import re
_t=open('x360/icons.h').read(); _v=np.array([int(x,16) for x in re.findall(r'0x[0-9a-f]+',_t[_t.index('kIcons'):])][:4*42*42],np.uint32).reshape(4,42,42)
ICON={ord('T'):0,ord('S'):1,ord('X'):2,ord('O'):3}
def icon(k,s): v=_v[ICON[k]]; return Image.fromarray(np.dstack([v>>16&255,v>>8&255,v&255,v>>24]).astype(np.uint8),'RGBA').resize((s,s),Image.LANCZOS)
def dxt5(a):
    h,w=a.shape[:2]; b=a.reshape(h//4,4,w//4,4,4).transpose(0,2,1,3,4).reshape(-1,16,4).astype(np.int32); n=len(b)
    al=b[:,:,3]; hi=al.max(1); lo=al.min(1); same=hi==lo; r=np.maximum(hi-lo,1)[:,None]; q=np.rint((hi[:,None]-al)*7/r).astype(np.int64); q=np.where(q==0,0,np.where(q==7,1,q+1)); q[same]=0
    bits=np.zeros(n,np.uint64)
    for i in range(16): bits|=q[:,i].astype(np.uint64)<<np.uint64(3*i)
    c=b[:,:,:3].astype(np.float32); vis=al>8; g=c.mean(2); I=np.arange(n); M=np.where(vis,g,-1).argmax(1); N=np.where(vis,g,999).argmin(1); hi3=c[I,M]; lo3=np.where(vis.any(1)[:,None],c[I,N],hi3); lo3=np.minimum(lo3,999); hi3=np.where(vis.any(1)[:,None],hi3,255); lo3=np.where(vis.any(1)[:,None],lo3,255)
    c565=lambda v:((v[:,0].astype(int)>>3)<<11|(v[:,1].astype(int)>>2)<<5|v[:,2].astype(int)>>3).astype(np.uint16); c0=c565(hi3); c1=c565(lo3); sw=c0<c1; c0,c1=np.where(sw,c1,c0),np.where(sw,c0,c1); hi3,lo3=np.where(sw[:,None],lo3,hi3),np.where(sw[:,None],hi3,lo3)
    d=hi3-lo3; dd=np.maximum((d*d).sum(1),1)[:,None]; s=np.rint(((hi3[:,None]-c)*d[:,None]).sum(2)*3/dd).clip(0,3).astype(np.int64); s=np.array([0,2,3,1])[s]; s[c0<=c1]=0; cb=np.zeros(n,np.uint32)
    for i in range(16): cb|=s[:,i].astype(np.uint32)<<np.uint32(2*i)
    o=np.zeros((n,8),np.uint16); o[:,0]=hi|lo<<8
    for i in range(3): o[:,1+i]=(bits>>np.uint64(16*i))&np.uint64(0xffff)
    o[:,4]=c0; o[:,5]=c1; o[:,6]=cb&0xffff; o[:,7]=cb>>16; return o.astype('>u2').tobytes()
def outline(m,w,edge):      # white letters, the first font's with a dark edge
    a=np.asarray(m,np.float32)
    if not edge: return Image.fromarray(np.dstack([np.full(a.shape,255,np.uint8)]*3+[a.astype(np.uint8)]),'RGBA')
    k=2*w+1; e=np.asarray(m.filter(ImageFilter.MaxFilter(k)).filter(ImageFilter.GaussianBlur(w*.35)),np.float32); e=np.maximum(e,a); c=np.where(e>0,a/np.maximum(e,1)*255,0); return Image.fromarray(np.dstack([c.clip(0,255).astype(np.uint8)]*3+[e.astype(np.uint8)]),'RGBA')
def fit(size,at,ch,f,base,sw=0):      # a capital with its accent is pressed down until both stand in the cell
    e=size[1]//2; c=Image.new('L',(size[0],size[1]+e),0); ImageDraw.Draw(c).text((at[0],at[1]+e),ch,font=f,fill=255,stroke_width=sw); y=c.getbbox(); y=y[1] if y else e; o=c.crop((0,e,size[0],e+size[1]))
    if y<e+4: o.paste(0,(0,0,size[0],base)); o.paste(c.crop((0,y,size[0],e+base)).resize((size[0],base-4),Image.LANCZOS),(0,4))
    return o
def cap(f): b=f.getbbox('П' if f.path.endswith('ttf') else '永'); return b[1],b[3]
def make(name,chars,jp):
    base=[c for c in range(33,127)]; codes=[32,0xa0]+base+[ord(c) for c in chars]; btn=[79,83,84,88]; recs=[[],[],[]]; pics=[]
    P=2048 if jp else 1024; shared=None
    for k in range(3):
        h=HT[k]; L=((1024,1336,1780)[k] if jp else (320,320,448)[k]); S=P/L; im=Image.new('RGBA',(P,P),(255,255,255,0)) if not (jp and k) else None
        if jp and k:      # the same picture for all three, counted in other units
            for r in shared: recs[k].append([round(r[0]*L/1024),max(1,round(r[1]*L/1024)),round(r[2]*L/1024),h,r[4],round(r[5]*L/1024),round(r[6]*L/1024)])
            pics.append((L,None)); continue
        x=y=0; gap=2 if jp else 3
        def place(img,a,b,c,code):
            nonlocal x,y
            w=max(1,a+b+c)
            if x+w>L: x=0; y+=h+(0 if jp else 1)
            assert y+h<=L,(name,k,'full',len(recs[k]),len(codes))
            if img: im.alpha_composite(img,(round(x*S),round(y*S)))
            recs[k].append([a,b,c,h,code,x,y]); x+=w+(2 if jp else 1)
        if jp: f=ImageFont.truetype(CJK%'Bold',round(18.6*S)); px=S
        else:
            f=ImageFont.truetype(F+['play','marck-script','russo-one'][k]+'.ttf',10); H=(8,(5,175)) 
            ref=fs[k][(8,72)]; g=PG[k].crop(tuple(v*8 for v in (ref[5],ref[6],ref[5]+ref[0]+ref[1]+ref[2],ref[6]+h))); ys=np.where(np.asarray(g)[:,:,3].max(1)>128)[0]; top,bot=ys[0]/8,(ys[-1]+1)/8      # where a capital stands
            z=10
            while True:
                t=ImageFont.truetype(f.path,z); a,b=cap(t)
                if b-a>=(bot-top)*S*(1 if k!=1 else .92): break
                z+=1
            f=t; a0,b0=cap(f); more=[ImageFont.truetype(f.path[:-4]+q,z) for q in ('-latin.ttf','-latin-ext.ttf')]
        for i,code in enumerate(codes+[0xe000+q for q in btn]):
            if code==32: place(None,0,1 if jp else fs[k].get((8,32),[0,8,0])[1],0,code); continue
            if code==0xa0: place(None,0,7*h//23,0,code); continue
            if k==2 and 97<=code<123: recs[k].append(None); continue
            o=None
            if code>=0xe000: o=fs[0].get((12,code-0xe000)) if k==0 else None
            elif code<127: o=fs[k].get((8,code)) or (k==2 and fs[k].get((8,ord(chr(code).lower()))) or None)
            if code<127 and not o or code>=0xe000 and not o: place(None,0,h//4,0,code); continue
            if o:
                a,b,c=o[:3]; g=PG[k].crop((o[5]*8,o[6]*8,(o[5]+a+b+c)*8,(o[6]+h)*8)); g=g.convert('RGBa').resize((max(1,round((a+b+c)*S)),round(h*S)),Image.LANCZOS).convert('RGBA'); 
                if jp and False: pass
                
                if code>=0xe000: g=Image.new('RGBA',g.size,(0,0,0,0)); z=round(21*S); g.alpha_composite(icon(code-0xe000,z),(0,max(0,round(.6*S)))) if z<=g.size[0] else g.alpha_composite(icon(code-0xe000,g.size[0]),(0,max(0,round(.6*S))))
                place(g,a,b,c,code); continue
            ch=chr(code)
            if jp: adv=18 if code>0x2000 else 9; w=adv; c=Image.new('L',(round((w+1)*S),round(h*S)),0); ImageDraw.Draw(c).text((round((w+1)*S/2),round(h*S*.5)),ch,font=f,fill=255,anchor='mm' if False else 'mm'); place(outline(c,1,1),0,w,0,code)
            else:
                f=t if 0x400<=code<0x500 else more[code in EXT]
                if k==2 and ch!=ch.upper(): recs[k].append(None); continue
                sq=.8 if k==2 else 1; w=f.getlength(ch)*sq; pad=2 if k==0 else 1 if k==2 else 3; W=int(np.ceil(w/S))+(0 if k==1 else 1); c=Image.new('L',(round((W+pad)*S/sq),round(h*S)),0); c=fit(c.size,(round(pad/2*S/sq),round(bot*S-b0)),ch,f,round(bot*S),1 if k==0 and f in more else 0); c=c.resize((round((W+pad)*S),c.size[1]),Image.LANCZOS); place(outline(c,3,k==0),0,W,pad if k!=0 else 0,code) if k!=0 else place(outline(c.crop((0,0,round((W+2)*S),c.size[1])),1,1),-1,W+1,2,code)
        if k==2:
            for i,r in enumerate(recs[k]):
                if r is None: recs[k][i]=next(q for q in recs[k] if q and q[4]==ord(chr(codes[i]).upper()))
        if jp: shared=recs[0]
        pics.append((L,im)); im.save('/tmp/fnt_%s%d.png'%(name,k+1))
    n=len(codes); hd=struct.pack('>4sII',b'VFNT',n,len(btn)); body=b''
    for k in range(3):
        L,im=pics[k]; d=b''
        if im:
            w=P
            for lv in range(3): d+=dxt5(np.asarray(im.convert('RGBa').resize((w,w),Image.BOX).convert('RGBA') if lv else im)); w//=2
        hd+=struct.pack('>IIIII',HASH[k],P,3,L,len(d)); body+=d
    hd+=b''.join(struct.pack('>H',c) for c in codes+[0xe000+q for q in btn]); hd+=b'\0'*(-len(hd)%4)
    for k in range(3): assert len(recs[k])==n+len(btn); hd+=b''.join(struct.pack('>hHhHHHH',*r) for r in recs[k])
    hd+=b'\0'*(-len(hd)%4); open('%s/%s.fnt'%(out,name),'wb').write(hd+body); print(name,n,'letters',len(hd+body))
def chars(p): return ''.join(sorted({c for t in json.load(open(p)).values() for c in t if ord(c)>126 and ord(c)!=0xa0}))
EXT=set(map(ord,'ĄąĆćĘęŁłŃńŚśŹźŻż'))
ru=sorted(set('«»°АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдеёжзийклмнопрстуфхцчшщъыьэюя')); make('russian',ru,0); make('polish',sorted(set('ĄąĆćĘęŁłŃńÓóŚśŹźŻżéÉ„”°ñäúÑÄÚ')),0)
if len(sys.argv)>3: make('japanese',''.join(sorted(set(chars(sys.argv[3]))|set('地図情報ゲーム記録操作音声画面マルチ'))),1)
