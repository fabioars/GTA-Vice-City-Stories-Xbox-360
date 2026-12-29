import sys,numpy as np
from PIL import Image,ImageFilter
rd=lambda f:Image.fromarray(np.fromfile(f,'u1').reshape(256,512,4)[:,:,[2,1,0]])
man,case=rd(sys.argv[1]),rd(sys.argv[2])
b=case.crop((18,110,154,226)); a=np.asarray(b).astype(int); r,g,bl=a[:,:,0],a[:,:,1],a[:,:,2]
m=((r>175)&(bl>165)&(g>90)); M=Image.fromarray((m*255).astype('u1')); K=4
M=M.resize((b.width*K,b.height*K),Image.BICUBIC); D=M.filter(ImageFilter.MaxFilter(17)).filter(ImageFilter.GaussianBlur(1.5)); L=Image.new('RGBA',M.size,(0,0,0,0)); L.paste((8,4,10,255),(0,0),D); L.paste(b.resize(M.size,Image.LANCZOS).convert('RGBA'),(0,0),M.filter(ImageFilter.GaussianBlur(1)))
ic=man.crop((188,2,368,182)).resize((512,512),Image.LANCZOS).convert('RGBA'); w=350; h=w*L.height//L.width; ic.alpha_composite(L.resize((w,h),Image.LANCZOS),((512-w)//2,512-h+4))
L.save('ui/logo.png'); ic.resize((64,64),Image.LANCZOS).convert('RGB').save('ui/icon.png'); ic.save('/tmp/a.png')
