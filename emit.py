import re
def names(m): return [('r%d' % r if r < 32 else 'f%d' % (r - F) if r < 64 else 'v%d' % (r - VR) if r < 192 else ['hi', 'lo', 'fcc', 'vcc'][r - 192]) for r in range(196) if m >> r & 1]
# What each function takes, gives back and spoils, and the C for it.
ARGI = [4, 5, 6, 7, 8, 9, 10, 11]; ARGF = [F + i for i in range(12, 20)]
ARGS = sum(1 << r for r in ARGI + ARGF)
SAVED = sum(1 << r for r in [16, 17, 18, 19, 20, 21, 22, 23, 30]) | sum(1 << F + i for i in range(20, 32)); SPB = 1 << 29; CONSTR = 1 << 28 | 1 << 31 | 1 << 26
CALLER = sum(1 << r for r in [1, 2, 3] + list(range(4, 16)) + [24, 25]) | sum(1 << F + i for i in range(20)) | 1 << HI | 1 << LO | 1 << FCC
RETS = 1 << 2 | 1 << 3 | 1 << F
def stub(t): return IMP[t]
ALL = (1 << 196) - 1
t0 = time.time()
# flat steps of a block: ('u', use, def) | ('c', target or None, tail?)
for f in FN.values():
    f.steps = {}; f.weird = 0
    for l, (b, nx) in f.blocks.items():
        s = []
        def add(x, pc):
            u, d = x.use & ~CONSTR, x.df & ~CONSTR
            w = W[pc >> 2]; op = w >> 26
            s.append(['u', u, d, (w >> 16 & 31) if op == 43 and w >> 21 & 31 == 29 else F + (w >> 16 & 31) if op == 57 and w >> 21 & 31 == 29 else None])
        for pc, x, d in b:
            if x.k in ('b', 'jr', 'icall'): s.append(['u', x.use & ~CONSTR, 0, None])
            if x.k not in (0, 'b', 'j', 'jr', 'ret', 'call', 'icall', 'pfx', 'bad'): raise Exception(x.k)
            if x.k in (0, 'pfx', 'bad'): add(x, pc)
            if d is not None and not (x.k == 'b' and x.likely): add(d, pc + 4)
            elif d is not None: s.append(['u', d.use & ~CONSTR, 0, None])      # only when taken: may read, need not write
            if x.k == 'call': s.append(['c', x.t if text(x.t) else ('i', x.t), False])
            if x.k == 'icall': s.append(['c', None, False])
            if x.k == 'j' and pc in f.tails: s.append(['c', x.t if text(x.t) else ('i', x.t), True])
            if x.k == 'jr' and not nx: s.append(['c', None, True])
            if x.k == 'ret': s.append(['r'])
            if x.likely and d is not None: f.weird |= 0
        # a leap to a block that is another function's entry
        f.steps[l] = s
    f.pred = collections.defaultdict(list)
    for l, (b, nx) in f.blocks.items():
        for q in nx: f.pred[q].append(l)
# the saving of a register the caller still wants: no reading of it
nsave = 0
for f in FN.values():
    maybe = {f.e: 0}; todo = [f.e]
    while todo:
        l = todo.pop(); m = maybe[l]
        for s in f.steps[l]:
            if s[0] == 'u': m |= s[2]
        for q in f.blocks[l][1]:
            if q not in maybe or m & ~maybe[q]: maybe[q] = maybe.get(q, 0) | m; todo.append(q)
    f.saves = set(); f.savepc = set()
    for l, s in f.steps.items():
        if l not in maybe: continue
        m = maybe[l]
        for q in s:
            if q[0] != 'u': continue
            r = q[3]
            if r is not None and 1 << r & SAVED and not m >> r & 1: q[1] &= ~(1 << r); f.saves.add(r); q[3] = 'save'; nsave += 1
            m |= q[2]
    f.maybe = maybe
