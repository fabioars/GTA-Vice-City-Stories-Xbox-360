from PIL import Image,ImageDraw,ImageFont
P='/home/claude/gta/shell/f/fontsource-oswald-5.3.1/package/files/oswald-%s-500-normal.woff'
F=ImageFont.truetype(P%'latin',34); E=ImageFont.truetype(P%'latin-ext',34); K=ImageFont.truetype(P%'cyrillic',34); JA=ImageFont.truetype('/usr/share/fonts/opentype/noto/NotoSansCJK-Medium.ttc',30,index=0)
src=''.join(open('rt/'+f,encoding='utf-8').read() for f in ('menu.cpp','intro.cpp','keys.cpp','words.inc','words2.inc','words3.inc','match_ui.inc','online_ui.inc'))
src+=open('ui/room_ja.txt',encoding='utf-8').read()+'“”„€™'
cs=[chr(c) for c in range(32,127)]+[chr(c) for c in range(0xA1,0x100)]+list('ĄąĆćĘęŁłŃńŚśŹźŻż')+['Ё','ё']+[chr(c) for c in range(0x410,0x450)]+sorted({c for c in src if ord(c)>0x2000})
W,H=2048,1024; im=Image.new('L',(W,H),0); d=ImageDraw.Draw(im); x=y=1; a,ds=F.getmetrics(); h=a+ds; G=[]
for c in cs:
    f=JA if ord(c)>0x2000 else K if ord(c)>=0x400 else E if ord(c)>=0x100 else F; w=int(f.getlength(c)+.99)
    if x+w+5>W: x=1;y+=h+1
    d.text((x+1,y+a),c,font=f,fill=255,anchor='ls'); G.append((ord(c),x,y,w+3,round(f.getlength(c)*16))); x+=w+4
print(len(G),y+h,h); assert y+h<=H
b=im.tobytes(); o=[(b[i]*15+127)//255<<4|(b[i+1]*15+127)//255 for i in range(0,len(b),2)]
open('x360/font.inc','w').write('enum { FW = %d, FH = %d, LINE = %d };\nstatic const struct { uint16_t c, x, y, w, adv; } k_g[] = {%s};\nstatic const uint8_t k_font[] = {%s};\n'%(W,H,h,','.join('{%d,%d,%d,%d,%d}'%g for g in G),','.join(map(str,o))))
