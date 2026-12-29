"""Pictures of the game's menus redrawn for the Xbox 360 controller -> <out>/port.pak, and the controls page. ui/mkpics.py <RUNDATA in> <game folder>"""
import sys,struct,re,numpy as np
from PIL import Image,ImageDraw,ImageFont
B='/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf'; COL=dict(Y=(236,180,20),X=(30,110,220),A=(70,170,50),B=(210,40,40)); src,out=sys.argv[1:3]
LY=[4,18,32,46,60,74,88]; RY=[2,14,26,38,50,62,74,88]      # the labels' lines
S=8; W,H=200,100      # the controller is 200 by 100 on the PSP's screen
P=dict(LT=(47,5),RT=(153,5),LB=(52,14),RB=(148,14),BACK=(85,40),START=(115,40),LS=(56,40),RS=(121,64),UP=(79,57),LR=(72,64),DN=(79,71),Y=(144,30),B=(154,40),X=(134,40),A=(144,50))
def pad():
    im=Image.new('RGBA',(W*S,H*S),(0,0,0,0)); d=ImageDraw.Draw(im); s=lambda *a:[v*S for v in a]
    def rr(x0,y0,x1,y1,r,c,o=None,w=.7): d.rounded_rectangle(s(x0,y0,x1,y1),r*S,fill=c,outline=o,width=int(w*S))
    edge=(130,130,134,255); body=(74,74,78,255); dark=(40,40,43,255)
    for m in (1,-1):
        X=lambda x:100+m*(x-100)
        a,b=sorted((X(38),X(60))); rr(a,1,b,16,5,(105,105,110,255),edge); a,b=sorted((X(33),X(74))); rr(a,10,b,24,5,(150,150,155,255),edge)
    # the body: one outline by a smooth curve
    pts=[(100,20),(118,19),(136,16),(152,17),(166,23),(175,36),(183,56),(189,78),(187,92),(178,98),(166,92),(152,80),(140,76),(120,79),(100,80)]; pts=pts+[(200-x,y) for x,y in pts[-2:0:-1]]
    q=np.array(pts,float); n=len(q); c=[]
    for i in range(n):
        p0,p1,p2,p3=q[i-1],q[i],q[(i+1)%n],q[(i+2)%n]
        for t in np.linspace(0,1,24,endpoint=False): c.append(tuple((.5*(2*p1+(p2-p0)*t+(2*p0-5*p1+4*p2-p3)*t*t+(3*p1-p0-3*p2+p3)*t**3))*S))
    d.polygon(c,fill=body); d.line(c+c[:2],fill=edge,width=int(1.1*S),joint='curve')
    cir=lambda x,y,r,f,o=None,w=.6: d.ellipse(s(x-r,y-r,x+r,y+r),fill=f,outline=o,width=int(w*S))
    cir(100,38,8.5,(190,190,194,255),(225,225,228,255)); cir(100,38,6,(120,122,126,255)); 
    ft=ImageFont.truetype(B,int(5.4*S))
    def tx(x,y,t,c,f): b=d.textbbox((0,0),t,font=f); d.text((x*S-(b[0]+b[2])/2,y*S-(b[1]+b[3])/2),t,font=f,fill=c)
    for x,y in (P['LS'],P['RS']): cir(x,y,10,dark,edge); cir(x,y,7,(98,98,102,255),(150,150,154,255)); cir(x,y,4,(84,84,88,255))
    x,y=79,64; cir(x,y,11,(60,60,63,255),edge); rr(x-8.5,y-2.8,x+8.5,y+2.8,1.2,(150,150,154,255)); rr(x-2.8,y-8.5,x+2.8,y+8.5,1.2,(150,150,154,255))
    for k in 'YBXA': x,y=P[k]; cir(x,y,5.6,COL[k]+(255,),(20,20,20,255)); tx(x,y,k,(255,255,255,255),ft)
    f2=ImageFont.truetype(B,int(3.2*S))
    for k in ('BACK','START'): x,y=P[k]; rr(x-4,y-2.2,x+4,y+2.2,2.2,(170,170,175,255),(40,40,40,255),.4)
    f3=ImageFont.truetype(B,int(4.6*S)); [tx(P[k][0],P[k][1]+(-.4 if k[1]=='T' else -1.2),k,(25,25,25,255),f3) for k in ('LT','RT','LB','RB')]
    return im