# what each spoils
for f in FN.values():
    d = 0
    for l, s in f.steps.items():
        for q in s:
            if q[0] == 'u': d |= q[2]
            elif q[0] == 'c' and (q[1] is None or isinstance(q[1], tuple)): d |= CALLER
    for r in f.saves: d &= ~(1 << r)
    d &= ~SPB; f.may = d; f.odd = d & SAVED
callers = collections.defaultdict(set)
for f in FN.values():
    for t in f.callees: callers[t].add(f.e)
todo = set(FN)
while todo:
    e = todo.pop(); f = FN[e]; d = f.may
    for t in f.callees: d |= FN[t].may
    if d != f.may: f.may = d; todo |= callers[e]
odd = [f for f in FN.values() if f.odd]; print('saves', nsave, 'spoil what is not theirs', len(odd), [hex(f.e) for f in odd[:12]])
# arguments that may be meant for a call through a pointer
for f in FN.values():
    av = {f.e: ARGS << 200}; todo = [f.e]; f.av = {}; f.sites = {}      # low: written here; high: still as it came in
    while todo:
        l = todo.pop(); m = av[l]; k = 0
        for s in f.steps[l]:
            if s[0] == 'u': m = (m & ~((s[2] & ARGS) << 200)) | s[2] & ARGS
            elif s[0] == 'c': f.sites[l, k] = m; m = 0
            k += 1
        for q in f.blocks[l][1]:
            if q not in av or m & ~av[q]: av[q] = av.get(q, 0) | m; todo.append(q)
keep = {e: (ARGS if e in TAKEN else 0) for e in FN}; ch = True
while ch:
    ch = False
    for f in FN.values():
        for (l, k), m in f.sites.items():
            t = f.steps[l][k][1]
            if t is None or isinstance(t, tuple): continue
            v = keep[t] | m & ARGS | m >> 200 & keep[f.e]
            if v != keep[t]: keep[t] = v; ch = True
for f in FN.values(): f.av = {p: m & ARGS | m >> 200 & keep[f.e] for p, m in f.sites.items()}
IMPARG = 0xff0      # a0-a3, t0-t3
HID = 1 << 24 | 1 << 25 | 15 << 12; OKL = ARGS | HID | ((1 << 128) - 1) << VR | 1 << VCC; OKR = RETS | ((1 << 128) - 1) << VR | 1 << VCC
for f in FN.values(): f.live = 0; f.want = RETS if f.e in TAKEN else 0; f.out = {l: 0 for l in f.blocks}
def flow(f):
    """live-in of the function with what is known now; sets what is wanted of the ones it calls"""
    ch = set(); IN = {}; order = sorted(f.blocks, reverse=True); todo = set(order); ret = f.want & f.may
    out = {l: 0 for l in order}
    while todo:
        l = max(todo); todo.discard(l); b, nx = f.blocks[l]; o = 0
        for q in nx: o |= IN.get(q, 0)
        out[l] = o; s = f.steps[l]
        for k in range(len(s) - 1, -1, -1):
            q = s[k]
            if q[0] == 'u': o = o & ~q[2] | q[1]
            elif q[0] == 'r': o = ret
            elif q[1] is None:
                if q[2]: o = ret
                o = o & ~CALLER | f.av.get((l, k), ARGS)
            elif isinstance(q[1], tuple):
                if q[2]: o = ret
                o = o & ~CALLER | IMPARG & f.av.get((l, k), IMPARG)
            else:
                t = FN[q[1]]
                if q[2]: o = ret
                w = o & t.may & OKR
                if w & ~t.want: t.want |= w; ch.add(t.e)
                o = o & ~t.may | t.live
        if IN.get(l) != o:
            IN[l] = o
            for q in f.pred[l]: todo.add(q)
    f.out = out; f.inn = IN
    v = IN.get(f.e, 0) & OKL
    return v, ch
