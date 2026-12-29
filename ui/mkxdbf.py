import struct
png=open('ui/icon.png','rb').read(); name="Grand Theft Auto: Vice City Stories".encode()
s=struct.pack('>HH',0x8000,len(name))+name; xstr=struct.pack('>4sIIH',b'XSTR',1,2+len(s),1)+s; xstc=struct.pack('>4sIII',b'XSTC',1,4,1)
e=struct.pack('>HQII',1,0x58535443,0,len(xstc))+struct.pack('>HQII',2,0x8000,len(xstc),len(png))+struct.pack('>HQII',3,1,len(xstc)+len(png),len(xstr)); n=len(xstc)+len(png)+len(xstr)
d=struct.pack('>4sIIIII',b'XDBF',0x10000,3,3,1,1)+e+struct.pack('>II',n,0xFFFFFFFF-n)+xstc+png+xstr
open('x360/xdbf.c','w').write('// the title\'s name and icon, as the dashboard reads them (ui/mkxdbf.py)\n__attribute__((used, aligned(16))) const unsigned char g_xdbf[%d] = {%s};\n'%(len(d),','.join(map(str,d)))); print(len(d))
