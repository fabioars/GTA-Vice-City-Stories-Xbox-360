#!/usr/bin/env python3
# Vice City Stories (ULUS10160): the PSP's program, a relocatable MIPS Allegrex module, turned into C once and for all.
import struct, sys, os, collections, hashlib, time
D = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]
BASE = int(os.environ.get('VCS_BASE', '0x48804000'), 16); GP_SEG = 1
shoff, = struct.unpack_from('<I', D, 32); shn, shstr = struct.unpack_from('<2H', D, 48)
SH = [struct.unpack_from('<10I', D, shoff + i * 40) for i in range(shn)]
sname = lambda o: D[SH[shstr][4] + o:D.index(b'\0', SH[shstr][4] + o)].decode()
SEC = {}
for s in SH: SEC.setdefault(sname(s[0]), s)
PH = [struct.unpack_from('<8I', D, 52 + i * 32) for i in range(2)]
SEGV = [p[2] for p in PH]; END = PH[1][2] + PH[1][5]
IMG = bytearray(PH[1][2] + PH[1][4])
for p in PH: IMG[p[2]:p[2] + p[4]] = D[p[1]:p[1] + p[4]]
r32 = lambda o: struct.unpack_from('<I', IMG, o)[0]
def w32(o, v): struct.pack_into('<I', IMG, o, v & 0xffffffff)
T = SEC['.text']; TEND = T[3] + T[5]; text = lambda o: 0 <= o < TEND
stub0 = TEND; stub1 = SEC['.lib.ent.top'][3]
# ---- relocations: the words are fixed up in place; what points into the code is noted
PTR = {}      # offset of a word -> offset it points at
LOT = {}      # instruction -> address it forms
for s in SH:
    if s[1] != 0x700000a0: continue
    pend = []
    for i in range(s[5] // 8):
        o, inf = struct.unpack_from('<2I', D, s[4] + i * 8); ty, a, b = inf & 255, SEGV[inf >> 8 & 255], SEGV[inf >> 16 & 255]
        # inf: type, segment of the place, segment of what it points at
        o += a; w = r32(o)
        if ty == 2: v = w + b; PTR[o] = v & 0xffffffff; w32(o, v + BASE)
        elif ty == 4: v = ((w & 0x3ffffff) << 2) + b; LOT[o] = v; w32(o, w & 0xfc000000 | ((v + BASE) >> 2 & 0x3ffffff))
        elif ty == 5: pend.append((o, w, b))
        elif ty == 6:
            lo = (w & 0xffff) - ((w & 0x8000) << 1); hi = None
            if pend: last = pend
            else: last = done
            h = last[-1]; v = ((h[1] & 0xffff) << 16) + lo + b
            for q in pend: 
                vv = ((q[1] & 0xffff) << 16) + lo + q[2] + BASE; w32(q[0], q[1] & 0xffff0000 | ((vv + 0x8000) >> 16 & 0xffff))
            if pend: done = pend; pend = []
            w32(o, w & 0xffff0000 | (v + BASE) & 0xffff); LOT[o] = v & 0xffffffff
        else: raise Exception(ty)
mi = SEC['.rodata.sceModuleInfo'][3]; GP = r32(mi + 32); print('gp %08x' % GP, 'end %08x' % (END + BASE), IMG[mi + 4:mi + 30])
from hooks import WORDS
for o_, w_ in WORDS.items(): w32(o_, w_)
W = struct.unpack_from('<%dI' % (stub1 // 4), IMG, 0)
# ---- imports
IMP = {}; st = SEC['.lib.stub']; a = st[3]
while a < st[3] + st[5]:
    nm_, ver, ln, nv, nf, nid, fn = struct.unpack_from('<IIBBHII', IMG, a); nid -= BASE; fn -= BASE; q = nm_ - BASE; lib = IMG[q:IMG.index(b'\0', q)].decode()
    for i in range(nf): IMP[fn + i * 8] = (lib, r32(nid + i * 4))
    a += ln * 4
# ---- decoding
F, VR, HI, LO, FCC, VCC = 32, 64, 192, 193, 194, 195
bit = lambda r: 1 << r if r else 0
def vec(r, n):      # the registers of a VFPU vector
    m, c, t = r >> 2 & 7, r & 3, r >> 5 & 1
    if n == 1: t = 0; row = r >> 5 & 3
    elif n == 3: row = r >> 6 & 1
    else: row = r >> 5 & 2
    return [m * 4 + ((row + i & 3) + c * 32 if t else c + (row + i & 3) * 32) for i in range(n)]
def mtx(r, n):      # [column][row]
    m, c, t = r >> 2 & 7, r & 3, r >> 5 & 1; row = r >> 6 & 1 if n == 3 else r >> 5 & 2
    return [[m * 4 + ((row + i & 3) + (c + j & 3) * 32 if t else (c + j & 3) + (row + i & 3) * 32) for i in range(n)] for j in range(n)]
VC = ['0.f', '3.4028234663852886e38f', '1.41421356f', '.70710678f', '1.12837917f', '.63661977f', '.31830989f', '.78539816f', '1.57079633f', '3.14159265f', '2.71828183f', '1.44269504f', '.43429448f', '.69314718f', '2.30258509f', '6.28318531f', '.52359878f', '.30103f', '3.32192809f', '.8660254f']
PC = ['0.f', '1.f', '2.f', '.5f', '3.f', '(1/3.f)', '.25f', '(1/6.f)']
def pfx(regs, p):
    o = []; used = 0
    for i in range(len(regs)):
        if p is None: o.append('v%d' % regs[i]); used |= 1 << VR + regs[i]; continue
        sw, ab, k, ng = p >> i * 2 & 3, p >> 8 + i & 1, p >> 12 + i & 1, p >> 16 + i & 1
        if k: e = PC[sw + ab * 4]
        else:
            if sw >= len(regs): e = '0.f'
            else: e = 'v%d' % regs[sw]; used |= 1 << VR + regs[sw]
            if ab: e = 'fabsf(%s)' % e
        o.append('-' + e if ng else e)
    return o, used
RAS = []; RAU = []
class I: __slots__ = ('use', 'df', 'c', 'pc', 'k', 't', 'r', 'cond', 'likely')      # what it reads, writes, the C; kind: 0 plain, 'b' branch, 'j', 'call', 'icall', 'jr', 'ret'
unk = collections.Counter()
def g(r): return 'r%d' % r if r else '0u'
def decode(pc, w, ps, pt):
    x = I(); x.k = 0; x.use = x.df = 0; x.c = ''; x.t = None; x.r = 0; x.cond = None; x.likely = False
    op, rs, rt, rd, sa, fn, im = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31, w & 63, w & 0xffff; si = im - ((im & 0x8000) << 1)
    def alu(d, e, *u):
        x.df = bit(d)
        for q in u: x.use |= bit(q)
        x.c = 'r%d=%s;' % (d, e) if d else ''
        return x
    ad = '%s%s' % (g(rs), '+%du' % si if si > 0 else '-%du' % -si if si else '') if rs else '%#xu' % (si & 0xffffffff)
    def br(cond, *u, likely=False):
        x.k = 'b'; x.cond = cond; x.t = pc + 4 + si * 4; x.likely = likely
        for q in u: x.use |= bit(q)
        return x
    if op == 0:
        A, B = g(rs), g(rt)
        if w == 0: return x
        if fn == 0: return alu(rd, '%s<<%d' % (B, sa), rt)
        if fn == 2: return alu(rd, 'ROR(%s,%d)' % (B, sa) if rs else '%s>>%d' % (B, sa), rt)
        if fn == 3: return alu(rd, '(u32)((s32)%s>>%d)' % (B, sa), rt)
        if fn == 4: return alu(rd, '%s<<(%s&31)' % (B, A), rs, rt)
        if fn == 6: return alu(rd, 'ROR(%s,%s&31)' % (B, A) if sa else '%s>>(%s&31)' % (B, A), rs, rt)
        if fn == 7: return alu(rd, '(u32)((s32)%s>>(%s&31))' % (B, A), rs, rt)
        if fn == 8: x.k = 'ret' if rs == 31 else 'jr'; x.r = rs; x.use = 0 if rs == 31 else bit(rs); return x
        if fn == 9: x.k = 'icall'; x.r = rs; x.use = bit(rs); return x
        if fn == 10: x.use = bit(rt) | bit(rs) | bit(rd); x.df = bit(rd); x.c = 'if(!%s)r%d=%s;' % (B, rd, A); return x
        if fn == 11: x.use = bit(rt) | bit(rs) | bit(rd); x.df = bit(rd); x.c = 'if(%s)r%d=%s;' % (B, rd, A); return x
        if fn == 13: x.c = 'BREAK(%#xu);' % (pc + BASE); return x
        if fn == 15: return x
        if fn == 16: return alu(rd, 'hi', *()) if not setattr(x, 'use', 1 << HI) else x
        if fn == 18: return alu(rd, 'lo', *()) if not setattr(x, 'use', 1 << LO) else x
        if fn in (17, 19): x.use = bit(rs); x.df = 1 << (HI if fn == 17 else LO); x.c = '%s=%s;' % ('hi' if fn == 17 else 'lo', A); return x
        if fn == 22: return alu(rd, 'CLZ(%s)' % A, rs)
        if fn == 23: return alu(rd, 'CLZ(~%s)' % A, rs)
        if fn in (24, 25, 26, 27):
            x.use = bit(rs) | bit(rt); x.df = 1 << HI | 1 << LO
            x.c = {24: '{s64 t_=(s64)(s32)%s*(s32)%s;lo=(u32)t_;hi=(u32)(t_>>32);}', 25: '{u64 t_=(u64)%s*%s;lo=(u32)t_;hi=(u32)(t_>>32);}', 26: 'DIV(%s,%s);', 27: 'DIVU(%s,%s);'}[fn] % (A, B); return x
        e = {32: '%s+%s', 33: '%s+%s', 34: '%s-%s', 35: '%s-%s', 36: '%s&%s', 37: '%s|%s', 38: '%s^%s', 39: '~(%s|%s)', 42: '(s32)%s<(s32)%s', 43: '%s<%s', 44: 'SMAX(%s,%s)', 45: 'SMIN(%s,%s)'}.get(fn)
        if e:
            if fn in (33, 37) and not rt: return alu(rd, A, rs)
            if fn in (33, 37) and not rs: return alu(rd, B, rt)
            return alu(rd, e % (A, B), rs, rt)
    elif op == 1 and rt in (0, 1, 2, 3): return br('(s32)%s%s0' % (g(rs), '>=' if rt & 1 else '<'), rs, likely=rt > 1)
    elif op in (2, 3): x.k = 'j' if op == 2 else 'call'; x.t = ((pc + BASE) & 0xf0000000 | (w & 0x3ffffff) << 2) - BASE; return x
    elif op in (4, 5, 20, 21):
        if rs == rt: return br('1' if op & 1 == 0 else '0', likely=op > 7)
        return br('%s%s%s' % (g(rs), '!=' if op & 1 else '==', g(rt)), rs, rt, likely=op > 7)
    elif op in (6, 7, 22, 23): return br('(s32)%s%s0' % (g(rs), '>' if op & 1 else '<='), rs, likely=op > 7)
    elif op in (8, 9):
        return alu(rt, ad, rs)
    elif op == 10: return alu(rt, '(s32)%s<%d' % (g(rs), si), rs)
    elif op == 11: return alu(rt, '%s<%#xu' % (g(rs), si & 0xffffffff), rs)
    elif op == 12: return alu(rt, '%s&%#xu' % (g(rs), im), rs)
    elif op == 13: return alu(rt, '%s|%#xu' % (g(rs), im) if rs else '%#xu' % im, rs)
    elif op == 14: return alu(rt, '%s^%#xu' % (g(rs), im), rs)
    elif op == 15: return alu(rt, '%#xu' % (im << 16))
    elif op == 31:
        if fn == 0: return alu(rt, '%s>>%d&%#xu' % (g(rs), sa, (2 << rd) - 1), rs)
        if fn == 4: m = (2 << rd - sa) - 1; return alu(rt, '(%s&%#xu)|(%s&%#xu)<<%d' % (g(rt), ~(m << sa) & 0xffffffff, g(rs), m, sa), rs, rt)
        if fn == 32 and sa == 16: return alu(rd, '(u32)(s32)(s8)%s' % g(rt), rt)
        if fn == 32 and sa == 24: return alu(rd, '(u32)(s32)(s16)%s' % g(rt), rt)
        if fn == 32 and sa == 20: return alu(rd, 'BITREV(%s)' % g(rt), rt)
    elif op in (32, 33, 35, 36, 37): return alu(rt, {32: '(u32)(s32)(s8)L8(%s)', 33: '(u32)(s32)(s16)L16(%s)', 35: 'L32(%s)', 36: 'L8(%s)', 37: 'L16(%s)'}[op] % ad, rs)
    elif op in (34, 38):
        for q, first in ((pc + 4, 1), (pc - 4, 0)):      # the two halves of a word that may lie anywhere
            v = W[q >> 2] if 0 <= q < TEND else 0; sv = (v & 0xffff) - ((v & 0x8000) << 1)
            if v >> 26 == 72 - op and v >> 16 & 1023 == w >> 16 & 1023 and sv - si == (3 if op == 38 else -3):
                if rs == rt: break
                if first: return alu(rt, 'L32U(%s%+d)' % (g(rs), min(si, sv)), rs)
                x.use = bit(rt); return x
        return alu(rt, '%s(%s,%s)' % ('LWL' if op == 34 else 'LWR', ad, g(rt)), rs, rt)
    elif op in (42, 46) and any(0 <= q < TEND and W[q >> 2] >> 26 == 88 - op and W[q >> 2] >> 16 & 1023 == w >> 16 & 1023 and ((W[q >> 2] & 0xffff) ^ 0x8000) - 0x8000 - si == (3 if op == 46 else -3) for q in (pc + 4, pc - 4)):
        v = W[pc + 4 >> 2]; first = v >> 26 == 88 - op and v >> 16 & 1023 == w >> 16 & 1023 and ((v & 0xffff) ^ 0x8000) - 0x8000 - si == (3 if op == 46 else -3); x.use = bit(rs) | bit(rt)
        if first: x.c = 'S32U(%s%+d,%s);' % (g(rs), min(si, si + (3 if op == 46 else -3)), g(rt))
        return x
    elif op in (40, 41, 43, 42, 46): x.use = bit(rs) | bit(rt); x.c = '%s(%s,%s);' % ({40: 'S8', 41: 'S16', 43: 'S32', 42: 'SWL', 46: 'SWR'}[op], ad, g(rt)); return x
    elif op == 47: return x
    elif op == 49: x.use = bit(rs); x.df = 1 << F + rt; x.c = 'f%d=LF(%s);' % (rt, ad); return x
    elif op == 57: x.use = bit(rs) | 1 << F + rt; x.c = 'SF(%s,f%d);' % (ad, rt); return x
    elif op == 17:
        fs, ft, fd = rd, rt, sa
        if rs == 0: x.use = 1 << F + fs; x.df = bit(rt); x.c = 'r%d=F2U(f%d);' % (rt, fs) if rt else ''; return x
        if rs == 4: x.use = bit(rt); x.df = 1 << F + fs; x.c = 'f%d=%s;' % (fs, 'U2F(r%d)' % rt if rt else '0.f'); return x
        if rs == 2: return alu(rt, '0u')
        if rs == 6: return x
        if rs == 8: br('%sfcc' % ('' if rt & 1 else '!'), likely=rt > 1); x.use = 1 << FCC; return x
        if rs == 20 and fn == 32: x.use = 1 << F + fs; x.df = 1 << F + fd; x.c = 'f%d=(float)(s32)F2U(f%d);' % (fd, fs); return x
        if rs == 16:
            if fn >= 48: x.use = 1 << F + fs | 1 << F + ft; x.df = 1 << FCC; q = {0: '0', 1: 'isnan(f%d)||isnan(f%d)', 2: 'f%d==f%d', 4: 'f%d<f%d', 6: 'f%d<=f%d', 10: 'f%d==f%d', 12: 'f%d<f%d', 14: 'f%d<=f%d'}[fn & 15]; x.c = 'fcc=%s;' % (q % (fs, ft) if '%' in q else q); return x
            x.df = 1 << F + fd; x.use = 1 << F + fs
            if fn < 4: x.use |= 1 << F + ft; x.c = 'f%d=f%d%sf%d;' % (fd, fs, '+-*/'[fn], ft); return x
            e = {4: 'sqrtf(f%d)', 5: 'fabsf(f%d)', 6: 'f%d', 7: '-f%d', 12: 'U2F(F2R(f%d))', 13: 'U2F(F2Z(f%d))', 14: 'U2F(F2C(f%d))', 15: 'U2F(F2L(f%d))', 36: 'U2F(F2R(f%d))'}.get(fn)
            if e: x.c = 'f%d=%s;' % (fd, e % fs); return x
    elif op in (50, 58):
        r = vec(w >> 16 & 31 | (w & 3) << 5, 1)[0]; si &= ~3; ad = '%s%+d' % (g(rs), si) if si else g(rs); x.use = bit(rs)
        if op == 50: x.df = 1 << VR + r; x.c = 'v%d=LF(%s);' % (r, ad)
        else: x.use |= 1 << VR + r; x.c = 'SF(%s,v%d);' % (ad, r)
        return x
    elif op in (54, 62):
        q = vec(w >> 16 & 31 | (w & 1) << 5, 4); si &= ~3; x.use = bit(rs)
        x.c = '{u32 a_=%s%+d;' % (g(rs), si) + ''.join(('v%d=LFA(a_+%d);' if op == 54 else 'SFA(a_+%d,v%d);') % ((q[i], i * 4) if op == 54 else (i * 4, q[i])) for i in range(4)) + '}'
        for r in q:
            if op == 54: x.df |= 1 << VR + r
            else: x.use |= 1 << VR + r
        return x
    elif op == 18:
        im8 = w & 255
        if rs in (3, 7):
            if im8 < 128:
                r = vec(im8, 1)[0]
                if rs == 3: x.use = 1 << VR + r; x.df = bit(rt); x.c = 'r%d=F2U(v%d);' % (rt, r) if rt else ''
                else: x.use = bit(rt); x.df = 1 << VR + r; x.c = 'v%d=%s;' % (r, 'U2F(r%d)' % rt if rt else '0.f')
                return x
            if im8 == 131:
                if rs == 3: x.use = 1 << VCC; x.df = bit(rt); x.c = 'r%d=vcc;' % rt
                else: x.use = bit(rt); x.df = 1 << VCC; x.c = 'vcc=%s;' % g(rt)
                return x
        if rs == 8: br('%s(vcc>>%d&1)' % ('' if rt & 1 else '!', rt >> 2), likely=bool(rt & 2)); x.use = 1 << VCC; return x
    elif op in (24, 25, 27, 52, 55, 60, 63): return vfpu(pc, w, ps, pt, x)
    unk[(op, rs if op in (16, 17, 18) else fn if op in (0, 28, 31) else rt if op == 1 else 0, fn if op == 17 else 0)] += 1; x.c = 'BADOP(%#xu,%#xu);' % (pc + BASE, w); x.k = 'bad'; return x
def vfpu(pc, w, ps, pt, x):
    op, sub = w >> 26, w >> 23 & 7; n = (w >> 7 & 1) + (w >> 15 & 1) * 2 + 1; vd, vs, vt = w & 127, w >> 8 & 127, w >> 16 & 127
    def S(r, k):
        e, u = pfx(vec(r, k), ps); x.use |= u; return e
    def TT(r, k):
        e, u = pfx(vec(r, k), pt); x.use |= u; return e
    def out(r, k, es):
        q = vec(r, k)
        for i in q: x.df |= 1 << VR + i
        if k == 1: x.c = 'v%d=%s;' % (q[0], es[0])
        else: x.c = '{float ' + ','.join('t%d_=%s' % (i, es[i]) for i in range(k)) + ';' + ''.join('v%d=t%d_;' % (q[i], i) for i in range(k)) + '}'
        return x
    def M(r, k):
        q = mtx(r, k)
        for c in q:
            for i in c: x.use |= 1 << VR + i
        return q
    def outm(r, k, es):
        q = mtx(r, k); x.c = '{float ' + ','.join('t%d%d_=%s' % (a, b, es[a][b]) for a in range(k) for b in range(k)) + ';'
        for a in range(k):
            for b in range(k): x.df |= 1 << VR + q[a][b]; x.c += 'v%d=t%d%d_;' % (q[a][b], a, b)
        x.c += '}'; return x
    if op == 63: return x
    if op == 55:
        k = w >> 24 & 3
        if k == 3:
            im = w & 0xffff; r = vec(vt, 1)[0]; x.df = 1 << VR + r
            if sub & 1:
                s, e, m = im >> 15, im >> 10 & 31, im & 1023; f = (m / 1024 / 16384 if e == 0 else (1 + m / 1024) * 2.0 ** (e - 15)) * (-1 if s else 1); u, = struct.unpack('<I', struct.pack('<f', f)) if e != 31 else (s << 31 | 0x7f800000 | m,)
                x.c = 'v%d=U2F(%#xu);' % (r, u); return x
            x.c = 'v%d=%d.f;' % (r, im - ((im & 0x8000) << 1)); return x
        x.k = 'pfx'; x.r = k; x.t = w & 0xffffff; return x
    if op == 24:
        a, b = S(vs, n), TT(vt, n)
        if sub in (0, 1, 7): return out(vd, n, ['%s%s%s' % (a[i], {0: '+', 1: '-', 7: '/'}[sub], b[i] if b[i][0] != '-' else '(' + b[i] + ')') for i in range(n)])
    if op == 25:
        if sub == 0: a, b = S(vs, n), TT(vt, n); return out(vd, n, ['%s*%s' % (a[i], b[i]) for i in range(n)])
        if sub in (1, 4):
            a, b = S(vs, n), TT(vt, n)
            if sub == 4: a[-1] = '1.f'; x.use = 0; S(vs, n - 1) if ps is None else S(vs, n); TT(vt, n)
            return out(vd, 1, ['+'.join('%s*%s' % (a[i], b[i]) for i in range(n))])
        if sub == 2: a, b = S(vs, n), TT(vt, 1); return out(vd, n, ['%s*%s' % (a[i], b[0]) for i in range(n)])
    if op == 27:
        a = S(vs, n)
        if sub == 0:
            cd = w & 15; b = TT(vt, n) if cd in (1, 2, 3, 5, 6, 7) else None
            E = {0: '0', 1: '{0}=={1}', 2: '{0}<{1}', 3: '{0}<={1}', 4: '1', 5: '{0}!={1}', 6: '{0}>={1}', 7: '{0}>{1}', 8: '{0}==0', 9: 'isnan({0})', 10: 'isinf({0})', 11: '!isfinite({0})', 12: '{0}!=0', 13: '!isnan({0})', 14: '!isinf({0})', 15: 'isfinite({0})'}[cd]
            m = (1 << n) - 1; x.use |= 1 << VCC; x.df = 1 << VCC; x.c = '{u32 q_=%s;vcc=(vcc&%#xu)|q_|(q_!=0)<<4|(u32)(q_==%#xu)<<5;}' % ('|'.join('(u32)(%s)<<%d' % (E.format(a[i], b[i] if b else ''), i) for i in range(n)), ~(m | 48) & 0xffffffff, m); return x
        b = TT(vt, n)
        if sub in (2, 3): return out(vd, n, ['%s(%s,%s)' % ('VMIN' if sub == 2 else 'VMAX', a[i], b[i]) for i in range(n)])
        if sub in (6, 7): return out(vd, n, ['%s%s%s?1.f:0.f' % (a[i], '>=' if sub == 6 else '<', b[i]) for i in range(n)])
    if op == 52:
        k, q = w >> 21 & 31, w >> 16 & 31
        if k == 0:
            if q == 3: return out(vd, n, ['1.f' if (vd & (1 if n == 2 else 3)) == i else '0.f' for i in range(n)])
            if q in (6, 7): return out(vd, n, ['0.f' if q == 6 else '1.f'] * n)
            e = {0: '%s', 1: 'fabsf(%s)', 2: '-(%s)', 4: 'VSAT0(%s)', 5: 'VSAT1(%s)', 16: '1.f/(%s)', 17: '1.f/sqrtf(%s)', 18: 'vsin(%s)', 19: 'vcos(%s)', 20: 'vexp2(%s)', 21: 'vlog2(%s)', 22: 'sqrtf(%s)', 23: 'vasin(%s)', 24: '-1.f/(%s)', 26: '-vsin(%s)', 28: 'vexp2(-(%s))'}.get(q)
            if e: a = S(vs, n); return out(vd, n, [e % i for i in a])
        if k == 1:
            a = S(vs, n)
            if q == 18: return out(vd, 1 if n < 3 else 2, ['U2F(F2H2(%s,%s))' % (a[i * 2], a[i * 2 + 1]) for i in range(1 if n < 3 else 2)])
            if q == 19: return out(vd, 2 * n, ['H2F(F2U(%s)%s)' % (a[i >> 1], '>>16' if i & 1 else '&0xffffu') for i in range(2 * n)])
            if q == 27: return out(vd, 2 * n, ['U2F(F2U(%s)%s)' % (a[i >> 1], '&0xffff0000u' if i & 1 else '<<16') for i in range(2 * n)])
        if k == 2:
            a = S(vs, n)
            if q == 4: return out(vd, n, ['1.f-(%s)' % i for i in a])
            if q == 7: return out(vd, 1, ['(%s)*%s' % ('+'.join(a), {2: '.5f', 3: '(1/3.f)', 4: '.25f'}[n])])
            if q == 6: return out(vd, 1, ['+'.join(a)])
        if k == 3: return out(vd, n, [VC[q]] * n)
        if 16 <= k <= 20:
            a = S(vs, n)
            if k == 20: return out(vd, n, ['(float)(s32)F2U(%s)%s' % (i, '*%.12ef' % (2.0 ** -q) if q else '') for i in a])
            return out(vd, n, ['U2F(F2%s(%s%s))' % ({16: 'R', 17: 'Z', 18: 'C', 19: 'L'}[k], i, '*%.1ff' % 2.0 ** q if q else '') for i in a])
        if k == 21:
            tf, im = w >> 19 & 1, w >> 16 & 7; a = S(vs, n); q = vec(vd, n); x.use |= 1 << VCC
            for r in q: x.use |= 1 << VR + r; x.df |= 1 << VR + r
            x.c = '{float ' + ','.join('t%d_=%s' % (i, a[i]) for i in range(n)) + ';' + (''.join('if(%s(vcc>>%d&1))v%d=t%d_;' % ('!' if tf else '', i, q[i], i) for i in range(n)) if im == 6 else 'if(%s(vcc>>%d&1)){' % ('!' if tf else '', im) + ''.join('v%d=t%d_;' % (q[i], i) for i in range(n)) + '}') + '}'; return x
    if op == 60:
        if sub == 0:
            s, t = M(vs, n), M(vt, n); return outm(vd, n, [['+'.join('v%d*v%d' % (s[b][c], t[a][c]) for c in range(n)) for b in range(n)] for a in range(n)])
        if sub in (1, 2, 3):
            m = sub + 1; s = M(vs, m); t, u = pfx(vec(vt, m), None)
            if n == sub: t[-1] = '1.f'; u &= ~(1 << VR + vec(vt, m)[-1])
            x.use |= u; return out(vd, m, ['+'.join('v%d*%s' % (s[i][k], t[k]) if t[k] != '1.f' else 'v%d' % s[i][k] for k in range(m)) for i in range(m)])
        if sub == 4:
            s = M(vs, n); r = vec(vt, 1)[0]; x.use |= 1 << VR + r; return outm(vd, n, [['v%d*v%d' % (s[a][b], r) for b in range(n)] for a in range(n)])
        if sub == 5:
            a, b = S(vs, n), TT(vt, n)
            if n == 3: return out(vd, 3, ['%s*%s-%s*%s' % (a[1], b[2], a[2], b[1]), '%s*%s-%s*%s' % (a[2], b[0], a[0], b[2]), '%s*%s-%s*%s' % (a[0], b[1], a[1], b[0])])
            if n == 4:
                p = lambda i, j: '%s*%s' % (a[i], b[j]); return out(vd, 4, ['%s+%s-%s+%s' % (p(0, 3), p(1, 2), p(2, 1), p(3, 0)), '-%s+%s+%s+%s' % (p(0, 2), p(1, 3), p(2, 0), p(3, 1)), '%s-%s+%s+%s' % (p(0, 1), p(1, 0), p(2, 3), p(3, 2)), '-%s-%s-%s+%s' % (p(0, 0), p(1, 1), p(2, 2), p(3, 3))])
        if sub == 7:
            if w >> 21 & 3 == 1:
                im = w >> 16 & 31; r = vec(vs, 1)[0]; x.use = 1 << VR + r; q = vec(vd, n); sl, cl = im >> 2 & 3, im & 3; sn = '-s_' if im & 16 else 's_'; e = [sn if sl == cl else '0.f'] * n
                if sl < n: e[sl] = sn
                if cl < n: e[cl] = 'c_'
                x.c = '{float s_=vsin(v%d),c_=vcos(v%d);(void)s_;(void)c_;' % (r, r) + ''.join('v%d=%s;' % (q[i], e[i]) for i in range(n)) + '}'
                for i in q: x.df |= 1 << VR + i
                return x
            k = w >> 16 & 15
            if k == 0: s = M(vs, n); return outm(vd, n, [['v%d' % s[a][b] for b in range(n)] for a in range(n)])
            if k in (3, 6, 7): return outm(vd, n, [['1.f' if k == 7 or (k == 3 and a == b) else '0.f' for b in range(n)] for a in range(n)])
    unk[('vfpu', op, sub, w >> 21 & 31, w >> 16 & 31, n)] += 1; x.c = 'BADOP(%#xu,%#xu);' % (pc + BASE, w); x.k = 'bad'; return x
INS = {}
def ins(pc):
    x = INS.get(pc)
    if x is None:
        w = W[pc >> 2]; ps = pt = None
        if w >> 26 in (24, 25, 27, 52, 60):      # what the two words before say of its operands
            for b in (4, 8):
                if pc < b: break
                q = W[pc - b >> 2]
                if q >> 26 != 55 or q >> 24 & 3 == 3: break
                if q >> 24 & 3 == 0 and ps is None: ps = q & 0xffffff
                if q >> 24 & 3 == 1 and pt is None: pt = q & 0xffffff
                if q >> 24 & 3 == 2: unk['dprefix'] += 1
        x = INS[pc] = decode(pc, w, ps, pt); x.pc = pc
        if x.k == 0 and w >> 26 in (35, 43) and w >> 16 & 31 == 31 and w >> 21 & 31 == 29 and pc != 0x10fec0: x.c = ''; x.use = x.df = 0; RAS.append((pc, w))      # where to return to: C keeps that itself
        elif x.k == 0 and (x.df | x.use) >> 31 & 1: x.use &= ~(1 << 31); x.df &= ~(1 << 31); RAU.append(pc)      # the same register put to other use between: a variable of the function's own
    return x
# ---- jump tables
JT = {}; JTW = set(); LOTS = set(LOT.values())
def table(pc):
    if pc in JT: return JT[pc]
    r = W[pc >> 2] >> 21 & 31; q = pc - 4; lw = None
    while q > pc - 120 and q >= 0:
        w = W[q >> 2]
        if w >> 26 == 35 and w >> 16 & 31 == r: lw = q; break
        q -= 4
    res = None
    if lw is not None:
        cand = []
        for q in list(range(lw, lw - 160, -4)) + [pc + 4]:
            if q in LOT and W[q >> 2] >> 26 in (9, 35) and not text(LOT[q]): cand.append(LOT[q])
        for t in cand:
            if t in PTR and text(PTR[t]):
                res = []; t0_ = t      # up to where the next one starts
                while t in PTR and text(PTR[t]) and abs(PTR[t] - pc) < 0x10000 and (t == t0_ or t not in LOTS): res.append(PTR[t]); JTW.add(t); t += 4
                break
    JT[pc] = res; return res
badjr = []
for pc in range(0, TEND, 4):
    w = W[pc >> 2]
    if w >> 26 == 0 and w & 63 == 8 and w >> 21 & 31 != 31:
        if table(pc) is None: badjr.append(pc)
print('tables', sum(1 for v in JT.values() if v), 'not found', len(badjr), [hex(x) for x in badjr[:20]])
# ---- functions
ENT = {}      # entry -> how it is known
for pc in range(0, TEND, 4):
    if W[pc >> 2] >> 26 == 3:
        t = ins(pc).t
        if t + BASE == pc + BASE & 0xf0000000: INS[pc].t = -1
        if text(t): ENT[t] = ENT.get(t, 0) | 1
TAKEN = set()
for o, t in PTR.items():
    if text(t) and o not in JTW: TAKEN.add(t)
for o, t in LOT.items():
    if text(t) and W[o >> 2] >> 26 == 9: TAKEN.add(t)
TAKEN.add(struct.unpack_from('<I', D, 24)[0])
TAKEN = {t for t in TAKEN if t % 4 == 0}
for t in TAKEN: ENT[t] = ENT.get(t, 0) | 2
class Fn: pass
FN = {}
ends = sorted(ENT)
import bisect
def build(e):
    f = Fn(); f.e = e; f.blocks = {}; todo = [e]; f.callees = set(); f.tails = set(); lead = {e}; seen = {}
    i = bisect.bisect_right(ends, e); hi_ = ends[i] if i < len(ends) else TEND
    def follow(t):      # a branch: within, or a leap into another function
        if t != e and t in ENT and not (e < t < hi_): return 'tail'
        return 'in'
    # leaders
    stack = [e]
    while stack:
        pc = stack.pop()
        while pc not in seen and pc < TEND:
            if pc < 0: print('stray', hex(e), hex(pc), 0); break
            x = ins(pc); seen[pc] = 1; src = pc
            if x.k in ('b',):
                if x.t not in lead: lead.add(x.t); stack.append(x.t)
                if x.cond == '1': break
                pc += 8; lead.add(pc)
                if pc in seen: break
                continue
            if x.k == 'j':
                if x.t in ENT or not text(x.t) or not (e <= x.t < hi_):
                    if x.t < 0: print("odd j", hex(e), hex(pc), hex(x.t), hex(W[pc >> 2]), pc in LOT)
                    if text(x.t) and x.t not in ENT: ENT[x.t] = 4; NEW.append(x.t)
                    break
                if x.t not in lead: lead.add(x.t); stack.append(x.t)
                break
            if x.k == 'jr':
                for t in JT.get(pc) or []:
                    if t not in lead: lead.add(t); stack.append(t)
                break
            if x.k == 'ret': break
            if x.k in ('call', 'icall'): pc += 8; continue
            if x.k == 'bad' and x.c.startswith('BREAK'): break
            pc += 4
            if pc in ENT and pc != e and pc not in lead: lead.add(pc)
    f.lead = lead
    # blocks: lists of (kind, instruction, delay slot)
    for l in lead:
        pc = l; b = []; nx = None
        while True:
            if pc >= TEND: break
            x = ins(pc)
            if x.k in ('b', 'j', 'jr', 'ret', 'call', 'icall'):
                d = ins(pc + 4); b.append((pc, x, d))
                if x.k in ('call', 'icall'):
                    if x.k == 'call' and text(x.t): f.callees.add(x.t)
                    pc += 8
                    if pc in lead: nx = [pc]; break
                    continue
                if x.k == 'b': nx = [x.t] + ([] if x.cond == '1' else [pc + 8])
                elif x.k == 'j':
                    if x.t in lead and not (x.t in ENT and x.t != e): nx = [x.t]
                    elif x.t == e: nx = [e]
                    else: nx = []; f.callees.add(x.t) if text(x.t) else 0; f.tails.add(pc)
                elif x.k == 'jr': nx = list(dict.fromkeys(JT.get(pc) or []))
                else: nx = []
                break
            b.append((pc, x, None)); pc += 4
            if pc in lead: nx = [pc]; break
        f.blocks[l] = (b, nx or [])
    f.size = len(seen); return f
NEW = []; t0 = time.time(); work = list(ENT)
while work:
    for e in work: FN[e] = build(e)
    work = NEW; NEW = []; ends = sorted(ENT)
print('functions', len(FN), 'instructions', sum(f.size for f in FN.values()), 'taken', len(TAKEN), 'odd', len(unk), '%.0fs' % (time.time() - t0)); print(unk.most_common(30))
cov = set()
for f in FN.values():
    for b, _ in f.blocks.values():
        for pc, x, d in b: cov.add(pc); (cov.add(pc + 4) if d else 0)
miss = [pc for pc in range(0, TEND, 4) if pc not in cov and W[pc >> 2]]
print('code not reached', len(miss), [hex(x) for x in miss[:12]])
if len(sys.argv) > 3: sys.exit()
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'emit.py')).read())