todo = set(FN); n = 0
while todo:
    nxt = set()
    for e in sorted(todo, reverse=True):
        f = FN[e]; v, ch = flow(f); n += 1
        if v != f.live: f.live |= v; nxt |= callers[e]
        nxt |= ch
    todo = nxt
print('passes', n, '%.0fs' % (time.time() - t0))
STR = 0
hist = collections.Counter(); odds = []
for f in FN.values():
    a = f.live; f.pi = [r for r in ARGI if a >> r & 1]; f.pf = [r for r in ARGF if a >> r & 1]; f.px = a & ~ARGS
    hist[len(f.pi), len(f.pf)] += 1
    if f.px: odds.append((hex(f.e), names(f.px)[:8]))
    w = f.want & f.may; f.ret = 'u32' if w >> 2 & 1 else 'float' if w >> F & 1 else 'void'; f.rx = w & ~(1 << 2 if f.ret == 'u32' else 1 << F if f.ret == 'float' else 0)
print('shapes', hist.most_common(12)); print('other things taken', len(odds), odds[:30])
print('given back beyond the first', sum(1 for f in FN.values() if f.rx), collections.Counter(tuple(names(f.rx)) for f in FN.values() if f.rx).most_common(12))
for f in FN.values():      # of the vector unit's registers a function minds only those it touches itself; the others lie in the context as they were
    m = 0; dm = 0
    for s in f.steps.values():
        for q in s:
            if q[0] == 'u': m |= q[1] | q[2]; dm |= q[2]
    f.touch = m | OKL & ((1 << VR) - 1) | RETS; f.vdef = dm & ~((1 << VR) - 1); f.own = f.px & f.touch; f.back = f.rx & (f.touch if True else 0)
UV = 0
for e in TAKEN: UV |= FN[e].px
print('vector registers taken by ones called through pointers', bin(UV).count('1'))
SETJ, LONGJ = 0x351328, 0x35138c
# ---- the C
def cname(r): return 'r%d' % r if r < 32 else 'f%d' % (r - F) if r < 64 else 'v%d' % (r - VR) if r < 192 else ['hi', 'lo', 'fcc', 'vcc'][r - 192]
def cslot(r): return 'c->r[%d]' % r if r < 32 else 'c->f[%d]' % (r - F) if r < 64 else 'c->v[%d]' % (r - VR) if r < 192 else 'c->' + ['hi', 'lo', 'fcc', 'vcc'][r - 192]
def regs(m):
    while m: b = m & -m; yield b.bit_length() - 1; m ^= b