def lines(side):      # on the 256 by 128 the lines have, the controller at 28,10
    im=Image.new('RGBA',(256*S,128*S),(0,0,0,0)); d=ImageDraw.Draw(im); w=(235,235,235,255); 
    ks=['LT','LB','BACK','LS','UP','LR','DN'] if side<0 else ['RT','RB','START','Y','B','A','X','RS']
    lane={'BACK':85,'UP':79,'LR':70,'DN':79,'START':115,'X':134,'RS':121,'LS':50}
    for k,y in zip(ks,LY if side<0 else RY):
        x0=(21 if side<0 else 235); y0=y+15.5; tx,ty=P[k][0]+28,P[k][1]+10; pts=[(x0,y0)]
        R={'LT':[(34,None),(34,15),(65,15)],'LB':[(39,None),(39,24),(62,24)],'BACK':[(41,None),(41,34),(113,34),(113,45)],'LS':[(44,None),(44,50),(72,50)],'UP':[(80,None),(80,60),(107,60),(107,64)],'LR':[(74,None),(74,74),(96,74)],'DN':[(107,None),(107,84)],
           'RT':[(217,None),(217,15),(191,15)],'RB':[(211,None),(211,24),(194,24)],'START':[(207,None),(207,31.5),(143,31.5),(143,45)],'Y':[(203,None),(203,40),(179,40)],'B':[(198,None),(198,50),(189,50)],'A':[(204,None),(204,60),(179,60)],'X':[(196,None),(196,69),(162,69),(162,58)],'RS':[(176,None),(176,74),(161,74)]}[k]
        pts+=[(a,y0 if b is None else b) for a,b in R]
        q=[(a*S,b*S) for a,b in pts]; d.line(q,fill=(0,0,0,200),width=int(2.2*S),joint='curve'); d.line(q,fill=w,width=int(1.0*S),joint='curve'); r=2.0*S; d.ellipse((q[0][0]-r,q[0][1]-r,q[0][0]+r,q[0][1]+r),fill=w)
        (ax,ay),(bx,by)=q[-2:]; n=max(1e-6,((bx-ax)**2+(by-ay)**2)**.5); ux,uy=(bx-ax)/n,(by-ay)/n; L=3.4*S; d.polygon([(bx+ux*S,by+uy*S),(bx-ux*L-uy*L*.5,by-uy*L+ux*L*.5),(bx-ux*L+uy*L*.5,by-uy*L-ux*L*.5)],fill=w)
    return im
def button(k,n=64):
    m=n*8; im=Image.new('RGBA',(m,m),(0,0,0,0)); d=ImageDraw.Draw(im); d.ellipse((m*.06,m*.06,m*.94,m*.94),fill=(10,10,10,255)); d.ellipse((m*.11,m*.11,m*.89,m*.89),fill=tuple(min(255,int(c*1.25)+20) for c in COL[k])+(255,)); f=ImageFont.truetype(B,int(m*.56)); b=d.textbbox((0,0),k,font=f); d.text(((m-b[0]-b[2])/2,(m-b[1]-b[3])/2),k,font=f,fill='white'); return im
bg=lambda im,w,h: im.resize((w,h),Image.LANCZOS)
PIC={0xb9340b83:bg(pad(),1024,512),0x7a9b08be:bg(lines(-1).crop((0,0,128*S,128*S)),512,512),0xdabe0fd4:bg(lines(1).crop((128*S,0,256*S,128*S)),512,512),0xab175186:bg(button('A'),64,64),0x186dc8da:bg(button('B'),64,64)}
from PIL import ImageFilter,ImageEnhance
L=Image.open('ui/logo2.png').convert('RGBA'); L.thumbnail((476,476),Image.LANCZOS); T=Image.new('RGBA',(512,512),(0,0,0,0)); T.paste(L,(18,18)); K=Image.new('L',(512,512),0); K.paste(L.split()[3],(22,26)); K=ImageEnhance.Brightness(K.filter(ImageFilter.GaussianBlur(9))).enhance(.7); Z=Image.new('RGBA',(512,512),(0,0,0,255)); Z.putalpha(K); PIC[0x10003]=Image.alpha_composite(Z,T)      # the game's name, with a soft shadow
if len(sys.argv)>3:
    t=Image.new('RGBA',(1024,512),(60,30,80,255)); t.alpha_composite(PIC[0xb9340b83].resize((800,400)),(112,40)); t.alpha_composite(PIC[0x7a9b08be]); t.alpha_composite(PIC[0xdabe0fd4],(512,0)); t.save(sys.argv[3])
