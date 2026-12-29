// The game's functions that are done here instead.
#include "rt.h"
#include "../gen/protos.h"
namespace { struct In { u32 at, bits = 0; int n = 0; u32 get(int k) { while (n < k) bits |= L8(at++) << n, n += 8; u32 v = bits & ((1u << k) - 1); bits >>= k; n -= k; return v; } };
struct Huf { u16 count[16], sym[288]; void make(const u8 *l, int n) { memset(count, 0, sizeof count); for (int i = 0; i < n; i++) count[l[i]]++; count[0] = 0; u16 o[16]; o[1] = 0; for (int i = 1; i < 15; i++) o[i + 1] = o[i] + count[i]; for (int i = 0; i < n; i++) if (l[i]) sym[o[l[i]]++] = i; } int read(In &b) { int code = 0, first = 0, index = 0; for (int i = 1; i < 16; i++) { code |= b.get(1); int c = count[i]; if (code - c < first) return sym[index + code - first]; index += c; first = (first + c) << 1; code <<= 1; } return -1; } }; }
static u32 inflate_(u32 dst, u32 size, u32 src, u32 check) {      // sceZlibDecompress
    static const u16 lb[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258}, db[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const u8 lx[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0}, dx[] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13}, ord[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    if ((L8(src) & 15) != 8) return 0x80000108; std::vector<u8> out(size); u32 o = 0; In b{src + 2}; Huf L, D; bool last;
    do {
        last = b.get(1); u32 t = b.get(2); u8 l[320] = {};
        if (t == 0) { b.bits = 0; b.n = 0; u32 n = L8(b.at) | L8(b.at + 1) << 8; b.at += 4; if (o + n > size) return 0x80000104; from_guest(&out[o], b.at, n); o += n; b.at += n; continue; }
        if (t == 1) { for (int i = 0; i < 288; i++) l[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; L.make(l, 288); for (int i = 0; i < 30; i++) l[i] = 5; D.make(l, 30); }
        else if (t == 2) { int nl = b.get(5) + 257, nd = b.get(5) + 1, nc = b.get(4) + 4; for (int i = 0; i < nc; i++) l[ord[i]] = b.get(3); L.make(l, 19); memset(l, 0, sizeof l); for (int i = 0; i < nl + nd; ) { int s = L.read(b); if (s < 0) return 0x80000108; if (s < 16) { l[i++] = s; continue; } int v = 0, r; if (s == 16) v = i ? l[i - 1] : 0, r = 3 + b.get(2); else if (s == 17) r = 3 + b.get(3); else r = 11 + b.get(7); while (r-- && i < 320) l[i++] = v; } Huf q; q.make(l, nl); D.make(l + nl, nd); L = q; } else return 0x80000108;
        for (;;) { int s = L.read(b); if (s < 0) return 0x80000108; if (s < 256) { if (o >= size) return 0x80000104; out[o++] = s; continue; } if (s == 256) break; s -= 257; u32 n = lb[s] + b.get(lx[s]); int d = D.read(b); if (d < 0) return 0x80000108; u32 k = db[d] + b.get(dx[d]); if (o + n > size || k > o) return 0x80000104; while (n--) out[o] = out[o - k], o++; }
    } while (!last);
    to_guest(dst, out.data(), o); u32 e = b.at - b.n / 8; if (check) S32(check, L32U(e)); LOGV("inflated %u KB", o >> 10); return o;
}
extern "C" void f_48b64728(Ctx *, u32, u32 dst, u32 size, u32 src, u32 check) { u32 r = inflate_(dst, size, src, check); if ((s32)r < 0) LOG("inflate %08x -> %08x failed: %08x", src, dst, r); }