def fname(e): return 'f_%08x' % (e + BASE)
WRAPS = set()
from hooks import LINES
try: from hooks import WRAPS
except ImportError: pass
def proto(f, nm=True): return '%s %s(Ctx*c,u32 sp%s)' % (f.ret, fname(f.e) if nm else 'o_%08x' % (f.e + BASE), ''.join(',%s %s' % ('u32' if r < 32 else 'float', cname(r)) for r in f.pi + f.pf))
def put(m): return ''.join('%s=%s;' % (cslot(r), cname(r)) for r in regs(m))
def get(m): return ''.join('%s=%s;' % (cname(r), cslot(r)) for r in regs(m))
HOOKS = set()
try: from hooks import HOOKS
except ImportError: pass
usedimp = {}
def gen(f):
    o = []; body = []; used = f.live & (ARGS | f.touch)
    def call(t, l, k, after, tail):      # after: what is live once it is done
        nonlocal used
        if t is None or isinstance(t, tuple): pass
        if isinstance(t, tuple):
            if t[1] not in IMP: return '', 'BADOP(0,0);', ''
            lib, nid = IMP[t[1]]; usedimp[nid] = lib; s = put(0) + 'q_=h_%08x(c,r29,%s);' % (nid, ','.join('r%d' % r if f.av.get((l, k), 0) >> r & 1 else '0' for r in ARGI)); used |= f.av.get((l, k), 0) & IMPARG | 12
            return 'u64 q_;', s, 'r2=(u32)q_;r3=(u32)(q_>>32);'
        if t == SETJ: used |= 16 | 4; return '', 'r2=SETJMP(c,r4);', ''
        if t == LONGJ: used |= 48; return '', 'LONGJMP(c,r4,r5);', ''
        g_ = FN[t]; gp, gr = g_.px & f.touch, g_.rx & f.touch; used |= g_.live & (ARGS | f.touch) | g_.want & g_.may & (f.touch | RETS); a = ''.join(',' + cname(r) for r in g_.pi + g_.pf)
        lhs = {'u32': 'r2=', 'float': 'f0=', 'void': ''}[g_.ret]
        return '', put(gp) + '%s%s(c,r29%s);' % (lhs, fname(t), a), get(gr & after | (gr if tail else 0))
    order = sorted(f.blocks); first = f.e
    def leave(): 
        r = put(f.back)
        return r + {'u32': 'return r2;', 'float': 'return f0;', 'void': 'return;'}[f.ret]
    refs = collections.Counter()
    for l in order:
        for q in f.blocks[l][1]: refs[q] += 1
    seq = [f.e] + [l for l in order if l != f.e]
    for n_, l in enumerate(seq):
        b, nx = f.blocks[l]; nxt = seq[n_ + 1] if n_ + 1 < len(seq) else None
        if refs[l]: body.append('L%x:;' % l)
        s = f.steps[l]; k = 0; live = {}      # live after each step, for what a call gives back
        o_ = f.out[l]
        for i in range(len(s) - 1, -1, -1):
            q = s[i]; live[i] = o_
            if q[0] == 'u': o_ = o_ & ~q[2] | q[1]
            elif q[0] == 'r': o_ = f.want & f.may
            elif q[1] is None or isinstance(q[1], tuple): o_ = o_ & ~CALLER | f.av.get((l, i), 0)
            else: o_ = o_ & ~FN[q[1]].may | FN[q[1]].live
        def plain(x, st):
            nonlocal used
            if not x.c or st[3] == 'save': return
            if x.pc in LINES: x.c = (x.c + LINES[x.pc][1:]) if LINES[x.pc][0] == '+' else LINES[x.pc]
            used |= (x.use | x.df) & ~CONSTR
            body.append(x.c)
        def go(t):
            if t in f.blocks and t in nx: return 'goto L%x;' % t
            raise Exception('go')
        done = False
        for pc, x, d in b:
            if x.k in (0, 'pfx', 'bad'):
                plain(x, s[k]); k += 1; continue
            if x.k == 'b':
                used |= x.use & ~CONSTR; k += 1; dl = s[k]; k += 1; done = True
                clash = d.df & x.use or (d.df >> FCC & 1)
                if x.cond == '1': plain(d, dl); body.append(go(x.t) if x.t != nxt else ''); continue
                if x.cond == '0':
                    if not x.likely: plain(d, dl)
                    if pc + 8 != nxt: body.append(go(pc + 8))
                    continue
                if x.likely:
                    used |= (d.use | d.df) & ~CONSTR
                    body.append('if(%s){%s%s}' % (x.cond, d.c, go(x.t)))
                elif clash and d.c: body.append('{int b_=%s;' % x.cond); plain(d, dl); body.append('if(b_)%s}' % go(x.t))
                else: plain(d, dl); body.append('if(%s)%s' % (x.cond, go(x.t)))
                if pc + 8 != nxt: body.append(go(pc + 8))
                continue
            if x.k == 'ret': plain(d, s[k]); k += 2; body.append(leave()); done = True; continue
            if x.k == 'j':
                plain(d, s[k]); k += 1; done = True
                if pc in f.tails:
                    p, q, r = call(x.t if text(x.t) else ('i', x.t), l, k, 0, True); body.append('{' + p + q + r + leave() + '}'); k += 1
                else: body.append(go(x.t) if x.t != nxt else '')
                continue
            if x.k == 'jr' and nx:
                used |= x.use; r = 'r%d' % x.r
                if d.df & x.use: body.append('{u32 j_=%s;' % r); r = 'j_'; plain(d, s[k + 1]); body.append('')
                else: plain(d, s[k + 1])
                body.append('switch(%s){%sdefault:BADJUMP(%#xu,%s);}%s' % (r, ''.join('case %#xu:%s' % (t + BASE, go(t)) for t in nx), pc + BASE, r, '}' if r == 'j_' else '')); done = True; k += 2; continue
            if x.k == 'jr':      # on through a pointer
                used |= x.use | f.av.get((l, k + 2), 0); body.append('{u32 j_=r%d;' % x.r); plain(d, s[k + 1]); k += 2; av = f.av.get((l, k), 0)
                body.append(put(av & ~0xf0 | f.vdef & UV) + 'r2=GO(j_)(c,r29,%s);' % ','.join('r%d' % r if av >> r & 1 else '0' for r in (4, 5, 6, 7)) + get(f.want & f.may & (1 << 3 | 1 << F)) + leave() + '}'); used |= 1 << 2 | f.want & f.may; k += 1; done = True; continue
            if x.k == 'call':
                plain(d, s[k]); k += 1; p, q, r = call(x.t if text(x.t) else ('i', x.t), l, k, live[k], False); body.append('{' + p + q + r + '}' if p else q + r); k += 1; continue
            if x.k == 'icall':
                used |= x.use; k += 1; j = 'r%d' % x.r; tmp = bool(d.df & x.use)
                if tmp: body.append('{u32 j_=%s;' % j); j = 'j_'
                plain(d, s[k]); k += 1; av = f.av.get((l, k), 0); used |= av | 4; w = live[k] & (1 << 3 | 1 << F); used |= w
                body.append(put(av & ~0xf0 | f.vdef & UV) + 'r2=GO(%s)(c,r29,%s);' % (j, ','.join('r%d' % r if av >> r & 1 else '0' for r in (4, 5, 6, 7))) + get(w) + ('}' if tmp else '')); k += 1; continue
        if not done:
            if nx and nx[0] != nxt: body.append(go(nx[0]))
            elif not nx: body.append('BADOP(%#xu,0);' % (b[-1][0] + BASE if b else 0) + leave() if f.ret != 'void' else 'return;')
    if f.ret != 'void': used |= 1 << 2 if f.ret == 'u32' else 1 << F
    used |= f.back | SPB
    par = set(f.pi + f.pf); loc = [r for r in regs(used) if r not in par and r != 29 and r]
    # start values: what comes in through the context; zero for the rest that may be read unset
    head = proto(f, f.e not in WRAPS) + '{u32 r29=sp;'
    iu = [r for r in loc if r < 32 or r >= 192]; fl = [r for r in loc if 32 <= r < 192]; inn = f.inn.get(f.e, 0)
    ini = lambda r: cname(r) + ('=%s' % cslot(r) if f.own >> r & 1 else '=0' if inn >> r & 1 or 1 << r & SAVED else '=0')
    if iu: head += 'u32 ' + ','.join(map(ini, iu)) + ';'
    if fl: head += 'float ' + ','.join(map(ini, fl)) + ';'
    t_ = '\n'.join(x for x in body if x)
    if re.search(r'\br31\b', t_): head += 'u32 r31_=0;'; t_ = re.sub(r'\br31\b', 'r31_', t_)
    return head + '\n' + t_ + '\n}\n'
