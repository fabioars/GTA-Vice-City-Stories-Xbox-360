# twin.py: the same program once more, 256 MB further on, so that two of them can run side by side (the split screen): gen2/ and rt2/
import os,re,subprocess,sys
os.makedirs('gen2',exist_ok=True); os.makedirs('rt2',exist_ok=True)
subprocess.run([sys.executable,'recomp.py','boot.elf','gen2'],env=dict(os.environ,VCS_BASE='0x58804000'),check=True,stdout=subprocess.DEVNULL)
S='rt kernel io util sas hooks sixty lamps keys pads letters story save adhoc coop shade route room online'.split()
def put(p,t):
    if not os.path.exists(p) or open(p).read()!=t: open(p,'w').write(t)
def sh(t):
    t=re.sub(r'\b0x4([4-9aA][0-9a-fA-F]{6})(?![0-9a-fA-F])',r'0x5\1',t); t=re.sub(r'\b([fow]_)48(?=[0-9a-f])',r'\g<1>58',t); t=re.sub(r'(?<![0-9a-zA-Z_])48([0-9a-f]{6})\b',r'58\1',t); return t.replace('../gen/','../gen2/')
for s in S: put('rt2/%s.cpp'%s,sh(open('rt/%s.cpp'%s).read()))
for h in os.listdir('rt'):
    if h.endswith(('.h','.inc')): put('rt2/'+h,sh(open('rt/'+h).read()))
for f in os.listdir('gen'):
    if f in('stubs.cpp','nids.h'): put('gen2/'+f,sh(open('gen/'+f).read()))
print('twin', len(os.listdir('gen2')))
