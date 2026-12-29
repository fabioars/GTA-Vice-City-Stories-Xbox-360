# mkfilm.py out.bxf in [w h fps bitrate]: a film in pieces of half a second, each of which can be decoded by itself (rt/film/fast.c)
import sys,subprocess,struct,os
out,src=sys.argv[1:3]; w,h,fps,q=(sys.argv[3:7]+['1280','720','60','3'][len(sys.argv)-3:])[:4]
def pmf_sound(p):
    d=open(p,'rb').read()[2048:]; i=0; pay=b''
    while i<len(d)-14:
        if d[i:i+3]!=b'\0\0\1': i+=1; continue
        s=d[i+3]
        if s==0xba: i+=14+(d[i+13]&7); continue
        if s==0xbb or s>=0xbd:
            L=d[i+4]<<8|d[i+5]
            if s==0xbd: pay+=d[i+9+d[i+8]:i+6+L][4:]
            i+=6+L
        else: i+=4
    if not pay: return None
    n=((pay[2]&3)<<8|pay[3])*8+8; f=b''.join(pay[k+8:k+8+n] for k in range(0,len(pay)-n-7,n+8)); g=bytes.fromhex('bfaa23e958cb7144a119fffa01e4ce62')
    fmt=struct.pack('<HHIIHHHHI',0xfffe,2,44100,n*44100//2048,n,0,34,2048,3)+g+bytes.fromhex('0100285c0000000000000000')[:12]
    b=b'WAVEfmt '+struct.pack('<I',len(fmt))+fmt+b'fact'+struct.pack('<II',8,0)+struct.pack('<I',0)[:4]+b'data'+struct.pack('<I',len(f))+f
    open('/tmp/snd.at3','wb').write(b'RIFF'+struct.pack('<I',len(b))+b); return '/tmp/snd.at3'
vid=src; snd=src
if src.upper().endswith('.PMF'):
    open('/tmp/v.mps','wb').write(open(src,'rb').read()[2048:]); vid='/tmp/v.mps'; snd=pmf_sound(src)
subprocess.check_call(['ffmpeg','-v','error','-y','-i',vid,'-an','-vf','scale=%s:%s:flags=lanczos'%(w,h),'-r',fps,'-c:v','mpeg1video','-g','12','-bf','0','-mbd','rd','-trellis','2','-cmp','satd','-subcmp','satd','-mbcmp','satd','-flags','+cgop','-sc_threshold','1000000000','-q:v',q,'-f','rawvideo','/tmp/v.m1v'])
pcm=b''
if snd and subprocess.call(['ffmpeg','-v','fatal','-y','-i',snd,'-vn','-ar','48000','-ac','2','-f','s16be','/tmp/a.pcm'])==0: pcm=open('/tmp/a.pcm','rb').read()
d=open('/tmp/v.m1v','rb').read(); at=[]; i=d.find(b'\0\0\1\xb3')
while i>=0: at.append(i); i=d.find(b'\0\0\1\xb3',i+4)
at.append(len(d)); segs=[d[a:b] for a,b in zip(at,at[1:])]; cnt=[s.count(b'\0\0\1\0') for s in segs]
r=eval(fps) if '/' in fps else float(fps)
head=b'BXF1'+struct.pack('>IIIIII',int(w),int(h),round(r*1000),sum(cnt),len(segs),len(pcm)); tab=b''; pos=28+len(segs)*12+len(pcm)
for s,c in zip(segs,cnt): tab+=struct.pack('>III',pos,len(s),c); pos+=len(s)
open(out,'wb').write(head+tab+pcm+b''.join(segs)); print(out,w,h,r,sum(cnt),'pictures',len(segs),'pieces',len(pcm)/192000,'s sound',pos>>10,'KB; the largest',max(map(len,segs))>>10)