os.makedirs(OUT, exist_ok=True); import glob; [os.remove(q) for q in glob.glob(OUT + '/code_*.c')]; files = []; cur = []; size = 0; fs = [FN[e] for e in sorted(FN)]
def flush():
    global cur, size
    if not cur: return
    open('%s/code_%03d.c' % (OUT, len(files)), 'w').write('#include "code.h"\n' + ''.join(cur)); files.append(len(files)); cur = []; size = 0
for f in fs:
    if f.e in HOOKS: continue
    t = gen(f); cur.append(t); size += len(t)
    if size > 700000: flush()
flush()
with open(OUT + '/code.h', 'w') as h:
    h.write('#pragma once\n#include "guest.h"\n#include "protos.h"\n#include "patch.h"\n#define r28 %#xu\n#define r31 0u\n#define r26 c->r[26]\n' % GP)
with open(OUT + '/protos.h', 'w') as h:
    h.write('#pragma once\n#include "guest.h"\n#ifdef __cplusplus\nextern "C" {\n#endif\n')
    for f in fs: h.write(proto(f) + ';\n' + (proto(f, False) + ';\n' if f.e in WRAPS else ''))
    for n in sorted(usedimp): h.write('u64 h_%08x(Ctx*,u32,u32,u32,u32,u32,u32,u32,u32,u32);\n' % n)
    h.write('#ifdef __cplusplus\n}\n#endif\n')
