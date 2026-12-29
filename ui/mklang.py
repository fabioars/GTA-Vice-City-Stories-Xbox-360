"""The languages the disc does not have, out of the English text and translations/<pt|ru|jp|fil|pl>.json: ui/mklang.py <RUNDATA in> <game folder>"""
import sys,os,json,re,unicodedata; sys.path.insert(0,'ui'); from gxt import *; import mktext
T=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','translations','')      # the words of the languages the disc does not have
src,game=sys.argv[1:3]; out=game+'/PSP_GAME/USRDIR/RUNDATA/'
W={'pt':('PORTUGU',dict(ls='analógico esquerdo',rs='analógico direito',u='cima',d='baixo',l='esquerda',r='direita',a='e',o='ou',dp='direcional',click='analógico direito (apertar)',lc='analógico esquerdo (apertar)')),
'ru':('RUSSIAN',dict(ls='левый стик',rs='правый стик',u='вверх',d='вниз',l='влево',r='вправо',a='и',o='или',dp='крестовина',click='правый стик (нажать)',lc='левый стик (нажать)')),
'jp':('JAPANES',dict(ls='左スティック',rs='右スティック',u='上',d='下',l='左',r='右',a='と',o='または',dp='十字キー',click='右スティック(押す)',lc='左スティック(押す)')),
'fil':('FILIPIN',dict(ls='left stick',rs='right stick',u='taas',d='baba',l='kaliwa',r='kanan',a='at',o='o',dp='D-pad',click='right stick (pindutin)',lc='left stick (pindutin)')),
'pl':('POLISH',dict(ls='lewa gałka',rs='prawa gałka',u='góra',d='dół',l='lewo',r='prawo',a='i',o='lub',dp='krzyżak',click='prawa gałka (wciśnij)',lc='lewa gałka (wciśnij)'))}
TOK=re.compile(r'(~[^~]*~)'); OPEN='「『（([<$'; SHUT='、。，．」』）)]>！？!?…ー・ぁぃぅぇぉっゃゅょァィゥェォッャュョ々〜%:;,.'
def cls(c):
    if ord(c)<0x2000 or 0xff00<=ord(c)<0xff5f: return 'a'
    if 0x3041<=ord(c)<=0x309f: return 'h'
    if 0x30a0<=ord(c)<=0x30ff: return 'k'
    return 'c' if ord(c)>=0x3400 else 'p'
def breaks(t):      # the game breaks lines at spaces only: thin ones go where a line may end, wide ones stand for those seen
    o=''; run=0; prev=''
    for part in TOK.split(t):
        if TOK.fullmatch(part): o+=part; continue
        for c in part:
            if c in ' \u3000': o+='\u00a0 '; run=0; prev=''; continue
            if prev and c not in SHUT and prev not in OPEN and (cls(prev)!='a' or cls(c)!='a') and ((prev in '、。！？' ) or (cls(prev)=='h' and cls(c) in 'kca') or (cls(prev) in 'kc' and cls(c)=='a' and run>3) or (cls(prev)=='a' and cls(c)!='a' and run>3) or (cls(prev)=='p') or run>=9): o+=' '; run=0
            o+=c; run+=1; prev=c
    return o
idx=[l for l in open(game+'/disc.idx') if not re.search(r'/(PORTUGU|RUSSIAN|JAPANES|FILIPIN|POLISH)\.GXT',l)]; at=530000; miss={}
for k,(name,w) in W.items():
    D=json.load(open(T+k+'.json')); BY=D.get('#',{}); R=load(src+'/ENGLISH.GXT'); K=mktext.keys(w); lost=set(); n=0
    for nm,pre,l in R:
        for e in l:
            key=e[0].rstrip(b'\0').decode('latin1'); s=e[1]
            if key[:1]=='C' and key[1:2] in '0123' and key[2:] in K: e[1]=K[key[2:]]; continue
            if key=='FEP_STA': e[1]=mktext.TABS[name]['FEB_STA']; continue
            if key in mktext.TABS[name]: e[1]=mktext.TABS[name][key]; continue
            if key in BY: t=BY[key]
            elif s in D: t=D[s]
            else:
                t=mktext.EN.get(key,s)
                if re.search('[a-z]{2}|[A-Z]{3}',TOK.sub('',s)): lost.add(s)
            n+=1; t=t.replace('\u2019',"'").replace('\u2026','...') if k!='jp' else t
            e[1]=breaks(t) if k=='jp' else t
    save(out+name+'.GXT',R); size=os.path.getsize(out+name+'.GXT'); idx.append('%d %d PSP_GAME/USRDIR/RUNDATA/%s.GXT\n'%(at,size,name)); at+=1000; print(name,size,'without words of its own:',len(lost)); miss[k]=sorted(lost)
idx=[re.sub(r'^(\d+) \d+ (.*\.GXT)$',lambda m:'%s %d %s'%(m[1],os.path.getsize(game+'/'+m[2]),m[2]),l) for l in idx]
open(game+'/disc.idx','w').writelines(idx); json.dump(miss,open(T+'missing.json','w'),ensure_ascii=False,indent=0)
