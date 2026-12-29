"""game/port.pak, the port's pictures that take the place of the game's, out to PNG files and back.
ui/pak.py out <port.pak> <folder>      one <hash>.png for each picture; the name is what the game's own picture holds (x360/gx.cpp)
ui/pak.py in <folder> <port.pak>       every <hash>.png or <hash>_<name>.png of the folder, at whatever size it now has"""
import sys,os,struct,numpy as np
from PIL import Image
def out(pak,to):
    d=open(pak,'rb').read(); assert d[:4]==b'PIX1'; os.makedirs(to,exist_ok=True)
    for i in range(struct.unpack('>I',d[4:8])[0]):
        h,w,hh,at,_=struct.unpack('>IHHII',d[8+i*16:24+i*16]); a=np.frombuffer(d,np.uint8,w*hh*4,at).reshape(hh,w,4); Image.fromarray(np.ascontiguousarray(a[:,:,[1,2,3,0]])).save('%s/%08x.png'%(to,h)); print('%08x %dx%d'%(h,w,hh))
def into(src,pak):
    fs=sorted(f for f in os.listdir(src) if f.endswith('.png') and len(f)>=12 and f[8] in '._' and all(c in '0123456789abcdef' for c in f[:8])); hd=struct.pack('>4sI',b'PIX1',len(fs)); at=8+16*len(fs); body=[]
    for f in fs: a=np.asarray(Image.open(os.path.join(src,f)).convert('RGBA')); hd+=struct.pack('>IHHII',int(f[:8],16),a.shape[1],a.shape[0],at,0); v=a[:,:,[3,0,1,2]].tobytes(); body.append(v); at+=len(v)
    open(pak,'wb').write(hd+b''.join(body)); print(len(fs),'pictures,',at,'bytes')
if __name__=='__main__': (out if sys.argv[1]=='out' else into)(*sys.argv[2:4])
