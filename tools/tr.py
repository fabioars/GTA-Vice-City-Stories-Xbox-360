"""tr.py show N | tr.py put file | tr.py left : the words to be put into Portuguese, Russian and Japanese, batch by batch"""
import sys,json,re; sys.path.insert(0,'/home/claude/vcs/port/ui'); from gxt import *
T='/home/claude/vcs/tr/'; L=('pt','ru','jp'); D={k:json.load(open(T+k+'.json')) for k in L}
if D['jp'] and not json.load(open(T+'state.json')).get('jpclean') if False else False: pass
SKIPT={'CRED01','DEVMEN','ATFG_VC'}; SKIPK=re.compile(r'(DBG|MP|GS_|SVR|LS_|C[0-3]|ANIM|NOWIFI|WTC_|VMENU|VV_|TEST|DUMMY|FEMP|DTB|SAVD|UCB)')
TOK=re.compile(r'~[^~]*~')
O=[]; seen=set()
for nm,p,l in load('/home/claude/vcs/port/orig/ENGLISH.GXT'):
    n=nm.rstrip(b'\0').decode()
    if n in SKIPT: continue
    for k,t in l:
        k=k.rstrip(b'\0').decode('latin1')
        if t in seen or SKIPK.match(k) or not re.search('[A-Za-z]{2}',TOK.sub('',t)): continue
        seen.add(t); O.append((n,k,t))
# the campaign first
O.sort(key=lambda e:e[0]=='MAIN')
B=[]; c=0
for e in O:
    if not B or c>3300: B.append([]); c=0
    B[-1].append(e); c+=len(e[2])+4
if sys.argv[1] in('show','pt'):
    W=L if sys.argv[1]=='show' else ('pt',)
    for q in sys.argv[2:]:
        b=B[int(q)]; last=''
        for i,(n,k,t) in enumerate(b):
            w=''.join(x[0] for x in W if t not in D[x])
            if not w: continue
            if n!=last: print('#',n); last=n
            print('%s%s|%s'%(i,'' if len(w)==len(W) else w,t.replace('\n','\\n')))
elif sys.argv[1]=='put':      # file: first line the batch; then i|pt|ru|jp, a dash for what is not wanted
    X=open(sys.argv[2],encoding='utf8').read().split('\n'); b=B[int(X[0])]; bad=0; n=0; got=set()
    for x in X[1:]:
        if not x.strip(): continue
        f=x.split('|'); 
        if len(f)==2: f+=['-','-']
        if len(f)!=4: print('FIELDS',x[:80]); bad+=1; continue
        t=b[int(re.match(r'\d+',f[0])[0])][2]; got.add(int(re.match(r'\d+',f[0])[0]))
        for k,v in zip(L,f[1:]):
            v=v.strip('\r')
            if v in('-',''): continue
            v=v.replace('\\n','\n')
            if sorted(TOK.findall(v))!=sorted(TOK.findall(t)): print('TOKENS',k,f[0],t[:70],'>>',v[:70]); bad+=1; continue
            D[k][t]=v; n+=1
    for k in L: json.dump(D[k],open(T+k+'.json','w'),ensure_ascii=False,indent=0)
    miss=[i for i,(a,k,t) in enumerate(b) if t not in D['pt']]; print('put',n,'bad',bad,'missing',miss[:30])
else:
    for x in L: print(x,sum(t not in D[x] for _,_,t in O),'of',len(O))
    print(len(B),'batches; open:',[i for i,b in enumerate(B) if any(t not in D[x] for _,_,t in b for x in L)])