with open(OUT + '/table.c', 'w') as h:      # the ones reached through pointers, all of one shape
    h.write('#include "code.h"\n'); tk = sorted(FN)
    for e in tk:
        f = FN[e]
        if e not in TAKEN: continue
        nr = {4: 'a', 5: 'b', 6: 'd', 7: 'e'}
        a = ''.join(',' + (nr[r] if r in nr else cslot(r)) for r in f.pi + f.pf); q = '%s(c,sp%s)' % (fname(e), a)
        s = {'u32': 'u32 q=%s;' % q, 'float': 'c->f[0]=%s;' % q, 'void': q + ';'}[f.ret]
        h.write('static u32 w_%08x(Ctx*c,u32 sp,u32 a,u32 b,u32 d,u32 e){%sreturn %s;}\n' % (e + BASE, s, 'q' if f.ret == 'u32' else '0'))
    h.write('const FnEntry g_functions[]={\n' + ''.join('{%#xu,w_%08x},\n' % (e + BASE, e + BASE) for e in tk if e in TAKEN) + '};\nconst u32 g_function_count=%d;\n' % sum(1 for e in tk if e in TAKEN))
open(OUT + '/image.bin', 'wb').write(struct.pack('<4I', 0x50534356, BASE, END, struct.unpack_from('<I', D, 24)[0] + BASE) + bytes(IMG))
with open(OUT + '/list.txt', 'w') as h:
    for f in fs: h.write('%08x %d %s\n' % (f.e + BASE, f.size, proto(f)))
json = {k: v for k, v in usedimp.items()}
open(OUT + '/imports.txt', 'w').write(''.join('%08x %s\n' % (n, l) for n, l in sorted(json.items(), key=lambda x: (x[1], x[0]))))
print('files', len(files), 'imports used', len(usedimp), '%.0fs' % (time.time() - t0))
if os.environ.get('CALLS'):
    lo, hi = [int(x, 16) for x in os.environ['CALLS'].split(',')]
    for f in fs:
        if lo <= f.e < hi: print('in %x size %d callers %s' % (f.e, f.size, [hex(c) for c in callers[f.e] if not lo <= c < hi]), proto(f)[:150])

print('r31 used as a variable at', len(RAU), 'places')
for f in fs:
    ps = {pc for b, nx in f.blocks.values() for pc, x, d in b} | {pc + 4 for b, nx in f.blocks.values() for pc, x, d in b if d}
    if not any(p in ps for p in RAU): continue
    o = {}
    for p, w in RAS:
        if p in ps: o.setdefault(w & 0xffff, []).append(('sw' if w >> 26 == 43 else 'lw', '%x' % (p + BASE)))
    if len(o) > 1: print('r31 also spilled in %x:' % (f.e + BASE), o)
