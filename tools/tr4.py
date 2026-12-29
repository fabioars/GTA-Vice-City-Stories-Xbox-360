"""tr4.py show N.. | put file | left : Russian, Japanese, Polish and Filipino, batch by batch (file: 'B n' lines, then i|ru|jp|pl|fil)"""
import sys,json,re
src=open('/home/claude/vcs/tr.py').read(); a=sys.argv; sys.argv=['x','left']; g={}; exec(src.split("if sys.argv[1]")[0],g); sys.argv=a
T=g['T']; TOK=g['TOK']; B=[list(b) for b in g['B']]; L=('ru','jp','pl','fil'); D={k:json.load(open(T+k+'.json')) for k in L}; pt=json.load(open(T+'pt.json'))
have={t for b in B for _,_,t in b}; c=9999
for nm,p,l in g['load']('/home/claude/vcs/port/orig/ENGLISH.GXT'):
    for k,t in l:
        if t in pt and t not in have and re.search('[A-Za-z]{2}',TOK.sub('',t)):
            if c>3300: B.append([]); c=0
            have.add(t); B[-1].append((nm.rstrip(b'\0').decode(),k.rstrip(b'\0').decode('latin1'),t)); c+=len(t)+4
if a[1]=='show':
    for q in a[2:]:
        last=''; print('B',q)
        for i,(n,k,t) in enumerate(B[int(q)]):
            if t not in pt: continue
            w=''.join(x[0] for x in L if t not in D[x])
            if not w: continue
            if n!=last: print('#',n); last=n
            print('%d%s|%s'%(i,'' if len(w)==4 else w,t.replace('\n','\\n')))
elif a[1]=='put':
    n=bad=0
    for x in open(a[2],encoding='utf8'):
        x=x.rstrip('\n')
        if not x.strip(): continue
        if x[:2]=='B ': b=B[int(x[2:])]; continue
        f=x.split('|')
        if len(f)==3: f=[f[0],'-','-']+f[1:]
        if len(f)!=5: print('FIELDS',x[:80]); bad+=1; continue
        t=b[int(re.match(r'\d+',f[0])[0])][2]
        for k,v in zip(L,f[1:]):
            if v in('-',''): continue
            if v=='=': v=t.replace('\n','\\n')
            v=v.replace('\\n','\n')
            W=lambda z:sorted(q for q in TOK.findall(z) if q!='~w~')
            if W(v)!=W(t): print('TOKENS',k,f[0],t[:60],'>>',v[:60]); bad+=1; continue
            D[k][t]=v; n+=1
    for k in L: json.dump(D[k],open(T+k+'.json','w'),ensure_ascii=False,indent=0)
    print('put',n,'bad',bad)
print(len(B),'batches; open:',[(i,sum(t in pt and t not in D[x] for _,_,t in b for x in L)) for i,b in enumerate(B) if any(t in pt and t not in D[x] for _,_,t in b for x in L)][:4],{x:sum(t in pt and t not in D[x] for b in B for _,_,t in b) for x in L})
