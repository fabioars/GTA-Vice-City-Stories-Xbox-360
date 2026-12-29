# coopgen.py: rt/coop.inc, the game's functions that have a player in mind (rt/coop.cpp says who)
import re
P={}
for l in open('gen/protos.h'):
    m=re.match(r'(\w+) f_([0-9a-f]{8})\((.*)\);',l)
    if m: P[m.group(2)]=(m.group(1),m.group(3))
W=[]; out='// ---- what thinks with a player in mind does so with the one that it belongs to, or that it is nearest to (made by coopgen.py)\n'
def wrap(a,body):
    global out
    t,ps=P[a]; ps=ps.replace('Ctx*c','Ctx *c'); names=','.join(re.split(r'[ *]',p.strip())[-1] for p in ps.split(','))
    if t=='void': body=re.sub(r'return \$O;','{ $O; return; }',body)
    out+='extern "C" %s f_%s(%s) { %s }\n'%(t,a,ps,body.replace('$O','o_%s(%s)'%(a,names))); W.append(a)
AS='if (!ON) return $O; Turn t(%s); return $O;'
for a in '48837b78 488a32e4 489d9200 489ee908 489fdbc4 4896984c 48a5b780 48b1a130 48980df4'.split(): wrap(a,AS%'car_of(r4)')
for a in '489e2748 48a3231c 48b21b4c'.split(): wrap(a,AS%'nearest(r4)')
for a in '48961854 48981470 489c72b8'.split(): wrap(a,'$O; if (!ON || g_turn) return; Turn t(1); $O;')
wrap('488eb674','if (ON && friends(r4, r5)) return 0; if (!hurt(r4, r5, r6, f12)) return 0; return $O;')
open('rt/coop.inc','w').write(out)
s=open('hooks.py').read(); s=re.sub(r'\nWRAPS \|= \{[^}]*\}      # coopgen.py\n','\n',s)
open('hooks.py','w').write(s.rstrip('\n')+'\nWRAPS |= {'+', '.join(hex(int(a,16)-0x48804000) for a in W)+'}      # coopgen.py\n')