from struct import pack
hd=pack('>4sI',b'PIX1',len(PIC)); at=8+16*len(PIC); body=b''
for h,im in PIC.items():
    a=np.asarray(im.resize((512,256),Image.LANCZOS) if im.width==1024 else im); v=a[:,:,[3,0,1,2]].tobytes(); hd+=pack('>IHHII',h,*((512,256) if im.width==1024 else im.size),at+len(body),0); body+=v
open(out+'/port.pak','wb').write(hd+body)
# the page itself
p=open(src+'/FRONTEND/CONTROLSPAGE.PSP','rb').read()
def cut(name):
    global p
    i=p.index(b'<\x87>'+name+b'</\x87>'); a=p.rindex(b'<\x85>',0,i); b=p.index(b'</\x85>',i)+len(b'</\x85>\r\n'); p=p[:a]+p[b:]
cut(b'Config_MI'); cut(b'Swap_Pads_MI'); p=p.replace(b'"Config_MI"',b'"Controller_Display_MI"')
p=p.replace(b'<\x89 X="250" Y="60" />',b'<\x89 X="250" Y="58" />').replace(b'<\x89 X="250" Y="75" />',b'<\x89 X="250" Y="76" />')
i=p.index(b'"ACTION_HIGHLIGHT_ELEMENT_BY_NAME" P1="Swap_Pads_MI"'); p=p.replace(b'P1="Swap_Pads_MI"',b'P1="Controller_Display_MI"')
assert p.count(b'S0="FEM_ON" S1="FEM_OFF"')==1; p=p.replace(b'S0="FEM_ON" S1="FEM_OFF"',b'S0="FEM_OFF" S1="FEM_ON"')
# up from the first goes to the last
k=p.index(b'Controller_Display_MI</'); u=p.index(b'TRIGGER_UP_PRESSED',k); v=p.index(b'P1="Controller_Display_MI"',u); p=p[:v]+b'P1="Invert_MI"'+p[v+len(b'P1="Controller_Display_MI"'):]
FL=['FEC_TAR','FEC_LFA','FEC_CAM','FEC_MOV','FEC_SMT','FEC_CWT','FEC_FRA']; FR=['FEC_ATT','FEC_CW','FEC_PAU','FEC_ENV','FEC_ATT','FEC_RUN','FEC_JUM','FEC_LOF']
CL=['FEC_BRA','FEC_ATT','FEC_CAM','FEC_VES','FEC_SMT','FEC_RSC','FEC_HOR']; CR=['FEC_ACC','FEC_LOF','FEC_PAU','FEC_EXV','FEC_ATT','FEC_HAB','FEC_ATT','FEC_LOF']
L=b''
for m in range(8):
    l,r=(FL,FR) if m<4 else (CL,CR)
    for k,y in zip(l,LY): L+=b'<\xa9 \xac="%d" x="-10" y="%d" \xad="%s" \xae="1" />\r\n'%(m,y,k.encode())
    for k,y in zip(r,RY): L+=b'<\xa9 \xac="%d" x="10" y="%d" \xad="%s" \xae="0" />\r\n'%(m,y,k.encode())
a=p.index(b'<\xa9 '); b=p.rindex(b'<\xa9 '); b=p.index(b'\r\n',b)+2; p=p[:a]+L+p[b:]; p=p.replace(b'fe_arrows_invehicle_layout2',b'fe_arrows_onfoot_layout1')
open(out+'/PSP_GAME/USRDIR/RUNDATA/FRONTEND/CONTROLSPAGE.PSP','wb').write(p); print(len(p))
