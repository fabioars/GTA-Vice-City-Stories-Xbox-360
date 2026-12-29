"""dis.py file base-offset start end: script disassembly"""
import json,struct,sys
j=json.load(open('/home/claude/vcs/mods/sbl/vcs/vcs.json'));C={int(k['id'],16):k for x in j['extensions'] for k in x['commands']}
V=json.load(open('/home/claude/vcs/mods/sbl/vcs/scm/psp/variables.json'))
def arg(d,i):
    t=d[i]; i+=1
    if t==0: return 'end',i
    if t==1: return '0',i
    if t==2: return '0.0',i
    if t==3: return '%g'%struct.unpack('<f',bytes([0,0,0,d[i]]))[0],i+1
    if t==4: return '%g'%struct.unpack('<f',bytes([0,0,d[i],d[i+1]]))[0],i+2
    if t==5: return '%g'%struct.unpack('<f',bytes([0,d[i],d[i+1],d[i+2]]))[0],i+3
    if t in(6,9):
        v=struct.unpack('<i',d[i:i+4])[0]; f=struct.unpack('<f',d[i:i+4])[0]; return (str(v) if t==6 else '%g'%f),i+4
    if t==7: return str(struct.unpack('<b',d[i:i+1])[0]),i+1
    if t==8: return str(struct.unpack('<h',d[i:i+2])[0]),i+2
    if t==10: e=d.index(0,i); return repr(d[i:e].decode('latin1')),e+1
    if t==11 or t==12: return 'T%d'%t,i
    if t<0x6d: return '@%d'%(t-13),i
    if t<0xcd: return '@%d[@%d,%d]'%(t-0x6d,d[i],d[i+1]),i+2
    if t<0xe6: n=(t-0xcd)<<8|d[i]; return '$%s'%V.get('g.%d'%n,n),i+1
    n=(t-0xe6)<<8|d[i]; return '$%s[@%d,%d]'%(V.get('g.%d'%n,n),d[i+1],d[i+2]),i+3
def dis(d,i,end,out=print,maxn=100000):
    n=0
    while i<end and n<maxn:
        s=i; o=d[i]|d[i+1]<<8; i+=2; neg=o&0x8000; k=C.get(o&0x7fff); n+=1
        if not k: out('%06x: ?? %04x'%(s,o)); return i
        if k['name']=='CALL':
            ni,no,lo=d[i],d[i+1],d[i+2]; i+=3; v,i=arg(d,i); a=[v]
            for _ in range(ni+no): v,i=arg(d,i); a.append(v)
            out('%06x: CALL %s (%d in %d out, frame %d)'%(s,' '.join(a),ni,no,lo)); continue
        a=[]; np=len(k.get('input',[]))+len(k.get('output',[])); np=max(np,k.get('num_params',0)) if not np else np; va=any(x.get('type')=='arguments' for x in k.get('input',[])) or k['name'].startswith('START_NEW')
        if va:
            try:
                while True:
                    v,i=arg(d,i)
                    if v=='end': break
                    a.append(v)
            except IndexError: return i
        else:
            for _ in range(np): v,i=arg(d,i); a.append(v)
        out('%06x: %s%s %s'%(s,'NOT ' if neg else '',k['name'],' '.join(a)))
    return i
if __name__=='__main__':
    d=open(sys.argv[1],'rb').read(); b=int(sys.argv[2],0); dis(d[b:],int(sys.argv[3],0),int(sys.argv[4],0),maxn=int(sys.argv[5]) if len(sys.argv)>5 else 200)
