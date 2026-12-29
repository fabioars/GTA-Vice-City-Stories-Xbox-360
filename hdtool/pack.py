import re,struct,subprocess,os
R='/home/claude/vcs/hd/ULUS10160/'; keys={}; files={}
for l in open(R+'textures.ini',encoding='utf8',errors='replace'):
    m=re.match(r'\s*([0-9a-fA-F]{24})\s*=\s*(.*?)\s*$',l)
    if m and m[2]:
        p=m[2].replace('\\','/')
        if not os.path.exists(R+p): print('no',p); continue
        keys[(int(m[1][8:16],16),int(m[1][16:],16))]=files.setdefault(p,len(files))
for r,d,f in os.walk(R):
    for n in f:
        m=re.match(r'([0-9a-f]{24})\.ktx2$',n)
        if m:
            k=(int(m[1][8:16],16),int(m[1][16:],16)); p=os.path.relpath(os.path.join(r,n),R)
            if k not in keys: keys[k]=files.setdefault(p,len(files))
print(len(keys),len(files)); big=('Text','HUD','Misc','Particles')
open('list','w').write(''.join('%s\t%d\n'%(R+p,1024 if p.startswith(big) else 512) for p in files))
subprocess.check_call(['./conv','list','hd.dat','hd.idx']); T=[tuple(map(int,l.split())) for l in open('hd.idx')]
K=sorted(k+(i,) for k,i in keys.items())
open('hd.lst','wb').write(struct.pack('>4sII',b'VHD1',len(K),len(T))+b''.join(struct.pack('>III',*k) for k in K)+b''.join(struct.pack('>HHBBHII',w,h,f,n,0,at//2048,sz) for w,h,f,n,at,sz in T))
print('bad',sum(t[3]==0 for t in T),'alpha',sum(t[2] for t in T))
