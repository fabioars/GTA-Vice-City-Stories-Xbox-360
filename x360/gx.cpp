// The PSP's graphics chip: reads its display lists on a thread of its own and draws them with xsdk's GPU layer.
#include "../rt/rt.h"
#include <algorithm>
#include <list>
#include <map>
#include <array>
#include <stdlib.h>
#include <unordered_map>
#include "xsdk/gpu.h"
#include "xsdk/present.h"
#include "xsdk/shader.h"
#include "xsdk/texture.h"
#include "default_shaders.h"
enum { FRAMES = 3, RING_BYTES = 6 << 20, CHUNK = 4 << 20 };
void gcopy(u32 d, u32 s, u32 n); static u32 g_w, g_h, g_addr, g_frame; static bool g_in_frame, g_target;
#define NTOK(s) NT_SUCCESS(s)
// ---- GPU memory: first fit over big chunks, freed once the GPU is past the frame
struct Chunk { volatile u32 *mem; u32 addr, size; std::map<u32, u32> free; }; static std::vector<Chunk> g_chunks; static u32 g_gpu_bytes, g_tex_bytes; u32 g_gpu_limit = 190u << 20;
struct Block { int chunk = -1; u32 off = 0, size = 0; volatile u32 *mem() const { return g_chunks[chunk].mem + off / 4; } u32 addr() const { return g_chunks[chunk].addr + off; } };
static bool fit(Chunk &c, int k, u32 n, u32 al, Block *b) { for (auto i = c.free.begin(); i != c.free.end(); ++i) { u32 o = (i->first + al - 1) & ~(al - 1), end = i->first + i->second; if (o + n > end) continue; u32 s = i->first; c.free.erase(i); if (o > s) c.free[s] = o - s; if (o + n < end) c.free[o + n] = end - o - n; b->chunk = k; b->off = o; b->size = n; return true; } return false; }
static Block galloc(u32 n, u32 al) {
    Block b; n = (n + 255) & ~255u; for (size_t k = 0; k < g_chunks.size(); k++) if (fit(g_chunks[k], k, n, al, &b)) return b;
    u32 sz = std::max<u32>(CHUNK, (n + 65535) & ~65535u); volatile u32 *m = xsdk_gpu_alloc(sz); if (!m) { static int w; if (w++ < 5) LOG("GPU memory exhausted: %u KB in use, %u KB wanted", g_gpu_bytes >> 10, sz >> 10); return b; }
    g_gpu_bytes += sz; Chunk c; c.mem = m; c.addr = xsdk_gpu_address(m); c.size = sz; c.free[0] = sz; g_chunks.push_back(c); fit(g_chunks.back(), g_chunks.size() - 1, n, al, &b); return b;
}
static void gput(const Block &b) { auto &f = g_chunks[b.chunk].free; u32 o = b.off, n = b.size; auto i = f.lower_bound(o); if (i != f.end() && i->first == o + n) { n += i->second; i = f.erase(i); } if (i != f.begin()) { auto p = std::prev(i); if (p->first + p->second == o) { o = p->first; n += p->second; f.erase(p); } } f[o] = n; }
static std::vector<std::pair<u32, Block>> g_dead; static void later(Block &b) { if (b.chunk >= 0) g_dead.push_back({g_frame, b}); b.chunk = -1; }
static Block g_ring[FRAMES]; static u32 g_ring_at, g_fence[FRAMES];
static u32 ring(u32 n, volatile u32 **m) { n = (n + 255) & ~255u;      /* no two shapes in one line of the chip's own store: it would keep the second one's as it was before it was written */ Block &r = g_ring[g_frame % FRAMES]; if (g_ring_at + n > RING_BYTES) { static int w; if (w++ < 5) LOG("vertex ring full"); return 0; } *m = r.mem() + g_ring_at / 4; u32 a = r.addr() + g_ring_at; g_ring_at += n; return a; }
// ---- the chip's registers
static u32 g_dirty = ~0u; enum { D_TEX = 1, D_FIX = 2, D_SCI = 4, D_XF = 8, D_UV = 16, D_LIT = 32, D_SAM = 64 };      // what changed since the last draw
static u32 R[256]; static float M_bone[96], M_world[12], M_view[12], M_proj[16], M_tgen[12]; static u32 g_clut[1024]; static bool g_mdirty = true; static float SW = 512, SH = 320;      // the picture the game draws, before the chip shrinks it to the PSP's screen
// Two programs may run side by side, each with a chip of its own: whose lists are read now, how high its memory lies, and its half of the screen.
extern int g_split; int view_of(u32 list); static bool SPL; static int WHO_; static u32 g_top = 0x40000000; static bool g_signs, g_menu_on; struct Half { float kx = 1, ky = 1, cx = 0, cy = 0; }; static Half H_;
static float f24(u32 d) { return U2F(d << 8); }
static inline void put24(float *p, u32 d) { *(u32 *)p = d << 8; }
static inline u32 ga(u32 a) { a &= 0x0fffffff; return a < 0x04000000 ? 0 : a | g_top; }      // the chip's address, as the program's
static bool in_vram(u32 a) { return (a & 0x0f800000) == 0x04000000; }
// ---- pictures
struct Tex { XsdkTexture t{}; Block b; bool ok = false; int hd = -1; bool hdon = false; u32 hash = 0, quick = 0, seen = 0, checked = ~0u, w = 0, h = 0; };
static std::unordered_map<u64, Tex> g_tex; static Tex g_white, g_screen;
static bool tex_make(Tex &t, u32 w, u32 h, const u32 *px) {
    if (!t.ok) { if (!NTOK(xsdk_texture_init(&t.t, XSDK_FORMAT_A8R8G8B8, w, h, 1, true))) return false; t.b = galloc(t.t.size_bytes, 4096); if (t.b.chunk < 0) return false; xsdk_texture_attach(&t.t, t.b.mem()); t.ok = true; t.w = w; t.h = h; g_tex_bytes += t.b.size; }
    xsdk_texture_upload(&t.t, 0, px, w * 4); xsdk_gpu_invalidate(t.b.addr(), t.b.size); return true;
}
static inline u32 c16(u32 v, u32 f) {      // to A8R8G8B8
    u32 r, g, b, a = 255; if (f == 0) r = (v & 31) * 255 / 31, g = (v >> 5 & 63) * 255 / 63, b = (v >> 11 & 31) * 255 / 31; else if (f == 1) r = (v & 31) * 255 / 31, g = (v >> 5 & 31) * 255 / 31, b = (v >> 10 & 31) * 255 / 31, a = v & 0x8000 ? 255 : 0; else r = (v & 15) * 17, g = (v >> 4 & 15) * 17, b = (v >> 8 & 15) * 17, a = (v >> 12) * 17;
    return a << 24 | r << 16 | g << 8 | b;
}
static inline u32 c32(u32 v) { return (v & 0xff00ff00) | (v & 255) << 16 | (v >> 16 & 255); }
static u32 g_ca, g_cn, g_cf;      // the palette last asked for: where, how long, what colours
static void ask_clut(u32 d) { u32 a = ga(R[0xb0] | (R[0xb1] & 0xff0000) << 8), n = std::min<u32>((d & 63) * 32, 4096), f = R[0xc5] & 3; if (a && (a != g_ca || n != g_cn || f != g_cf)) g_ca = a, g_cn = n, g_cf = f, g_dirty |= D_TEX; }
static void load_clut() { for (u32 i = 0; i < g_cn / 4; i++) { u32 w = P32(g_ca + i * 4); if (g_cf == 3) g_clut[i] = c32(w); else if (i * 2 + 1 < 1024) g_clut[i * 2] = c16(w & 0xffff, g_cf), g_clut[i * 2 + 1] = c16(w >> 16, g_cf); } }
static u32 clut_hash(u32 st) { u32 h = 0x811c9dc5 ^ g_cf; for (u32 i = 0; i < g_cn / 4; i += st) { h = (h ^ P32(g_ca + i * 4)) * 0x01000193; h ^= h >> 15; } return h; }
static const u8 kBits[16] = {16, 16, 16, 32, 4, 8, 16, 32, 4, 8, 8, 0, 0, 0, 0, 0};
static u32 sample(u32 a, u32 n) { u32 h = n, words = n / 4, st = words > 96 ? words / 96 | 1 : 1; const u32 *p = (const u32 *)(uintptr_t)a; for (u32 i = 0; i < words; i += st) { h = (h ^ p[i]) * 0x01000193; h ^= h >> 13; } return h; }
static std::vector<u32> g_px;
static void dxt(u32 a, u32 f, u32 w, u32 h, u32 bw) {      // the PSP keeps the indices before the colours
    for (u32 y = 0; y < h; y += 4) for (u32 x = 0; x < w; x += 4) {
        u32 bs = f == 8 ? 8 : 16, q = a + (y / 4 * (bw / 4) + x / 4) * bs, ix = P32(q), cc = P32(q + 4), c0 = cc & 0xffff, c1 = cc >> 16; u32 c[4]; auto e = [](u32 v) { return 0xff000000 | ((v >> 11) * 255 / 31) << 16 | ((v >> 5 & 63) * 255 / 63) << 8 | (v & 31) * 255 / 31; }; c[0] = e(c0); c[1] = e(c1);
        auto mix = [](u32 p, u32 r, int m, int n) { u32 o = 0xff000000; for (int s = 0; s < 24; s += 8) o |= ((p >> s & 255) * m + (r >> s & 255) * n) / (m + n) << s; return o; }; if (c0 > c1 || f != 8) c[2] = mix(c[0], c[1], 2, 1), c[3] = mix(c[0], c[1], 1, 2); else c[2] = mix(c[0], c[1], 1, 1), c[3] = 0;
        u32 al[8] = {}; u64 ab = 0; if (f == 9) ab = P32(q + 8) | (u64)P32(q + 12) << 32; if (f == 10) { ab = P32(q + 8) | (u64)(P32(q + 12) & 0xffff) << 32; al[0] = P32(q + 12) >> 16 & 255; al[1] = P32(q + 12) >> 24; if (al[0] > al[1]) for (int i = 1; i < 7; i++) al[i + 1] = (al[0] * (7 - i) + al[1] * i) / 7; else { for (int i = 1; i < 5; i++) al[i + 1] = (al[0] * (5 - i) + al[1] * i) / 5; al[7] = 255; } }
        for (u32 j = 0; j < 4; j++) for (u32 i = 0; i < 4; i++) { if (x + i >= w || y + j >= h) continue; u32 k = j * 4 + i, v = c[ix >> k * 2 & 3]; if (f == 9) v = (v & 0xffffff) | (u32)((ab >> k * 4 & 15) * 17) << 24; if (f == 10) v = (v & 0xffffff) | al[ab >> k * 3 & 7] << 24; g_px[(y + j) * w + x + i] = v; }
    }
}
static void decode(u32 a, u32 f, u32 w, u32 h, u32 bw, bool sw) {
    g_px.resize(w * h); if (f >= 8) { dxt(a, f, w, h, bw); return; } u32 bpp = kBits[f], row = std::max(16u, bw * bpp / 8), cf = R[0xc5], sh = cf >> 2 & 31, mk = cf >> 8 & 255, st = (cf >> 16 & 31) << 4; static std::vector<u32> line; line.resize(row / 4 + 4);
    u32 lim = (cf & 3) == 3 ? 255 : 511; u32 pal[256]; if (f >= 4) for (u32 i = 0; i < (f == 4 ? 16u : 256u); i++) pal[i] = g_clut[(((i >> sh) & mk) | (st & lim)) & 1023];
    for (u32 y = 0; y < h; y++) {
        const u32 *s; if (sw) { u32 by = y / 8, iy = y % 8; for (u32 x = 0; x < row; x += 16) { const u32 *q = (const u32 *)(uintptr_t)(a + by * row * 8 + x * 8 + iy * 16); memcpy(&line[x / 4], q, 16); } s = line.data(); } else s = (const u32 *)(uintptr_t)(a + y * row); u32 *d = &g_px[y * w];
        if (f == 4) for (u32 x = 0; x < w; x += 8) { u32 v = s[x / 8]; for (u32 k = 0; k < 8 && x + k < w; k++) d[x + k] = pal[v >> k * 4 & 15]; }
        else if (f == 5) for (u32 x = 0; x < w; x += 4) { u32 v = s[x / 4]; for (u32 k = 0; k < 4 && x + k < w; k++) d[x + k] = pal[v >> k * 8 & 255]; }
        else if (f < 3) for (u32 x = 0; x < w; x++) d[x] = c16(s[x / 2] >> (x & 1) * 16 & 0xffff, f); else if (f == 3) for (u32 x = 0; x < w; x++) d[x] = c32(s[x]);
        else for (u32 x = 0; x < w; x++) { u32 v = f == 6 ? s[x / 2] >> (x & 1) * 16 & 0xffff : s[x]; d[x] = g_clut[(((v >> sh) & mk) | (st & lim)) & 1023]; }
    }
}
int g_missing; static u32 g_ntex;
#include "icons.h"
// Pictures of ours in place of the game's, by what the game's hold: data/game/port.pak
struct Pic { u16 w, h; u32 at; }; static std::unordered_map<u32, Pic> g_pics; static std::vector<u8> g_pak;
static u32 be(const u8 *p) { return p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void pics_open() { FILE *f = fopen((g_root + "game/port.pak").c_str(), "rb"); if (!f) { LOG("no port.pak"); return; } setvbuf(f, nullptr, _IONBF, 0); fseek(f, 0, SEEK_END); g_pak.resize(ftell(f)); fseek(f, 0, SEEK_SET); fread(g_pak.data(), 1, g_pak.size(), f); fclose(f); for (u32 i = 0, n = be(&g_pak[4]); i < n; i++) { const u8 *q = &g_pak[8 + i * 16]; g_pics[be(q)] = {(u16)(be(q + 4) >> 16), (u16)be(q + 4), be(q + 8)}; } }
static bool ours(Tex &t, u32 q, u32 w, u32 h) { auto i = g_pics.find(q); if (i == g_pics.end()) return false; const Pic &p = i->second; std::vector<u32> o(p.w * p.h); for (u32 k = 0; k < o.size(); k++) o[k] = be(&g_pak[p.at + k * 4]); if (!tex_make(t, p.w, p.h, o.data())) return false; t.w = w; t.h = q == 0x4253fa88 ? h * p.h / p.w : h; return true; }      // the game's first letters may be higher than the game's own: the row of the port's buttons (letters below)
// The game's text letters, twice as large, with the Xbox buttons where the PSP's were. After them, in what is left of the last row and in a row more under it, the buttons the PSP did not have (rt/letters.cpp has their places and names, ui/mkbuttons.py the list).
enum { LETTERS_H = 280 };      // how high the letters are, in the game's measure, with that row
static bool letters(Tex &t) {
    static const u16 at[23][3] = {{427, 414, 0}, {0, 460, 1}, {44, 460, 2}, {88, 460, 3}, {133, 460, 4}, {177, 460, 5}, {221, 460, 6}, {265, 460, 7}, {309, 460, 8}, {353, 460, 9}, {397, 460, 10}, {441, 460, 11},
        {1, 513, 13}, {45, 513, 14}, {89, 513, 15}, {133, 513, 16}, {177, 513, 17}, {221, 513, 21}, {265, 513, 22}, {309, 513, 23}, {353, 513, 24}, {397, 513, 27}, {441, 513, 28}};
    static std::vector<u32> o; o.assign(512 * LETTERS_H * 2, 0); auto px = [&](int x, int y) { return g_px[(std::min(255, std::max(0, y))) * 256 + std::min(255, std::max(0, x))]; };
    for (int y = 0; y < 512; y++) for (int x = 0; x < 512; x++) { int sx = (x - 1) >> 1, sy = (y - 1) >> 1, fx = x & 1 ? 1 : 3, fy = y & 1 ? 1 : 3; u32 p[4] = {px(sx, sy), px(sx + 1, sy), px(sx, sy + 1), px(sx + 1, sy + 1)}, v = 0; int w[4] = {(4 - fx) * (4 - fy), fx * (4 - fy), (4 - fx) * fy, fx * fy}, al = 0; for (int i = 0; i < 4; i++) al += (p[i] >> 24) * w[i]; for (int s = 0; s < 24 && al; s += 8) { int q = 0; for (int i = 0; i < 4; i++) q += (p[i] >> s & 255) * (p[i] >> 24) * w[i]; v |= (u32)(q / al) << s; } o[y * 512 + x] = v | (u32)(al / 16) << 24; }
    for (int y = 460; y < 512; y++) for (int x = 132; x < 512; x++) o[y * 512 + x] = 0;
    for (auto &a : at) for (int y = 0; y < 42; y++) for (int x = 0; x < 42; x++) o[(a[1] + y) * 512 + a[0] + x] = kIcons[a[2]][y * 42 + x];
    if (!tex_make(t, 512, LETTERS_H * 2, o.data())) return false; t.w = 256; t.h = LETTERS_H; return true;
}
#include "../rt/port.h"
static u32 alt_(u32 q) { return g_altfont ? q == g_alt[0].hash ? 1 : q == g_alt[1].hash ? 2 : q == g_alt[2].hash ? 3 : 0 : 0; }
static bool alt_get(Tex &t, u32 k) {      // the letters of the port's own languages, in the game's three fonts
    static Tex up[3]; static Block mem[3]; AltFont &a = g_alt[k - 1]; int s = a.b.empty() ? 0 : k - 1; AltFont &p = g_alt[s]; Tex &u = up[s]; if (p.b.empty()) return false;
    if (!u.ok) { if (!NTOK(xsdk_texture_init(&u.t, XSDK_FORMAT_DXT5, p.size, p.size, p.levels, true))) return false; mem[s] = galloc(u.t.size_bytes, 4096); if (mem[s].chunk < 0) return false; xsdk_texture_attach(&u.t, mem[s].mem()); const u16 *d = p.b.data(); for (u32 l = 0; l < u.t.levels; l++) { u32 bw = (p.size >> l) / 4; xsdk_texture_upload(&u.t, l, d, bw * 16); d += bw * bw * 8; } xsdk_gpu_invalidate(mem[s].addr(), mem[s].size); u.ok = true; }
    t.t = u.t; t.b.chunk = -1; t.w = t.h = g_lang == 6 ? a.units / 4 : a.units; t.ok = true; return true;
}
#include "hd.inc"
static void hd_drop(Tex &t) { if (t.hd >= 0) g_hd[t.hd].refs--; t.hd = -1; t.hdon = false; }
static void hd_try(Tex &t) { if (t.hd < 0 || t.hdon) { if (t.hdon) g_hd[t.hd].seen = g_frame; return; } const XsdkTexture *n = g_hd_on || hd_always(t.hd) ? hd_get(t.hd) : nullptr; if (!n) return; if (t.b.chunk >= 0) { g_tex_bytes -= t.b.size; later(t.b); } t.t = *n; t.hdon = true; g_dirty |= D_SAM; }
struct TexFast { u64 k; Tex *t; u32 frame; }; static TexFast g_fast[1024];
static Tex *texture() {
    u32 a = ga(R[0xa0] | (R[0xa8] & 0x0f0000) << 8) & ~15u, bw = R[0xa8] & 0x7ff, w = 1u << (R[0xb8] & 15), h = 1u << (R[0xb8] >> 8 & 15), f = R[0xc3] & 15; bool sw = R[0xc2] & 1; if (!a || w > 512 || h > 512 || f > 10) return &g_white;
    if (in_vram(a)) { if ((a & 0x1fffff) == 0x88000 && g_screen.ok) return &g_screen; if ((a & 0x7fffff) < 0x200000) { g_missing++;
#ifndef __XSDK__
        if (getenv("MISS")) { static std::unordered_map<u32, u32> m; if (!(m[a]++ & 255)) LOG("missing picture at %08x %ux%u bw %u f%d, %u times", a, w, h, bw, f, m[a]); }
#endif
        return nullptr; } }
    if (a + bw * h * kBits[f] / 8 > ARENA_END - 0x40000000 + g_top) return &g_white; u64 k = (u64)a | (u64)(f | sw << 4 | (R[0xb8] & 15) << 5 | (R[0xb8] >> 8 & 15) << 9 | bw << 13) << 32; if (f >= 4 && f < 8) k ^= (u64)((g_ca ^ g_cn << 27) * 0x9e3779b1u ^ R[0xc5]) << 24;
#ifndef __XSDK__
    if (g_mark_a && getenv("MARKL")) { static int k; if (k++ < 60) LOG("mark %08x %u: picture %08x %ux%u f%d %s -> %u st %d", g_mark_a, g_mark_n, a, w, h, f, a == g_mark_a ? "this" : "", g_lampt[g_mark_n], g_hd[g_lampt[g_mark_n]].st); }
#endif
    if (g_mark_a && a == g_mark_a) if (Tex *l = lamp()) return l;
    TexFast &tf = g_fast[(k ^ k >> 21 ^ k >> 43) & 1023]; if (tf.k == k && tf.frame == g_frame) return tf.t;
    Tex &t = g_tex[k]; tf = {k, &t, g_frame}; t.seen = g_frame; if (t.checked == g_frame && t.ok) return &t; t.checked = g_frame; u32 n = bw * h * kBits[f] / 8; bool pal = f >= 4 && f < 8;
    u32 qk = 0; { u32 w = n / 4, z = w * 5 / 8, e[5] = {w / 7, w * 2 / 7 + 3, w / 2 + 1, z, w - 2}; for (u32 x : e) qk = (qk ^ P32(a + (x < w ? x : 0) * 4)) * 0x01000193, qk ^= qk >> 13; if (pal) qk ^= P32(g_ca + 8) * 31 + P32(g_ca + g_cn / 2 + 4) * 17 + P32(g_ca + g_cn - 8); }      // a few words every frame, all of it now and then
    if (t.ok && qk == t.quick && ((g_frame ^ a >> 8) & 31)) { hd_try(t); return &t; } u32 raw = sample(a, n), q = pal ? raw ^ clut_hash(1) * 3 : raw; if (t.ok && q == t.hash) { t.quick = qk; hd_try(t); return &t; } if (pal) load_clut();
    if (t.ok) { if (t.b.chunk >= 0) g_tex_bytes -= t.b.size; later(t.b); t.ok = false; } hd_drop(t); g_dirty |= D_SAM; t.hash = q; t.quick = qk; q = raw;
    bool mine = g_pics.count(q) || (q == 0x4253fa88 && w == 256 && h == 256); u32 alt = alt_(q); if (alt && w == 256 && alt_get(t, alt)) return &t; if (!mine && (g_hd_on || w == 128 || w == 512) && (t.hd = hd_find(a, f, w, h, bw)) >= 0 && !g_hd_on && !hd_always(t.hd)) t.hd = -1; if (!mine && t.hd >= 0) { g_hd[t.hd].refs++; if (const XsdkTexture *n = hd_get(t.hd)) { t.t = *n; t.b.chunk = -1; t.w = w; t.h = h; t.ok = t.hdon = true; return &t; } }
    decode(a, f, w, h, bw, sw); g_ntex++;
#ifndef __XSDK__
    if (getenv("TEXD")) { u32 ph = 0x811c9dc5; for (u32 i = 0; i < w * h; i++) ph = (ph ^ g_px[i]) * 0x01000193; char b[100]; snprintf(b, 100, "%s/%08x_%08x_%ux%u_f%u.bgra", getenv("TEXD"), q, ph, w, h, f); FILE *o = fopen(b, "wb"); if (o) { fwrite(g_px.data(), 4, w * h, o); fclose(o); } }
#endif
    if (ours(t, q, w, h)) return &t; if (q == 0x4253fa88 && w == 256 && h == 256 ? !letters(t) : !tex_make(t, w, h, g_px.data())) return &g_white; return &t;
}
static void tex_purge() { { static bool was = g_hd_on; if (was != g_hd_on) { was = g_hd_on; for (auto &i : g_tex) { if (i.second.b.chunk >= 0) { g_tex_bytes -= i.second.b.size; later(i.second.b); } hd_drop(i.second); } g_tex.clear(); memset(g_fast, 0, sizeof g_fast); } } if (g_frame % 30) return; bool tight = g_tex_bytes > g_gpu_limit; for (auto i = g_tex.begin(); i != g_tex.end(); ) if (g_frame - i->second.seen > (tight ? 45u : g_tex_bytes < g_gpu_limit / 2 ? 7200u : 900u)) { if (i->second.b.chunk >= 0) { g_tex_bytes -= i->second.b.size; later(i->second.b); } hd_drop(i->second); i = g_tex.erase(i); } else ++i; hd_purge(tight); }
// ---- drawing
enum { V_ANY, V_CITY, V_THING, V_BONES, V_KINDS }; static XsdkShader g_vs, g_vss, g_vsl, g_vsk, g_ps[2]; static float g_scale, g_uvm[4]; static const XsdkBuiltShader *const kPs[2] = {&vc_frag, &vcd_frag};
#define NV 24      // bytes of an unpacked vertex: place, colour, picture's coordinates
static bool glass_open(); static bool g_glass_ok;
void gfx_packs() { pics_open(); hd_open(); }      // while the opening plays
bool gfx_open(u32 *w, u32 *h) {
    static bool open; if (open) { *w = g_w; *h = g_h; return true; } open = true;
    NTSTATUS st = xsdk_gpu_open(); if (!NTOK(st)) { LOG("xsdk_gpu_open %08X", (unsigned)st); return false; }
    st = xsdk_present_open(XSDK_DISPLAY_720P, 3, 1, &g_w, &g_h); if (!NTOK(st)) { LOG("xsdk_present_open %08X", (unsigned)st); return false; }
    for (auto &r : g_ring) { r = galloc(RING_BYTES, 256); if (r.chunk < 0) return false; }
    st = xsdk_shader_load(&g_vs, vc_vert.container, vc_vert.container_bytes); XsdkVertexElement e[3] = {}; static const u32 us[3] = {XSDK_USAGE_POSITION, XSDK_USAGE_COLOR, XSDK_USAGE_TEXCOORD}, ff[3] = {XSDK_VERTEX_FLOAT3, XSDK_VERTEX_UBYTE4N, XSDK_VERTEX_FLOAT2}, of[3] = {0, 12, 16}; const u32 sd[1] = {NV};
    for (int n = 0; n < 3; n++) { e[n].usage = us[n]; e[n].usage_index = 0; e[n].format = ff[n]; e[n].stream = 0; e[n].offset_bytes = of[n]; }
    if (NTOK(st)) st = xsdk_shader_set_vertex_layout(&g_vs, e, 3, sd); if (!NTOK(st)) { LOG("vertex shader %08X", (unsigned)st); return false; }
    st = xsdk_shader_load(&g_vss, vcs_vert.container, vcs_vert.container_bytes); { static const u32 f2[3] = {XSDK_VERTEX_SHORT4, XSDK_VERTEX_UBYTE4N, XSDK_VERTEX_USHORT2}, o2[3] = {0, 8, 12}, s2[1] = {16}; for (int n = 0; n < 3; n++) e[n].format = f2[n], e[n].offset_bytes = o2[n]; if (NTOK(st)) st = xsdk_shader_set_vertex_layout(&g_vss, e, 3, s2); if (!NTOK(st)) { LOG("second vertex shader %08X", (unsigned)st); return false; } }
    { XsdkVertexElement q[5] = {}; static const u32 u5[5] = {XSDK_USAGE_POSITION, XSDK_USAGE_TEXCOORD, XSDK_USAGE_TEXCOORD, XSDK_USAGE_TEXCOORD, XSDK_USAGE_TEXCOORD}, f5[5] = {XSDK_VERTEX_SHORT4, XSDK_VERTEX_USHORT2, XSDK_VERTEX_BYTE4N, XSDK_VERTEX_UBYTE4N, XSDK_VERTEX_UBYTE4N}, o5[5] = {0, 12, 8, 16, 20}, sl[1] = {16}, sk[1] = {24}; for (int n = 0; n < 5; n++) q[n].usage = u5[n], q[n].usage_index = n ? n - 1 : 0, q[n].format = f5[n], q[n].offset_bytes = o5[n];
        st = xsdk_shader_load(&g_vsl, vcl_vert.container, vcl_vert.container_bytes); if (NTOK(st)) st = xsdk_shader_set_vertex_layout(&g_vsl, q, 3, sl); if (NTOK(st)) st = xsdk_shader_load(&g_vsk, vck_vert.container, vck_vert.container_bytes); if (NTOK(st)) st = xsdk_shader_set_vertex_layout(&g_vsk, q, 5, sk); if (!NTOK(st)) { LOG("lit vertex shaders %08X", (unsigned)st); return false; } }
    for (int i = 0; i < 2; i++) { st = xsdk_shader_load(&g_ps[i], kPs[i]->container, kPs[i]->container_bytes); if (!NTOK(st)) { LOG("pixel shader %d %08X", i, (unsigned)st); return false; } }
    g_glass_ok = glass_open(); u32 px[64]; for (u32 &p : px) p = 0xffffffff; tex_make(g_white, 8, 8, px); *w = g_w; *h = g_h; LOG("display %ux%u", g_w, g_h); return true;
}
static int g_vkind = -1, g_pkind = -1;
static u64 g_ge_ns, g_wait_ns;
// How far past the screen the chip lets a triangle reach before it cuts it, and before it drops it whole: nobody set these four, so whatever ran before the game had left its own there. 1 is the screen's edge.
static void edges() {
#ifdef __XSDK__
    static bool told; if (!told) { told = true; volatile u32 *r = (volatile u32 *)0x7FC80000; float f[4]; for (int i = 0; i < 4; i++) { u32 q = r[0x2303 + i]; memcpy(&f[i], &q, 4); } LOG("the chip's edges were %.3f %.3f %.3f %.3f", f[0], f[1], f[2], f[3]); }
    volatile u32 *p = xsdk_gpu_reserve(5); p[0] = 3u << 16 | 0x2303; for (int i = 1; i < 5; i++) p[i] = 0x3f800000;
#endif
}
static void begin() {
    if (!g_in_frame) { u64 t0 = plat_ns(); NTSTATUS st = xsdk_present_begin(&g_addr, 5000); if (!NTOK(st)) fatal("xsdk_present_begin %08X: the GPU stopped", (unsigned)st); u32 f = g_fence[g_frame % FRAMES]; if (f) xsdk_gpu_wait(f, 5000); g_wait_ns += plat_ns() - t0; g_ring_at = 0; g_in_frame = true; g_dirty = ~0u; g_vkind = g_pkind = -1; xsdk_gpu_invalidate(g_ring[g_frame % FRAMES].addr(), RING_BYTES); size_t k = 0; for (auto &d : g_dead) if (g_frame - d.first >= FRAMES + 1) gput(d.second); else g_dead[k++] = d; g_dead.resize(k); }
    if (!g_target) { xsdk_gpu_set_resolve_clears(false, false); xsdk_gpu_set_target(g_w, g_h); xsdk_gpu_set_viewport(0, 0, g_w, g_h, 0, 1); edges(); g_target = true; g_dirty = ~0u; g_vkind = g_pkind = -1; }
}
volatile u32 g_presented;
static void ov_run(); static void kept_purge();
static void present_() { g_signs = false; xsdk_gpu_resolve(g_addr, g_w, g_h, 0xFF000000); g_target = false; g_fence[g_frame % FRAMES] = xsdk_gpu_fence(); xsdk_present_end(); g_in_frame = false; g_frame++; g_presented++; tex_purge(); kept_purge(); }
volatile bool g_mute; static volatile bool g_dumb; bool gx_dumb() { return g_dumb; }      // while the port shows its own loading picture from another thread, nothing here touches the graphics chip
struct Chip { u32 R[256]; float bone[96], world[12], view[12], proj[16], tgen[12]; u32 clut[1024], ca, cn, cf, va, ia, ma, mn, x[5]; float sw = 512, sh = 320; }; static Chip g_chip[2]; static u32 g_xn[5];
static u32 g_va, g_ia; static bool g_half_in[2];
static void chip_to(int k) {
    if (k == WHO_) return; auto go = [&](Chip &c, bool out) { auto m = [&](void *a, void *b, size_t n) { out ? memcpy(b, a, n) : memcpy(a, b, n); }; m(R, c.R, sizeof R); m(M_bone, c.bone, sizeof M_bone); m(M_world, c.world, 48); m(M_view, c.view, 48); m(M_proj, c.proj, 64); m(M_tgen, c.tgen, 48); m(g_clut, c.clut, sizeof g_clut); m(&g_ca, &c.ca, 4); m(&g_cn, &c.cn, 4); m(&g_cf, &c.cf, 4); m(&g_va, &c.va, 4); m(&g_ia, &c.ia, 4); m(&g_mark_a, &c.ma, 4); m(&g_mark_n, &c.mn, 4); m(g_xn, c.x, sizeof g_xn); m(&SW, &c.sw, 4); m(&SH, &c.sh, 4); };
    go(g_chip[WHO_], true); WHO_ = k; g_top = k ? 0x50000000 : 0x40000000; go(g_chip[k], false); g_dirty = ~0u; g_vkind = g_pkind = -1; g_signs = false; g_menu_on = L8(0x08bc9120 | g_top);
}
#ifndef __XSDK__
static bool quiet() { static int q = getenv("QUIET") ? atoi(getenv("QUIET")) : 0, n; return q && ++n % q; }      // draws one picture in so many: several of them at once on this machine
#else
static bool quiet() { return false; }
#endif
static void present() { if (g_split) { g_half_in[WHO_] = true; return; } if (SPL && !WHO_) return; if (g_dumb) { g_dumb = g_mute || quiet(); return; } begin(); ov_run(); present_(); g_dumb = g_mute || quiet(); }
#include "glass.inc"
static u32 blendf(u32 f, bool src, u32 fix, float *k, bool &used) {
    switch (f) { case 0: return src ? XSDK_BLEND_DST_COLOR : XSDK_BLEND_SRC_COLOR; case 1: return src ? XSDK_BLEND_ONE_MINUS_DST_COLOR : XSDK_BLEND_ONE_MINUS_SRC_COLOR; case 2: case 6: return XSDK_BLEND_SRC_ALPHA; case 3: case 7: return XSDK_BLEND_ONE_MINUS_SRC_ALPHA; case 4: case 8: return XSDK_BLEND_DST_ALPHA; case 5: case 9: return XSDK_BLEND_ONE_MINUS_DST_ALPHA; }
    if (fix == 0xffffff) return XSDK_BLEND_ONE; if (!fix) return XSDK_BLEND_ZERO; float c[4] = {(fix & 255) / 255.f, (fix >> 8 & 255) / 255.f, (fix >> 16 & 255) / 255.f, 1};
    if (used) { if (fabsf(k[0] + c[0] - 1) + fabsf(k[1] + c[1] - 1) + fabsf(k[2] + c[2] - 1) < .03f) return XSDK_BLEND_ONE_MINUS_CONSTANT_COLOR; return XSDK_BLEND_CONSTANT_COLOR; } memcpy(k, c, 16); used = true; return XSDK_BLEND_CONSTANT_COLOR;
}
static u32 sop(u32 o) { static const u32 t[6] = {XSDK_STENCIL_KEEP, XSDK_STENCIL_ZERO, XSDK_STENCIL_REPLACE, XSDK_STENCIL_INVERT, XSDK_STENCIL_INCREMENT_CLAMP, XSDK_STENCIL_DECREMENT_CLAMP}; return o < 6 ? t[o] : t[0]; }
static u32 cmp(u32 f) { static const u32 t[8] = {0, 7, 2, 5, 1, 3, 4, 6}; return t[f & 7]; }      // never always equal notequal less lequal greater gequal -> never less equal lequal greater notequal gequal always
struct State { bool through, clear; };
static bool cut(float *q) { u32 a = R[0xd4], b = R[0xd5]; q[0] = (a & 1023) / SW; q[1] = (a >> 10 & 1023) / SH; q[2] = ((b & 1023) + 1) / SW; q[3] = ((b >> 10 & 1023) + 1) / SH; return q[2] - q[0] < .6f && q[3] - q[1] < .6f; }
static u32 g_at; static void scissor() { u32 x0 = R[0xd4] & 1023, y0 = R[0xd4] >> 10 & 1023, x1 = (R[0xd5] & 1023) + 1, y1 = (R[0xd5] >> 10 & 1023) + 1; x1 = std::min(x1, (u32)SW); y1 = std::min(y1, (u32)SH); if (x0 >= x1 || y0 >= y1) x0 = y0 = 0, x1 = y1 = 1; u32 sw = (u32)SW, sh = (u32)SH, sx = (x0 * g_w + sw - 1) / sw, sy = y0 * g_h / sh, ex = x1 < sw ? x1 * g_w / sw - 1 : g_w; if (x0) sx++; if (ex <= sx) ex = sx + 1; float q[4]; const bool mine = g_signs && !g_menu_on && cut(q); if (SPL || mine) { const u32 hh = SPL ? g_h / 2 : g_h; u32 t = SPL ? WHO_ * hh : 0; int X0 = 0, X1 = g_w, Y0 = 0, Y1 = hh; if (mine) { const Half &h = H_; auto X = [&](float v) { return (int)lrintf((((v * 2 - 1) * h.kx + h.cx) * .5f + .5f) * g_w); }; auto Y = [&](float v) { return (int)lrintf((.5f - ((1 - v * 2) * h.ky + h.cy) * .5f) * hh); }; X0 = std::max(0, X(q[0])); X1 = std::min((int)g_w, X(q[2]) - (SPL ? 2 : 1)); Y0 = std::max(0, Y(q[1])); Y1 = std::min((int)hh, Y(q[3])); } xsdk_gpu_set_scissor(X0, t + Y0, std::max(1, X1 - X0), std::max(1, Y1 - Y0)); return; } xsdk_gpu_set_scissor(sx, sy, ex - sx, std::min(g_h, (y1 * g_h + sh - 1) / sh) - sy); }
// What lies in the plane of something else (paint, a shadow) goes by the exact depth alone. The chip's coarse test ahead of it now and then threw such a thing out where a big triangle passes close by the eye.
// The driver leaves that test off for a draw with something to do where it fails; said here of the back faces, which have no setting of their own in use.
#ifdef __XSDK__
static void exact(XsdkDepthStencilState &ds) { if (!(ds.depth_control & 1)) ds.depth_control = (ds.depth_control & 0x7f) | 1 | 7 << 8; ds.depth_control = (ds.depth_control & ~0x80u) | 1u << 29; }
#else
static void exact(XsdkDepthStencilState &) {}
#endif
static void fixed(const State &s, bool tex) {
    u32 md = R[0xd3]; XsdkBlend b = {}; b.color_source = 1; b.color_dest = 0; b.alpha_source = 1; b.alpha_dest = 0; float k[4] = {}; bool used = false; float mul = 1;
    if (s.clear) b.write_mask = (md & 0x100 ? 7 : 0) | (md & 0x200 ? 8 : 0);
    else {
        b.write_mask = (R[0xe8] == 0xffffff ? 0 : 7);
        if (R[0x21] & 1) { u32 d = R[0xdf], x = d & 15, y = d >> 4 & 15; b.color_source = blendf(x, true, R[0xe0], k, used); b.color_dest = blendf(y, false, R[0xe1], k, used); b.alpha_source = 0; b.alpha_dest = 1; u32 q = d >> 8 & 7; b.color_op = q == 1 ? XSDK_BLEND_OP_SUBTRACT : q == 2 ? XSDK_BLEND_OP_REVERSE_SUBTRACT : q == 3 ? XSDK_BLEND_OP_MIN : q == 4 ? XSDK_BLEND_OP_MAX : XSDK_BLEND_OP_ADD; if (x == 6 || x == 7 || y == 6 || y == 7) mul = 2; }
    }
    XsdkBlendState bs; xsdk_gpu_blend_state(&bs, &b); xsdk_gpu_set_blend(&bs); if (used) xsdk_gpu_set_blend_constants(k);
    XsdkDepthStencil d = {}; if (s.clear) { d.depth_test = md & 0x400; d.depth_write = md & 0x400; d.depth_compare = 7; if (md & 0x200) { d.stencil_test = true; d.stencil_compare = 7; d.stencil_pass = d.stencil_fail = d.stencil_depth_fail = XSDK_STENCIL_REPLACE; d.stencil_reference = 0; d.stencil_read_mask = d.stencil_write_mask = 255; } }
    else { bool z = R[0x23] & 1; d.depth_test = z; d.depth_write = z && !(R[0xe7] & 1); d.depth_compare = cmp(R[0xde]); if (R[0x24] & 1) { d.stencil_test = true; d.stencil_compare = cmp(R[0xdc]); d.stencil_reference = R[0xdc] >> 8; d.stencil_read_mask = R[0xdc] >> 16; d.stencil_write_mask = ~R[0xe9]; d.stencil_fail = sop(R[0xdd] & 255); d.stencil_depth_fail = sop(R[0xdd] >> 8 & 255); d.stencil_pass = sop(R[0xdd] >> 16 & 255); } }
    XsdkDepthStencilState ds; xsdk_gpu_depth_stencil_state(&ds, &d); if (!s.clear && !s.through && d.depth_test && R[0x21] & 1) exact(ds); xsdk_gpu_set_depth_stencil(&ds);
    XsdkRaster r = {}; r.cull = !s.clear && !s.through && R[0x1d] & 1 ? XSDK_CULL_BACK : XSDK_CULL_NONE; r.front_clockwise = R[0x9b] & 1;      // 1: what runs with the clock on the screen is seen, the rest is not
    XsdkRasterState rs; xsdk_gpu_raster_state(&rs, &r); xsdk_gpu_set_raster(&rs);
    float p[4][4] = {{0, 1, 0, 1}, {0, 1, 0, mul}, {0, 0, 0, 0}, {1, 0, 0, 0}}; u32 at = 0;
    if (!s.clear) {
        if (tex) { u32 f = R[0xc9] & 7; bool a = R[0xc9] & 0x100; if (f == 0 || f > 4) p[0][0] = 1, p[0][1] = 0; else if (f == 3) p[0][1] = 0, p[0][2] = 1; else if (f == 4) p[0][1] = 1, p[0][2] = 1; else if (f == 1) p[0][1] = 0, p[0][2] = 1; else p[0][0] = 1, p[0][1] = 0; if (a && f != 1) { p[1][1] = 0; if (f == 3) p[1][2] = 1; else p[1][0] = 1; } if (R[0xc9] & 0x10000) p[0][3] = 2; }
        if (!s.through && R[0x1f] & 1) { u32 c = R[0xcf]; p[2][0] = (c & 255) / 255.f; p[2][1] = (c >> 8 & 255) / 255.f; p[2][2] = (c >> 16 & 255) / 255.f; p[2][3] = 1; }
        if (R[0x22] & 1) { u32 f = R[0xdb] & 7; float ref = R[0xdb] >> 8 & 255; if (f == 0) at = 1, p[3][0] = 0, p[3][1] = -1; else if (f >= 6) { ref += f == 6 ? .5f : -.5f; if (ref > 0) at = 1, p[3][0] = 255, p[3][1] = -ref; } else if (f == 4 || f == 5) at = 1, p[3][0] = -255, p[3][1] = ref + (f == 5 ? .5f : -.5f); else if (f == 3 && ref == 0) at = 1, p[3][0] = 255, p[3][1] = -.5f; }
    }
    g_at = at; xsdk_gpu_set_pixel_constants(VC_FRAG_PUSH, &p[0][0], 4);
}
static void mul43(float *o, const float *a, const float *b) { for (int r = 0; r < 4; r++) for (int c = 0; c < 3; c++) o[r * 3 + c] = a[r * 3] * b[c] + a[r * 3 + 1] * b[3 + c] + a[r * 3 + 2] * b[6 + c] + (r == 3 ? b[9 + c] : 0); }
static void eye(float v[][4]) {      // from a place in the thing drawn to the chip's own space; the part that stays from one thing to the next is kept
    static struct Same { float view[12], proj[16], sw, sh; u32 r[8]; } old; static float c[4][4]; const u32 *a = &R[0x42]; bool same = old.sw == SW && old.sh == SH && !memcmp(old.r, a, 24) && old.r[6] == R[0x4c] && old.r[7] == R[0x4d] && !memcmp(old.view, M_view, 48) && !memcmp(old.proj, M_proj, 64);
    if (!same) {
        old.sw = SW; old.sh = SH; memcpy(old.r, a, 24); old.r[6] = R[0x4c]; old.r[7] = R[0x4d]; memcpy(old.view, M_view, 48); memcpy(old.proj, M_proj, 64); float p[4][4]; for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) p[i][k] = M_view[k * 3] * M_proj[i] + M_view[k * 3 + 1] * M_proj[4 + i] + M_view[k * 3 + 2] * M_proj[8 + i] + (k == 3 ? M_proj[12 + i] : 0);
        float sx = f24(R[0x42]) / (SW / 2), sy = f24(R[0x43]) / (SH / 2), sz = f24(R[0x44]) / 65535, ox = (f24(R[0x45]) - (R[0x4c] & 0xffff) / 16.f) / (SW / 2) - 1, oy = (f24(R[0x46]) - (R[0x4d] & 0xffff) / 16.f) / (SH / 2) - 1, oz = f24(R[0x47]) / 65535;
        for (int k = 0; k < 4; k++) { c[0][k] = p[0][k] * sx + p[3][k] * ox; c[1][k] = -(p[1][k] * sy + p[3][k] * oy); c[2][k] = p[2][k] * sz + p[3][k] * oz; c[3][k] = p[3][k]; }
    }
    const float *w = M_world; for (int i = 0; i < 4; i++) { float x = c[i][0], y = c[i][1], z = c[i][2]; for (int k = 0; k < 4; k++) v[i][k] = x * w[k * 3] + y * w[k * 3 + 1] + z * w[k * 3 + 2]; v[i][3] += c[i][3]; }
}
static float g_bias, g_near;
static void transform(const State &s, float scale) {
    float v[7][4] = {}; if (s.through) { v[0][0] = 2 / SW; v[0][3] = -1; v[1][1] = -2 / SH; v[1][3] = 1; v[2][2] = 1 / 65535.f; v[3][3] = 1; v[4][3] = 1; }
    else {
        eye(v);
        float m[12]; mul43(m, M_world, M_view);
        if (R[0x1f] & 1) { float e = f24(R[0xcd]), q = f24(R[0xce]); for (int k = 0; k < 4; k++) v[4][k] = m[k * 3 + 2] * q; v[4][3] += e * q; } else v[4][3] = 1; v[5][2] = R[0x1c] & 1;
    }
    if (g_bias) for (int k = 0; k < 4; k++) v[2][k] += g_bias * v[3][k];
    v[2][3] += g_near;      // more of it close by, where the last bits of a place in the town weigh most
    if (SPL) { const Half h = s.through ? H_ : Half{}; for (int k = 0; k < 4; k++) { v[0][k] = v[0][k] * h.kx + v[3][k] * h.cx; v[1][k] = (v[1][k] * h.ky + v[3][k] * h.cy) * .5f + v[3][k] * (WHO_ ? -.5f : .5f); } }
    else if (s.through && g_signs) for (int k = 0; k < 4; k++) v[0][k] = v[0][k] * H_.kx + v[3][k] * H_.cx, v[1][k] = v[1][k] * H_.ky + v[3][k] * H_.cy;
    v[5][0] = -1.f / g_w; v[5][1] = 1.f / g_h; v[5][3] = scale; xsdk_gpu_set_vertex_constants(0, &v[0][0], 6);
}
static int g_prims, g_verts;
struct Fmt { u32 vt = ~0u, stride, tc, co, no, po, we, wn; }; static Fmt F_;
static void format(u32 vt) {
    if (F_.vt == vt) return; F_.vt = vt; u32 o = 0, al = 1; auto put = [&](u32 sz, u32 n) { o = (o + sz - 1) & ~(sz - 1); u32 q = o; o += sz * n; al = std::max(al, sz); return q; }; static const u32 s3[4] = {0, 1, 2, 4};
    F_.wn = (vt >> 14 & 7) + 1; F_.we = vt >> 9 & 3 ? put(s3[vt >> 9 & 3], F_.wn) : 0; if (!(vt >> 9 & 3)) F_.wn = 0; F_.tc = vt & 3 ? put(s3[vt & 3], 2) : 0; u32 c = vt >> 2 & 7; F_.co = c ? put(c == 7 ? 4 : 2, 1) : 0; F_.no = vt >> 5 & 3 ? put(s3[vt >> 5 & 3], 3) : 0; F_.po = put(s3[vt >> 7 & 3 ? vt >> 7 & 3 : 1], 3); F_.stride = (o + al - 1) & ~(al - 1);
}
static inline float comp(u32 a, u32 t, u32 i) { return t == 1 ? (s8)L8(a + i) / 128.f : t == 2 ? (s16)L16(a + i * 2) / 32768.f : LF(a + i * 4); }
static inline u32 abgr(u32 v, u32 f) { u32 c = c16(v, f); return c32(c); }
struct Light { bool on; float d[3], amb[3], dif[3]; }; static Light g_li[4]; static float g_mat[4][3], g_amb[4], g_ama;
static void lights() { auto col = [](u32 v, float *o) { for (int i = 0; i < 3; i++) o[i] = (v >> i * 8 & 255) / 255.f; }; for (int l = 0; l < 4; l++) { g_li[l].on = R[0x18 + l] & 1; if (!g_li[l].on) continue; float x = f24(R[0x63 + l * 3]), y = f24(R[0x64 + l * 3]), z = f24(R[0x65 + l * 3]), n = sqrtf(x * x + y * y + z * z) + 1e-9f; g_li[l].d[0] = x / n; g_li[l].d[1] = y / n; g_li[l].d[2] = z / n; col(R[0x8f + l * 3], g_li[l].amb); col(R[0x90 + l * 3], g_li[l].dif); } col(R[0x54], g_mat[0]); col(R[0x55], g_mat[1]); col(R[0x56], g_mat[2]); col(R[0x5c], g_amb); g_amb[3] = (R[0x5d] & 255) / 255.f; g_ama = (R[0x58] & 255) / 255.f; }
// what each of the chip's registers has a say in
static struct Groups { u8 k[256]; Groups() { memset(k, 0, sizeof k); auto on = [&](u8 g, std::initializer_list<int> l) { for (int i : l) k[i] |= g; }; on(D_TEX, {0xa0, 0xa8, 0xb8, 0xc2, 0xc3, 0xb0, 0xb1, 0xc5, 0x1e}); on(D_SAM, {0xc6, 0xc7}); on(D_FIX, {0x21, 0xdf, 0xe0, 0xe1, 0xe8, 0xe9, 0xd3, 0x23, 0xe7, 0xde, 0x24, 0xdc, 0xdd, 0x1d, 0x9b, 0x22, 0xdb, 0xc9, 0x1f, 0xcf}); on(D_SCI, {0xd4, 0xd5}); on(D_XF, {0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x4c, 0x4d, 0xcd, 0xce, 0x1c, 0x1f}); on(D_UV, {0x48, 0x49, 0x4a, 0x4b}); on(D_LIT, {0x17, 0x18, 0x19, 0x1a, 0x1b, 0x51, 0x53, 0x54, 0x55, 0x56, 0x58, 0x5c, 0x5d}); for (int i = 0x63; i <= 0x9a; i++) k[i] |= i < 0x6f || i >= 0x8f ? D_LIT : 0; } } G_;
enum { COPY = 0x178000 };      // where the game's picture goes shrunk to the PSP's screen
// vertices in whole numbers: copied, and put in place and lit by the graphics chip
static inline u32 lit16(u32 v, u32 f) { if (f == 1) return (v & 31) << 3 | (v >> 2 & 7) | (v & 0x3e0) << 6 | (v & 0x380) << 1 | (v & 0x7c00) << 9 | (v & 0x7000) << 4 | (v & 0x8000 ? 0xff000000u : 0); if (f == 2) return ((v & 15) | (v & 0xf0) << 4 | (v & 0xf00) << 8 | (v & 0xf000) << 12) * 17; return 0xff000000 | (v & 31) << 3 | (v >> 2 & 7) | (v & 0x7e0) << 5 | (v & 0x600) >> 1 | (v & 0xf800) << 8 | (v & 0xe000) << 3; }
template <u32 T, u32 C, u32 P_> static void small_(volatile u32 *m, u32 va, u32 ia, u32 idx, u32 n, u32 matc, u32 cf) {
    u32 st = F_.stride, tc = F_.tc, co = F_.co, po = F_.po; for (u32 i = 0; i < n; i++, m += 4) {
        if (!(i & 7)) __builtin_prefetch((void *)(uintptr_t)(va + i * st + 384)); u32 a = va + (idx ? idx == 1 ? L8(ia + i) : L16(ia + i * 2) : i) * st, q = a + po; if (P_ == 2) m[0] = L16(q) | L16(q + 2) << 16, m[1] = L16(q + 4) | 0x10000; else m[0] = ((u32)(s8)L8(q) & 0xffff) | (u32)(s8)L8(q + 1) << 16, m[1] = ((u32)(s8)L8(q + 2) & 0xffff) | 0x10000;
        m[2] = C == 0 ? matc : C == 1 ? lit16(L16(a + co), cf) : L32(a + co); q = a + tc; m[3] = T == 0 ? 0 : T == 1 ? L8(q) | L8(q + 1) << 16 : L16(q) | L16(q + 2) << 16; }
}
static void small(volatile u32 *m, u32 va, u32 ia, u32 idx, u32 n, u32 tt, u32 ct, u32 pt, u32 matc) {
    u32 c = ct == 0 ? 0 : ct == 7 ? 2 : 1, cf = ct - 4;
#define S3(T, C) if (pt == 2) small_<T, C, 2>(m, va, ia, idx, n, matc, cf); else small_<T, C, 1>(m, va, ia, idx, n, matc, cf)
#define S2(T) if (c == 0) S3(T, 0); else if (c == 1) S3(T, 1); else S3(T, 2)
    if (tt == 0) { S2(0); } else if (tt == 1) { S2(1); } else { S2(2); }
}
static void things(volatile u32 *m, u32 va, u32 ia, u32 idx, u32 n, u32 tt, bool bones) {
    u32 st = F_.stride, tc = F_.tc, no = F_.no, po = F_.po, we = F_.we, wn = F_.wn; for (u32 i = 0; i < n; i++) {
        if (!(i & 7)) __builtin_prefetch((void *)(uintptr_t)(va + i * st + 384)); u32 a = va + (idx ? idx == 1 ? L8(ia + i) : L16(ia + i * 2) : i) * st, q = a + po; m[0] = L16(q) | L16(q + 2) << 16; m[1] = L16(q + 4) | 0x10000; q = a + no; m[2] = L8(q) | L8(q + 1) << 8 | L8(q + 2) << 16; q = a + tc; m[3] = tt == 0 ? 0 : tt == 1 ? L8(q) | L8(q + 1) << 16 : L16(q) | L16(q + 2) << 16; m += 4;
        if (bones) { u32 w[2] = {}; q = a + we; for (u32 k = 0; k < wn; k++) w[k >> 2] |= L8(q + k) << (k & 3) * 8; m[0] = w[0]; m[1] = w[1]; m += 2; } }
}
#ifndef __XSDK__
std::map<u64, std::pair<int, u64>> g_vts;
void vts_out() { for (auto &e : g_vts) LOG("vt %06x lit %d map %d type %d small %d clear %d: %d draws %llu vertices", (u32)e.first, (int)(e.first >> 32 & 1), (int)(e.first >> 33 & 3), (int)(e.first >> 36 & 7), (int)(e.first >> 40 & 1), (int)(e.first >> 41 & 1), e.second.first, (unsigned long long)e.second.second); }
#endif
static float g_uvfar;
// Shapes that stay as they are: unpacked once and kept where the graphics chip reads them. One is kept after its data has
// been the same for eight pictures; a few of its words are looked at each time then, and all of them now and then.
typedef float V4 __attribute__((vector_size(16))); struct Part { V4 mid, half; }; struct Kept { Block b; u32 sum = 0, quick = 0, seen = 0; u8 same = 0, state = 0; std::vector<Part> parts; }; static Kept *g_kin; static std::unordered_map<u64, Kept> g_kept; static u32 g_kept_bytes; int g_kept_hits; enum { KEPT_MAX = 40 << 20 };
// The chip lets a triangle go that reaches from before the eye to behind it, or far to the side: the ground close by, a wall one stands beside, the paint upon them. Those are cut here first.
enum { SIDE = 8, PART = 24 };      // looked at in parts of so many triangles: the few at the edge are cut, the others go as they are
enum { INSIDE, ACROSS, OUTSIDE };
static float g_side = SIDE;
// the low six: beyond what may be sent; the next four: beyond the screen itself, where nothing is seen
static inline u32 beyond(const float *q) { float w = q[3], f = g_side * w; u32 o = 0; if (w < .02f) o |= 1; if (q[2] > w * .99999f) o |= 2; if (q[0] > w) { o |= 64; if (q[0] > f) o |= 4; } if (q[0] < -w) { o |= 128; if (q[0] < -f) o |= 8; } if (q[1] > w) { o |= 256; if (q[1] > f) o |= 16; } if (q[1] < -w) { o |= 512; if (q[1] < -f) o |= 32; } return o; }
#ifdef __ALTIVEC__
static inline bool below(V4 v) { return __builtin_altivec_vcmpgtfp_p(1, (V4){0, 0, 0, 0}, v) ; }
#else
static inline bool below(V4 v) { return v[0] < 0 || v[1] < 0 || v[2] < 0 || v[3] < 0; }
#endif
// Six planes round what is seen and six round what may be sent, four at a time: a box is asked by its middle and by how far it reaches towards each
static V4 g_pl[3][4], g_ab[3][3]; static float g_eye[4][4]; static bool g_eye_old = true;
static void planes() {
    memset(g_eye, 0, sizeof g_eye); eye(g_eye); const auto &v = g_eye; alignas(16) float p[3][4][4]; for (int k = 0; k < 4; k++) { float x = v[0][k], y = v[1][k], z = v[2][k], w = v[3][k], f = g_side * w; float *a = p[0][k], *b = p[1][k], *c = p[2][k]; a[0] = w - x; a[1] = w + x; a[2] = w - y; a[3] = w + y; b[0] = b[2] = b[3] = w - (k == 3 ? .02f : 0); b[1] = w * .99999f - z; c[0] = f - x; c[1] = f + x; c[2] = f - y; c[3] = f + y; }
    alignas(16) float q[3][3][4]; for (int g = 0; g < 3; g++) for (int k = 0; k < 3; k++) for (int j = 0; j < 4; j++) q[g][k][j] = fabsf(p[g][k][j]);
    memcpy(g_pl, p, sizeof p); memcpy(g_ab, q, sizeof q);
}
static inline int reach(const Part &b) {
    const V4 m = b.mid, h = b.half; typedef int I4 __attribute__((vector_size(16))); const V4 mx = __builtin_shuffle(m, (I4){0, 0, 0, 0}), my = __builtin_shuffle(m, (I4){1, 1, 1, 1}), mz = __builtin_shuffle(m, (I4){2, 2, 2, 2}), hx = __builtin_shuffle(h, (I4){0, 0, 0, 0}), hy = __builtin_shuffle(h, (I4){1, 1, 1, 1}), hz = __builtin_shuffle(h, (I4){2, 2, 2, 2});
#define D_(g) (g_pl[g][0] * mx + g_pl[g][1] * my + g_pl[g][2] * mz + g_pl[g][3])
#define R_(g) (g_ab[g][0] * hx + g_ab[g][1] * hy + g_ab[g][2] * hz)
    if (below(D_(0) + R_(0))) return OUTSIDE; V4 d = D_(1), r = R_(1); if (below(d + r)) return OUTSIDE; return below(d - r) || below(D_(2) - R_(2)) ? ACROSS : INSIDE;
}
static void bound(Part &b, u32 va, u32 ia, u32 idx, u32 from, u32 to, u32 pt) {
    float l[4] = {}, h[4] = {}; if (pt == 2) { int lo[3] = {32767, 32767, 32767}, hi[3] = {-32768, -32768, -32768}; for (u32 i = from; i < to; i++) { u32 q = va + (idx ? idx == 1 ? L8(ia + i) : L16(ia + i * 2) : i) * F_.stride + F_.po; for (int k = 0; k < 3; k++) { int x = (s16)L16(q + k * 2); if (x < lo[k]) lo[k] = x; if (x > hi[k]) hi[k] = x; } } for (int k = 0; k < 3; k++) l[k] = lo[k] / 32768.f, h[k] = hi[k] / 32768.f; }
    else { for (int k = 0; k < 3; k++) l[k] = 1e30f, h[k] = -1e30f; for (u32 i = from; i < to; i++) { u32 q = va + (idx ? idx == 1 ? L8(ia + i) : L16(ia + i * 2) : i) * F_.stride + F_.po; for (int k = 0; k < 3; k++) { float x = comp(q, pt, k); if (x < l[k]) l[k] = x; if (x > h[k]) h[k] = x; } } }
    alignas(16) float m[4], e[4]; for (int k = 0; k < 4; k++) m[k] = (l[k] + h[k]) * .5f, e[k] = (h[k] - l[k]) * .5f; memcpy(&b.mid, m, 16); memcpy(&b.half, e, 16);
}
struct Run { u32 from, n; }; static std::vector<Run> g_good, g_edge; static bool g_second;      // vertices; what is cut goes in a second round
static void sort_out(std::vector<Part> &parts, u32 va, u32 ia, u32 idx, u32 n, u32 pt, u32 type) {
    u32 step = type == 3 ? PART * 3 : PART, more = type == 3 ? 0 : 2, last = type == 3 ? n / 3 * 3 : n > 2 ? n - 2 : 0; if (type == 5) step = last = n, more = 0; g_good.clear(); g_edge.clear(); if (!last) return; if (parts.empty()) { Part all; bound(all, va, ia, idx, 0, n, pt); parts.push_back(all); }
    int whole = reach(parts[0]); if (whole == OUTSIDE) return; if (whole == INSIDE) { g_good.push_back({0, last + more}); return; } if (parts.size() < 2) { for (u32 i = 0; i < last; i += step) { Part b; bound(b, va, ia, idx, i, std::min(i + step + more, n), pt); parts.push_back(b); } }
    u32 k = 1; for (u32 i = 0; i < last; i += step, k++) { int r = reach(parts[k]); if (r == OUTSIDE) continue; auto &l = r == INSIDE ? g_good : g_edge; u32 e = std::min(i + step, last) + more; if (!l.empty() && l.back().from + l.back().n == i + more) l.back().n = e - l.back().from; else l.push_back({i, e - i}); }
}
static u32 kept_find(u32 va, u32 n, u32 vt, u32 matc, u32 bytes, volatile u32 **m, Kept **out) {
    u32 len = (va + n * F_.stride + 3 & ~3u) - (va & ~3u); u64 key = (u64)va << 32 | (n << 16 ^ vt * 0x9e3779b1u ^ matc * 31); auto i = g_kept.find(key); if (i == g_kept.end()) { if (g_kept.size() > 20000) return 0; i = g_kept.emplace(key, Kept()).first; }
    Kept &k = i->second; g_kin = &k; if (k.seen == g_frame && !k.state) return 0; bool first = k.seen != g_frame; k.seen = g_frame; const u32 *p = (const u32 *)(uintptr_t)(va & ~3u); u32 w = len / 4;
    u32 q = 0; for (u32 j = 0; j < 6; j++) q = (q ^ p[(u64)w * (j * 2 + 1) / 12]) * 0x01000193, q ^= q >> 13;
    if (k.state && q == k.quick) { if (!first || ((g_frame ^ va >> 6) & 63)) { g_kept_hits++; *m = nullptr; return k.b.addr(); } }
    u32 s = 0x811c9dc5; for (u32 j = 0; j < w; j++) s = (s ^ p[j]) * 0x01000193; s ^= s >> 15; if (k.state && q == k.quick && s == k.sum) { *m = nullptr; return k.b.addr(); }
    if (s != k.sum || q != k.quick) { k.sum = s; k.quick = q; k.same = 0; k.parts.clear(); if (k.state) { g_kept_bytes -= k.b.size; later(k.b); k.state = 0; } return 0; }
    if (++k.same < 8 || g_kept_bytes > KEPT_MAX) return 0; k.b = galloc(bytes, 256); if (k.b.chunk < 0) { k.same = 0; return 0; } g_kept_bytes += k.b.size; k.state = 1; *m = k.b.mem(); *out = &k; return k.b.addr();
}
static void kept_purge() { if (g_frame % 30 != 15) return; u32 age = g_kept_bytes > KEPT_MAX * 3 / 4 ? 60 : 600; for (auto i = g_kept.begin(); i != g_kept.end(); ) if (g_frame - i->second.seen > (i->second.state ? age : 60)) { if (i->second.state) { g_kept_bytes -= i->second.b.size; later(i->second.b); } i = g_kept.erase(i); } else ++i; }
// Where the game's flat signs go on a half twice as wide as the screen they were made for: to the side they belong to, a little larger than half their size
extern volatile int g_lobby;
static Half place(u32 va, u32 ia, u32 idx, u32 n) {
    if (!g_menu_on && !g_signs) return {}; float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, q[4]; bool c = !g_menu_on && cut(q); u32 pt = R[0x12] >> 7 & 3;
    if (c) x0 = q[0], y0 = q[1], x1 = q[2], y1 = q[3]; else { for (u32 i = 0; i < n; i++) { u32 q = va + (idx ? idx == 1 ? L8(ia + i) : L16(ia + i * 2) : i) * F_.stride + F_.po; float x = pt == 3 ? LF(q) : (s16)L16(q), y = pt == 3 ? LF(q + 4) : (s16)L16(q + 2); x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } x0 /= SW, x1 /= SW, y0 /= SH, y1 /= SH; }
    if (!g_menu_on && y1 - y0 > .35f) {      // the sight of a rifle: four quarters that meet in the middle, and black around them
        auto mid = [](float a, float b) { return fabsf(a - .5f) < .006f || fabsf(b - .5f) < .006f; }; bool quarter = n == 4 && x1 - x0 > .3f && mid(x0, x1) && mid(y0, y1), side = n == 4 && y1 - y0 > .85f && x1 - x0 < .12f;
        if (quarter || side) { Half h; if (SPL) { h.kx = .5f; if (side) { float w = x1 - x0; h.kx = (.25f + w / 2) / w; h.cx = x0 < .5f ? h.kx - 1 : 1 - h.kx; } } return h; }
    }
    if (!SPL) {      // the whole screen: the signs were made for a small one held in the hand; each goes to its own corner, two thirds as large and a little further in
        if (g_menu_on || g_lobby || x1 - x0 > .8f || y1 - y0 > .8f) return {}; const float K = .67f, T = .78f, IX = .035f, IT = .03f, IB = .035f; Half h; float m = x0 + x1 - 1;
        if (x0 > .55f && x1 > .7f && y1 < .62f) h = {K, K, 1 - K - IX, 1 - K - IT}; else if (x1 < .3f && y0 > .55f) h = {K, K, K - 1 + IX, K - 1 + IB}; else if (x0 < .12f && x1 < .68f && y1 < .55f) h = {K, K, K - 1 + IX, 1 - K - IT}; else if (x0 > .4f && x1 > .8f && y0 > .6f) h = {K, K, 1 - K - IX, K - 1 + IB};
        else if (y0 > .62f && fabsf(m) < .15f) h = {T, T, m * (1 - T), T - 1 + IB}; return h;
    }
    if (x1 - x0 > .85f && y1 - y0 > .85f) return {}; float K = 1; Half h; h.kx = K / 2; h.ky = K; if (g_menu_on) return h; bool side = true;
    if (x1 - x0 > .85f) h.kx = 1; else if ((x1 < .62f && x0 < .2f) || x1 < .3f) h.cx = K / 2 - 1 + .02f; else if ((x0 > .42f && x1 > .8f) || x0 > .7f) h.cx = 1 - K / 2 - .02f; else { float m = x0 + x1 - 1; h.cx = m * (1 - K / 2); side = fabsf(m) < .12f; }
    float v = 1 - (y0 + y1); h.cy = !side ? v * (1 - K) : v > 0 ? 1 - K - .03f : K - 1 + .03f; return h;
}
// A man's own shadow (rt/shade.cpp): what has just been drawn of him, once more, laid along the light onto the ground under him
static struct Shade { bool on; float n[3], d, k, eye[3]; } g_shade;
static void shade_at(u32 a) { g_shade.on = a != 0; if (a) for (int i = 0; i < 8; i++) (&g_shade.n[0])[i] = LF(a + i * 4); }
static void shade(const State &s, float scale, u32 type, u32 out) {
    float L[3] = {.34f, .26f, .9f}, best = .05f; for (auto &l : g_li) if (l.on) { float b = l.dif[0] + l.dif[1] + l.dif[2]; if (l.d[2] > .1f && b > best) best = b, memcpy(L, l.d, 12); } { float h = sqrtf(L[0] * L[0] + L[1] * L[1]), z = L[2]; if (h > z * 1.1f) { float q = z * 1.1f / h; L[0] *= q; L[1] *= q; } }

    const float *n = g_shade.n; float nl = n[0] * L[0] + n[1] * L[1] + n[2] * L[2]; if (nl < .1f) return; float D = g_shade.d; for (int k = 0; k < 3; k++) { float e = 0; for (int j = 0; j < 3; j++) e -= M_view[9 + j] * M_view[k * 3 + j]; D -= n[k] * (e - g_shade.eye[k]); }      // the chip's world begins elsewhere than the game's: the eye tells by how much
    float S[12], keep[12], w[12]; for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) S[i * 3 + k] = (i == k) - (i < 3 ? n[i] : D) * L[k] / nl;
    memcpy(keep, M_world, 48); mul43(w, keep, S); memcpy(M_world, w, 48); g_bias = (R[0xde] & 7) >= 6 ? 2e-5f : -2e-5f; transform(s, scale); g_bias = 0; memcpy(M_world, keep, 48);
    XsdkBlend b = {}; float k[4] = {1 - g_shade.k, 1 - g_shade.k, 1 - g_shade.k, 1}; b.color_source = b.alpha_source = XSDK_BLEND_ZERO; b.color_dest = XSDK_BLEND_CONSTANT_COLOR; b.alpha_dest = XSDK_BLEND_ONE; b.write_mask = 7; XsdkBlendState bs; xsdk_gpu_blend_state(&bs, &b); xsdk_gpu_set_blend(&bs); xsdk_gpu_set_blend_constants(k);
    XsdkDepthStencil d = {}; d.depth_test = true; d.depth_compare = cmp(R[0xde]); d.stencil_test = true; d.stencil_compare = XSDK_COMPARE_EQUAL; d.stencil_read_mask = d.stencil_write_mask = 0x40; d.stencil_reference = 0x40; d.stencil_reference = 0; d.stencil_pass = XSDK_STENCIL_INVERT; XsdkDepthStencilState ds; xsdk_gpu_depth_stencil_state(&ds, &d); exact(ds); xsdk_gpu_set_depth_stencil(&ds);
    XsdkRaster r = {}; r.cull = XSDK_CULL_NONE; XsdkRasterState rs; xsdk_gpu_raster_state(&rs, &r); xsdk_gpu_set_raster(&rs); static const u32 P[3] = {XSDK_PRIMITIVE_TRIANGLE_LIST, XSDK_PRIMITIVE_TRIANGLE_STRIP, XSDK_PRIMITIVE_TRIANGLE_FAN}; xsdk_gpu_draw(P[type - 3], out); g_dirty |= D_XF | D_FIX;
}
static void prim(u32 d) {
    u32 type = d >> 16 & 7, n = d & 0xffff, vt = R[0x12]; State s; s.through = vt >> 23 & 1; s.clear = R[0xd3] & 1; format(vt); u32 idx = vt >> 11 & 3, first = g_va; u32 va = g_va, ia = g_ia; if (idx) g_ia += n * (idx == 1 ? 1 : 2); else g_va += n * F_.stride; if (!n || !va || type == 7 || g_dumb) return;
    u32 fb = R[0x9c] & 0x1fffff;
#ifndef __XSDK__
    { static int df = getenv("DF") ? atoi(getenv("DF")) : -1; static double dt = getenv("DFT") ? atof(getenv("DFT")) : 0; static int dn; if ((int)g_frame == df || (dt && plat_ns() / 1e9 > dt && dn++ < 2500)) { std::string o; char b[200]; for (u32 i = 0; i < std::min(n, 4u); i++) { u32 a = va + (idx ? idx == 1 ? L8(ia + i) : L16(ia + i * 2) : i) * F_.stride; if (vt >> 23 & 1 && (vt >> 7 & 3) == 2) snprintf(b, 200, " (%d,%d,%d uv %d,%d)", (s16)L16(a + F_.po), (s16)L16(a + F_.po + 2), L16(a + F_.po + 4), vt & 3 ? (s16)L16(a + F_.tc) : 0, vt & 3 ? (s16)L16(a + F_.tc + 2) : 0); else if ((vt >> 7 & 3) == 3) snprintf(b, 200, " (%g,%g,%g)", LF(a + F_.po), LF(a + F_.po + 4), LF(a + F_.po + 8)); else snprintf(b, 200, " (%d,%d,%d)", (s16)L16(a + F_.po), (s16)L16(a + F_.po + 2), (s16)L16(a + F_.po + 4)); o += b; } LOG("P fb %06x type %u n %u vt %06x tex %d %02x%06x f%d %dx%d clut %x tf %x bl %d %06x %06x %06x at %d %06x z %d%d %x st %d %x %x clr %x light %d mu %x amb %x mat %x,%x sc %x %x cull %d map %x%s", fb, type, n, vt, R[0x1e] & 1, R[0xa8] >> 16, R[0xa0], R[0xc3], 1 << (R[0xb8] & 15), 1 << (R[0xb8] >> 8 & 15), R[0xc5], R[0xc9], R[0x21], R[0xdf], R[0xe0], R[0xe1], R[0x22], R[0xdb], R[0x23], !(R[0xe7] & 1), R[0xde], R[0x24], R[0xdc], R[0xdd], R[0xd3], R[0x17], R[0x53], R[0x5c], R[0x55], R[0x56], R[0xd4], R[0xd5], R[0x1d], R[0xc0], o.c_str()); } }
#endif
    if (fb == COPY) return;      // the copy to the screen, which present() is
    if (R[0xd2] != 3) { g_missing++;
#ifndef __XSDK__
        if (getenv("MISS")) { static u32 m; if (!(m++ & 255)) LOG("missing: drawn in format %u into %06x, type %u n %u", R[0xd2] & 0xffffff, fb, type, n); }
#endif
        return; }
    if (s.clear && !idx) { float w = R[0xd5] & 1023, h = R[0xd5] >> 10 & 1023; if (w >= 256 && h >= 128 && (w != SW || h != SH)) { SW = w; SH = h; g_dirty |= D_SCI | D_XF; LOGV("the game draws %gx%g", w, h); } }
#ifndef __XSDK__
    { static const bool bare = getenv("NOHUD"); if (bare && g_signs) return; }
#endif
    begin(); g_prims++; g_verts += n; bool tex = !s.clear && R[0x1e] & 1 && vt & 3; static Tex *t; static bool was_tex; if (g_dirty & D_TEX || tex != was_tex) { was_tex = tex; Tex *nt = tex ? texture() : &g_white; g_dirty &= ~D_TEX; if (nt != t) g_dirty |= D_SAM; t = nt; } bool spr = type == 6; u32 out = spr ? n / 2 * 6 : n; if (!out || !t) return;
    u32 tt = vt & 3, ct = vt >> 2 & 7, nt = vt >> 5 & 3, pt = vt >> 7 & 3, wt = vt >> 9 & 3; bool lit = !s.through && !s.clear && R[0x17] & 1, thr = s.through; u32 matc = (R[0x55] & 0xffffff) | R[0x58] << 24; u32 mapm = thr ? 0 : R[0xc0] & 3; static bool lights_old = true; if (g_dirty & D_LIT) lights_old = true; if ((lit || mapm == 2) && lights_old) lights(), lights_old = false;
    int kind = V_ANY; if (!spr && !thr && !mapm && tt < 3 && pt) { if (!wt && pt < 3 && (!lit || !nt)) kind = V_CITY; else if (lit && nt == 1 && pt == 2 && (!ct || !(R[0x53] & 3)) && wt < 2) kind = wt ? V_BONES : V_THING; }
#ifndef __XSDK__
    { static int only = getenv("ONLYK") ? atoi(getenv("ONLYK")) : 0; static double from = getenv("ONLYT") ? atof(getenv("ONLYT")) : 0; if (only && plat_ns() / 1e9 > from) { extern void mock_clear() __attribute__((weak)); static u32 fr; if (g_frame != fr) fr = g_frame, mock_clear(); if (kind != only || s.clear) return; } }
    { static int no = getenv("NOK") ? atoi(getenv("NOK")) : 0; if (no >> kind & 1) kind = 0; if (no >> 4) g_dirty |= no >> 4 & ~D_TEX; }
#endif
    static const u32 size[V_KINDS] = {NV, 16, 16, 24}; u32 vb = size[kind]; volatile u32 *m = nullptr; Kept *kept = nullptr; g_kin = nullptr; u32 at = kind && !idx && n >= 8 && !g_second ? kept_find(va, n, vt, ct ? 0 : matc, out * vb, &m, &kept) : 0; bool have = at && !m;
    if (g_dirty & D_XF) g_eye_old = true; const auto &eyes = g_eye; bool cut_ = false, runs = false; if (g_second) cut_ = true; else if (!thr && !s.clear && !wt && !mapm && type >= 3 && type <= 5 && kind <= V_CITY && n >= 3) {
        static std::vector<Part> once; std::vector<Part> *p = &once; if (g_kin && (g_kin->state || g_kin->same > 2)) p = &g_kin->parts; else once.clear();
        if (g_eye_old) planes(), g_eye_old = false; sort_out(*p, va, ia, idx, n, pt, type); cut_ = !(g_edge.empty() && g_good.size() == 1 && g_good[0].n >= n - (type == 3 ? n % 3 : 0)); if (cut_ && kind != V_CITY && !g_good.empty()) g_good.clear(), g_edge.assign(1, Run{0, n}); }
#ifndef __XSDK__
    { static const float no = getenv("NOCUT") ? atof(getenv("NOCUT")) : 0; if (no && !g_second && fmodf(plat_ns() / 1e9f, no * 2) < no) cut_ = false; static u32 all, some, vs, es; all++; some += cut_; vs += g_second ? 0 : n; if (cut_ && !g_second) for (auto &r : g_edge) es += r.n; if (all % 20000 == 0) LOG("cut by us: %u of %u draws, %u of %u vertices", some, all, es, vs), all = some = vs = es = 0; }
#endif
    if (cut_ && !g_second) {      // what lies whole within reach first
        if (g_good.empty()) { if (kept) { small(m, va, ia, idx, n, tt, ct, pt, matc); __sync_synchronize(); xsdk_gpu_invalidate(kept->b.addr(), kept->b.size); } if (g_edge.empty()) return; g_second = true; g_va = va; g_ia = ia; prim(d); g_second = false; return; }
        cut_ = false; runs = true;
    }
    if (cut_) kind = V_ANY, vb = NV, have = false; else if (!at && !(at = ring(out * vb, &m))) return;
#ifndef __XSDK__
    { static bool on = getenv("VTST"); if (on) { auto &q = g_vts[(u64)vt | (u64)lit << 32 | (u64)mapm << 33 | (u64)type << 36 | (u64)(kind != 0) << 40 | (u64)s.clear << 41]; q.first++; q.second += n; } }
#endif
    if (have) ; else if (kind == V_CITY) small(m, va, ia, idx, n, tt, ct, pt, matc); else if (kind) things(m, va, ia, idx, n, tt, kind == V_BONES); else {
    float us = thr ? 1.f / t->w : f24(R[0x48]), vs = thr ? 1.f / t->h : f24(R[0x49]), uo = thr ? 0 : f24(R[0x4a]), vo = thr ? 0 : f24(R[0x4b]);
    g_uvfar = 0; float bw[8][12]; if (wt) for (u32 b = 0; b < F_.wn; b++) memcpy(bw[b], M_bone + b * 12, 48);
    struct Vx { float p[3]; u32 c; float u, v; }; auto get = [&](u32 i, Vx &o) {
        u32 a = va + (idx ? idx == 1 ? L8(ia + i) : L16(ia + i * 2) : i) * F_.stride; o.u = o.v = 0; o.c = matc; float nn[3] = {0, 0, 1};
        if (tt) { u32 q = a + F_.tc; if (thr) { if (tt == 3) o.u = LF(q), o.v = LF(q + 4); else if (tt == 2) o.u = L16(q), o.v = L16(q + 2); else o.u = L8(q), o.v = L8(q + 1); } else if (tt == 1) o.u = L8(q) / 128.f, o.v = L8(q + 1) / 128.f; else if (tt == 2) o.u = L16(q) / 32768.f, o.v = L16(q + 2) / 32768.f; else o.u = LF(q), o.v = LF(q + 4); o.u = o.u * us + uo; o.v = o.v * vs + vo; if (o.u > g_uvfar) g_uvfar = o.u; if (o.v > g_uvfar) g_uvfar = o.v; }
        if (ct) { u32 q = a + F_.co; o.c = ct == 7 ? L32(q) : abgr(L16(q), ct - 4); }
        u32 q = a + F_.po; if (thr) { if (pt == 3) o.p[0] = LF(q), o.p[1] = LF(q + 4), o.p[2] = LF(q + 8); else o.p[0] = (s16)L16(q), o.p[1] = (s16)L16(q + 2), o.p[2] = L16(q + 4); } else for (int k = 0; k < 3; k++) o.p[k] = comp(q, pt, k);
        if (nt && (lit || mapm)) for (int k = 0; k < 3; k++) nn[k] = comp(a + F_.no, nt, k);
        if (wt) { float p[3] = {}, r[3] = {}; for (u32 b = 0; b < F_.wn; b++) { u32 wq = a + F_.we; float w = wt == 1 ? L8(wq + b) / 128.f : wt == 2 ? L16(wq + b * 2) / 32768.f : LF(wq + b * 4); if (w == 0) continue; const float *z = bw[b]; for (int k = 0; k < 3; k++) { p[k] += w * (o.p[0] * z[k] + o.p[1] * z[3 + k] + o.p[2] * z[6 + k] + z[9 + k]); r[k] += w * (nn[0] * z[k] + nn[1] * z[3 + k] + nn[2] * z[6 + k]); } } memcpy(o.p, p, 12); memcpy(nn, r, 12); }
        if (lit || mapm == 2) { float w[3]; for (int k = 0; k < 3; k++) w[k] = nn[0] * M_world[k] + nn[1] * M_world[3 + k] + nn[2] * M_world[6 + k]; float l = 1 / (sqrtf(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]) + 1e-9f); if (R[0x51] & 1) l = -l; for (float &x : w) x *= l;
            if (mapm == 2) { u32 a0 = R[0xc1] & 3, a1 = R[0xc1] >> 8 & 3; auto dir = [&](u32 k) { float x = f24(R[0x63 + k * 3]), y = f24(R[0x64 + k * 3]), z = f24(R[0x65 + k * 3]), n = sqrtf(x * x + y * y + z * z); return n > 0 ? (x * w[0] + y * w[1] + z * w[2]) / n : w[2]; }; o.u = (1 + dir(a0)) * .5f; o.v = (1 + dir(a1)) * .5f; }
            if (lit) { u32 mu = R[0x53]; float A[3], D[3], e[3]; for (int k = 0; k < 3; k++) { float vc = (o.c >> k * 8 & 255) / 255.f; A[k] = ct && mu & 1 ? vc : g_mat[1][k]; D[k] = ct && mu & 2 ? vc : g_mat[2][k]; e[k] = g_mat[0][k] + g_amb[k] * A[k]; } float al = (ct && mu & 1 ? (o.c >> 24) / 255.f : g_ama) * g_amb[3]; for (auto &L : g_li) if (L.on) { float q = std::max(0.f, w[0] * L.d[0] + w[1] * L.d[1] + w[2] * L.d[2]); for (int k = 0; k < 3; k++) e[k] += L.amb[k] * A[k] + L.dif[k] * D[k] * q; } u32 c = (u32)(std::min(1.f, al) * 255) << 24; for (int k = 0; k < 3; k++) c |= (u32)(std::min(1.f, e[k]) * 255) << k * 8; o.c = c; } }
        if (mapm == 1) { const float *z = M_tgen; float q[3]; u32 pm = R[0xc0] >> 8 & 3; if (pm == 0) q[0] = o.p[0], q[1] = o.p[1], q[2] = o.p[2]; else if (pm == 1) q[0] = o.u, q[1] = o.v, q[2] = 0; else q[0] = nn[0], q[1] = nn[1], q[2] = nn[2]; float x = q[0] * z[0] + q[1] * z[3] + q[2] * z[6] + z[9], y = q[0] * z[1] + q[1] * z[4] + q[2] * z[7] + z[10], w = q[0] * z[2] + q[1] * z[5] + q[2] * z[8] + z[11]; if (w != 0) x /= w, y /= w; o.u = x; o.v = y; }
    };
    auto emit = [&](const Vx &o) { m[0] = F2U(o.p[0]); m[1] = F2U(o.p[1]); m[2] = F2U(o.p[2]); m[3] = o.c; m[4] = F2U(o.u); m[5] = F2U(o.v); m += 6; };
    bool letters_ = thr && tex && t->w == 256 && (t->h == 256 || t->h == LETTERS_H) && (R[0xc3] & 15) == 4;      // a letter does not take in the edges of its neighbours
    if (spr) { for (u32 i = 0; i + 1 < n; i += 2) { Vx a, b, q; get(i, a); get(i + 1, b); a.c = b.c; a.p[2] = b.p[2]; if (letters_) { float du = .5f / t->w, dv = .5f / t->h; if (b.u < a.u) du = -du; if (b.v < a.v) dv = -dv; a.u += du; b.u -= du; a.v += dv; b.v -= dv; } Vx c1 = b, c2 = b; c1.p[0] = a.p[0]; c1.u = a.u; c2.p[1] = a.p[1]; c2.v = a.v; if (thr && ((b.p[0] < a.p[0]) != (b.p[1] < a.p[1]))) std::swap(c1.u, c2.u), std::swap(c1.v, c2.v), c1.u = b.u, c1.v = a.v, c2.u = a.u, c2.v = b.v; emit(a); emit(c1); emit(c2); emit(c2); emit(c1); emit(b); } }
    else if (cut_) {
        static std::vector<Vx> in, res; static std::vector<std::array<float, 4>> q; static std::vector<u8> far_; static std::vector<s64> raw; res.clear(); const bool plain = pt == 2 && !lit && tt < 3 && (!ct || ct == 5 || ct == 7);      // whole numbers first and floats after: each the way the processor likes it
        struct Cv { float q[4]; Vx v; }; auto dist = [](const float *q, int pl) { return pl == 0 ? q[3] - .02f : pl == 1 ? q[3] * .99999f - q[2] : pl == 2 ? g_side * q[3] - q[0] : pl == 3 ? g_side * q[3] + q[0] : pl == 4 ? g_side * q[3] - q[1] : g_side * q[3] + q[1]; };
        auto tri = [&](u32 a, u32 b, u32 c) {
            u32 x = far_[a], y = far_[b], z = far_[c]; if (x & y & z) return; u32 id[3] = {a, b, c}, bad = (x | y | z) & 63; if (!bad) { for (u32 j : id) res.push_back(in[j]); return; }
            Cv poly[2][12]; int np = 3, w = 0; for (int j = 0; j < 3; j++) memcpy(poly[0][j].q, q[id[j]].data(), 16), poly[0][j].v = in[id[j]];
            for (int pl = 0; pl < 6 && np >= 3; pl++) { if (!(bad >> pl & 1)) continue; int m2 = 0; Cv *P = poly[w], *O = poly[!w]; for (int j = 0; j < np; j++) { const Cv &A = P[j], &B = P[(j + 1) % np]; float da = dist(A.q, pl), db = dist(B.q, pl); if (da >= 0) O[m2++] = A; if ((da >= 0) != (db >= 0)) { float t = da / (da - db); Cv &C = O[m2++]; for (int r = 0; r < 4; r++) C.q[r] = A.q[r] + (B.q[r] - A.q[r]) * t; for (int r = 0; r < 3; r++) C.v.p[r] = A.v.p[r] + (B.v.p[r] - A.v.p[r]) * t; C.v.u = A.v.u + (B.v.u - A.v.u) * t; C.v.v = A.v.v + (B.v.v - A.v.v) * t; u32 cc = 0; for (int r = 0; r < 4; r++) { float x = A.v.c >> r * 8 & 255, y = B.v.c >> r * 8 & 255; cc |= (u32)(x + (y - x) * t + .5f) << r * 8; } C.v.c = cc; } } np = m2; w = !w; }
            for (int j = 1; j + 1 < np; j++) res.push_back(poly[w][0].v), res.push_back(poly[w][j].v), res.push_back(poly[w][j + 1].v);
        };
        for (auto &e : g_edge) {
            u32 c = e.n, f = e.from; if (in.size() < c) in.resize(c), q.resize(c), far_.resize(c), raw.resize(c * 5);
            if (plain) { s64 *w = raw.data(); for (u32 i = 0; i < c; i++, w += 5) { u32 a = va + (idx ? idx == 1 ? L8(ia + f + i) : L16(ia + (f + i) * 2) : f + i) * F_.stride, p = a + F_.po, u = a + F_.tc; w[0] = (s16)L16(p); w[1] = (s16)L16(p + 2); w[2] = (s16)L16(p + 4); if (tt == 1) w[3] = L8(u), w[4] = L8(u + 1); else if (tt) w[3] = L16(u), w[4] = L16(u + 2); else w[3] = w[4] = 0; in[i].c = !ct ? matc : ct == 7 ? L32(a + F_.co) : lit16(L16(a + F_.co), 1); }
                const float k = tt == 1 ? 1 / 128.f : 1 / 32768.f, uk = us * k, vk = vs * k; w = raw.data(); for (u32 i = 0; i < c; i++, w += 5) { Vx &o = in[i]; o.p[0] = (float)w[0] * (1 / 32768.f); o.p[1] = (float)w[1] * (1 / 32768.f); o.p[2] = (float)w[2] * (1 / 32768.f); o.u = tt ? (float)w[3] * uk + uo : 0; o.v = tt ? (float)w[4] * vk + vo : 0; } }
            else for (u32 i = 0; i < c; i++) get(f + i, in[i]);
            for (u32 i = 0; i < c; i++) { for (int r = 0; r < 4; r++) q[i][r] = eyes[r][0] * in[i].p[0] + eyes[r][1] * in[i].p[1] + eyes[r][2] * in[i].p[2] + eyes[r][3]; far_[i] = beyond(q[i].data()); }
            if (type == 3) for (u32 i = 0; i + 2 < c; i += 3) tri(i, i + 1, i + 2); else if (type == 4) for (u32 i = 0; i + 2 < c; i++) (f + i) & 1 ? tri(i + 1, i, i + 2) : tri(i, i + 1, i + 2); else for (u32 i = 1; i + 1 < c; i++) tri(0, i, i + 1);
        }
        if (res.empty() || !(at = ring(res.size() * NV, &m))) return; static_assert(sizeof(Vx) == NV, ""); { const u64 *w = (const u64 *)res.data(); volatile u64 *to = (volatile u64 *)m; for (size_t i = 0; i < res.size() * 3; i++) to[i] = w[i]; } out = res.size(); type = 3;
    }
    else { Vx o; for (u32 i = 0; i < n; i++) { get(i, o); emit(o); } }
    }
    if (kept && !have) __sync_synchronize(), xsdk_gpu_invalidate(kept->b.addr(), kept->b.size);
    (void)first;
    if (s.through) { Half h; if (!s.clear) h = place(va, ia, idx, n); if (memcmp(&h, &H_, sizeof h)) H_ = h, g_dirty |= D_XF | D_SCI; }
    // only what has changed since the last draw
    static u32 was_fix; u32 fx = s.through | s.clear << 1 | tex << 2; if (g_dirty & D_FIX || fx != was_fix) { was_fix = fx; fixed(s, tex); } if (g_dirty & D_SCI) scissor();
    static const XsdkShader *const V[V_KINDS] = {&g_vs, &g_vss, &g_vsl, &g_vsk}; static const XsdkBuiltShader *const B[V_KINDS] = {&vc_vert, &vcs_vert, &vcl_vert, &vck_vert}; static int was_light;
    if (kind != g_vkind || (int)g_at != g_pkind) { xsdk_gpu_set_shaders(V[kind], &g_ps[g_at]); if (kind != g_vkind) xsdk_built_shader_set_literals(B[kind]); if ((int)g_at != g_pkind) xsdk_built_shader_set_literals(kPs[g_at]); if (kind != g_vkind) g_dirty |= D_UV, was_light = 0;      /* a shader's own numbers lie where another's settings were */ g_vkind = kind; g_pkind = g_at; }
    static float was_scale; static bool was_thr; float scale = kind ? pt == 1 ? 1 / 128.f : 1 / 32768.f : 1; // What is painted on a wall or a street lies in the very plane of it. The game cuts what comes near the eye into pieces of its own, and those come out a hair before or behind: the paint a hair nearer, or it goes in and out of sight
    static float was_bias;
#ifndef __XSDK__
    static const bool nob = getenv("NOBIAS");
#else
    const bool nob = false;
#endif
    const float bias = !nob && !thr && R[0x21] & 1 && (kind == V_CITY || cut_ || (vt & 0xffffff) == 0x19f) ? ((R[0xde] & 7) >= 6 ? 1e-5f : -1e-5f) : 0;
    if (g_dirty & D_XF || scale != was_scale || thr != was_thr || bias != was_bias) g_bias = bias, g_near = bias * 200, transform(s, scale), g_bias = g_near = 0, was_scale = scale, was_thr = thr, was_bias = bias;
    static u32 was_tt; if (!kind) { if (g_dirty & (D_LIT | D_XF)) was_light = 0; if (g_dirty & D_UV) was_tt = ~0u; }
    if (kind) {
        if (g_dirty & D_UV || tt != was_tt) { was_tt = tt; float q = tt == 1 ? 1 / 128.f : 1 / 32768.f, u[4] = {f24(R[0x48]) * q, f24(R[0x49]) * q, f24(R[0x4a]), f24(R[0x4b])}; xsdk_gpu_set_vertex_constants(6, u, 1); }
        int key = kind == V_CITY ? lit ? 1 | (ct != 0) << 1 | (R[0x53] & 3) << 2 | 32 : 16 : 64;
        if (key != was_light || (key != 16 && g_dirty & (D_LIT | D_XF))) {
            was_light = key; if (key == 16) { static const float one[8] = {1, 1, 1, 1, 0, 0, 0, 0}; xsdk_gpu_set_vertex_constants(7, one, 2); }
            else if (kind == V_CITY) {      // no normals: one light for all of it
                float w[3] = {M_world[6], M_world[7], M_world[8]}, l = 1 / (sqrtf(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]) + 1e-9f); if (R[0x51] & 1) l = -l; for (float &x : w) x *= l; u32 mu = ct ? R[0x53] : 0; float o[8]; for (int k = 0; k < 3; k++) { float A = g_amb[k], D = 0; for (auto &L : g_li) if (L.on) A += L.amb[k], D += L.dif[k] * std::max(0.f, w[0] * L.d[0] + w[1] * L.d[1] + w[2] * L.d[2]); o[k] = (mu & 1 ? A : 0) + (mu & 2 ? D : 0); o[4 + k] = g_mat[0][k] + (mu & 1 ? 0 : A * g_mat[1][k]) + (mu & 2 ? 0 : D * g_mat[2][k]); } o[3] = mu & 1 ? g_amb[3] : 0; o[7] = mu & 1 ? 0 : g_ama * g_amb[3]; xsdk_gpu_set_vertex_constants(7, o, 2); }
            else {
                float o[10][4] = {}; float sg = R[0x51] & 1 ? -1.f : 1.f; for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) o[k][j] = M_world[j * 3 + k] * sg; for (int k = 0; k < 3; k++) { float A = g_amb[k]; for (int l = 0; l < 4; l++) if (g_li[l].on) { A += g_li[l].amb[k]; o[4 + k][l] = g_li[l].d[k]; o[7 + k][l] = g_li[l].dif[k] * g_mat[2][k]; } o[3][k] = g_mat[0][k] + A * g_mat[1][k]; } o[3][3] = g_ama * g_amb[3]; xsdk_gpu_set_vertex_constants(7, &o[0][0], 10); }
        }
        if (kind == V_BONES) { float o[24][4]; u32 nb = F_.wn; for (u32 b = 0; b < nb; b++) for (int k = 0; k < 3; k++) for (int j = 0; j < 4; j++) o[b * 3 + k][j] = M_bone[b * 12 + j * 3 + k]; for (u32 b = nb; b < 8; b++) memset(o[b * 3], 0, 48); xsdk_gpu_set_vertex_constants(17, &o[0][0], 24); }
    }
    static bool flat; { bool z = thr && g_uvfar < 1.002f; if (z != flat) flat = z, g_dirty |= D_SAM; }      // a flat picture's edge must not take in its other side
    if (g_dirty & D_SAM) { XsdkSampler sm = {}; u32 fl = R[0xc6], wr = R[0xc7]; sm.mag_filter = fl >> 8 & 1 ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT; sm.min_filter = fl & 1 ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT; sm.mip_filter = XSDK_FILTER_POINT; sm.level_count = 1; if (t->t.levels > 1) sm.mip_filter = XSDK_FILTER_LINEAR, sm.level_count = 0, sm.max_anisotropy = t->hdon ? 4 : 2; sm.address_u = flat || wr & 1 ? XSDK_ADDRESS_CLAMP : XSDK_ADDRESS_WRAP; sm.address_v = flat || wr >> 8 & 1 ? XSDK_ADDRESS_CLAMP : XSDK_ADDRESS_WRAP; XsdkSamplerState ss; xsdk_texture_sampler_state(&ss, &sm); xsdk_gpu_set_texture(0, &t->t, &ss); }
    g_dirty = 0; xsdk_gpu_set_vertices(0, at, out * vb); static const u32 P[7] = {XSDK_PRIMITIVE_POINT_LIST, XSDK_PRIMITIVE_LINE_LIST, XSDK_PRIMITIVE_LINE_STRIP, XSDK_PRIMITIVE_TRIANGLE_LIST, XSDK_PRIMITIVE_TRIANGLE_STRIP, XSDK_PRIMITIVE_TRIANGLE_FAN, XSDK_PRIMITIVE_TRIANGLE_LIST}; bool dim = g_shade.on && !thr && !s.clear && type >= 3 && type <= 5;
    if (!runs) { xsdk_gpu_draw(P[type], out); if (dim) shade(s, scale, type, out); return; }
    static std::vector<Run> good; good = g_good; for (auto &r : good) xsdk_gpu_set_vertices(0, at + r.from * vb, r.n * vb), xsdk_gpu_draw(P[type], r.n); if (dim) for (auto &r : good) xsdk_gpu_set_vertices(0, at + r.from * vb, r.n * vb), shade(s, scale, type, r.n);
    if (!g_edge.empty()) g_second = true, g_va = va, g_ia = ia, prim(d), g_second = false;
}
#include "over.inc"
// ---- lists
struct List { u32 id, at, stall, cb; int view; }; static std::list<List> g_lists; static volatile bool g_run; static pthread_mutex_t Q = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t g_go = PTHREAD_COND_INITIALIZER; static u32 g_nlist;
struct GeCb { u32 sf, sa, ff, fa; }; extern GeCb g_gecb[16]; int g_stats[4]; extern GeCb b_gecb[16] asm("b_g_gecb"); void b_irq_ge(u32, u32, u32) asm("b__Z6irq_gejjj"); void b_idle() asm("b__Z12ge_idle_wakev"); extern bool g_twin;      // the second program (twin.py)
static void execute(const List &l) {
    if (!l.at) { present(); return; }      // the menus draw straight to what is shown
    u32 pc = ga(l.at) & ~3u, base = 0, off = 0, id = 0, st[32], sp = 0; bool copy = false; u32 &wn = g_xn[0], &vn = g_xn[1], &pn = g_xn[2], &tn = g_xn[3], &bn = g_xn[4];
    for (u32 guard = 0; guard < 4000000; guard++) {
        u32 w = P32(pc), op = w >> 24, d = w & 0xffffff; pc += 4; auto A = [&](u32 v) { return ga((base | v) + off); };
        switch (op) {
        case 0x00: break; case 0x01: g_va = A(d); break; case 0x02: g_ia = A(d); break; case 0x10: base = (d & 0xf0000) << 8; break; case 0x13: off = d << 8; break; case 0x14: off = (pc - 4) & 0x0fffffff; break;
        case 0x04: if ((R[0x9c] & 0x1fffff) == COPY) copy = true; prim(d); break;
        case 0x08: pc = A(d) & ~3u; break; case 0x0a: if (sp < 32) st[sp++] = pc; pc = A(d) & ~3u; break; case 0x0b: if (sp) pc = st[--sp]; break;
        case 0x0e: { u32 beh = d >> 16; if (beh != 1 && beh != 3) LOGV("GE signal %x", d); break; } case 0x0f: id = d; break;
        case 0x0c: if (copy) present(); if (WHO_ && g_split) { if (l.cb < 16 && b_gecb[l.cb].ff) b_irq_ge(b_gecb[l.cb].ff, id & 0xffff, b_gecb[l.cb].fa); } else if (l.cb < 16 && g_gecb[l.cb].ff) irq_ge(g_gecb[l.cb].ff, id & 0xffff, g_gecb[l.cb].fa); return;
        case 0x2a: bn = d; break; case 0x2b: if (bn < 96) put24(&M_bone[bn], d); bn++; break; case 0x3a: wn = d; break; case 0x3b: if (wn < 12) put24(&M_world[wn], d); wn++; g_dirty |= D_XF; break; case 0x3c: vn = d; break; case 0x3d: if (vn < 12) put24(&M_view[vn], d); vn++; g_dirty |= D_XF; break; case 0x3e: pn = d; break; case 0x3f: if (pn < 16) put24(&M_proj[pn], d); pn++; g_dirty |= D_XF; break; case 0x40: tn = d; break; case 0x41: if (tn < 12) put24(&M_tgen[tn], d); tn++; break;
        case 0xc4: R[op] = d; ask_clut(d); break; case 0xf8: g_mark_a = d ? ga(d << 4) : 0; g_dirty |= D_TEX; break; case 0xf9: g_mark_n = d; break; case 0xfa: shade_at(d ? ga(d << 4) : 0); break; case 0xf7: g_shade.on = false; g_signs = true; g_dirty |= D_XF; if (!g_dumb && !SPL) glass(); break;      // rt/lamps.cpp
        case 0xea: { u32 sa = ga((R[0xb2] & 0xfffff0) | (R[0xb3] & 0xff0000) << 8), da = ga((R[0xb4] & 0xfffff0) | (R[0xb5] & 0xff0000) << 8), sw = R[0xb3] & 0x7ff, dw = R[0xb5] & 0x7ff, bp = d & 1 ? 4 : 2, sx = R[0xeb] & 1023, sy = R[0xeb] >> 10 & 1023, dx = R[0xec] & 1023, dy = R[0xec] >> 10 & 1023, tw = (R[0xee] & 1023) + 1, th = (R[0xee] >> 10 & 1023) + 1; static int k; if (k++ < 6) LOG("block copy %08x -> %08x, %ux%u", sa, da, tw, th); if (sa && da) for (u32 y = 0; y < th; y++) gcopy(da + ((dy + y) * dw + dx) * bp, sa + ((sy + y) * sw + sx) * bp, tw * bp); break; }
        case 0x05: case 0x06: { static int k; if (k++ < 3) LOG("curved surface %02x %06x", op, d); break; }
        default: if (R[op] != d) R[op] = d, g_dirty |= G_.k[op];
        }
    }
    LOG("list %08x never ends", l.at);
}
void gcopy(u32 d, u32 s, u32 n) { if (!((d | s | n) & 3)) memcpy((void *)(uintptr_t)d, (void *)(uintptr_t)s, n); else while (n--) S8(d++, L8(s++)); }
// The halves by turns: one's lists up to the end of its picture, then the other's, then both are shown. One that is long in coming is passed by.
static std::list<List> g_lists2; static volatile bool g_run2; u32 g_late[2];
static void two() {
    bool dumb = g_dumb; if (!dumb) begin(); g_half_in[0] = g_half_in[1] = false; int first = WHO_;
    for (int i = 0; i < 2; i++) {
        int k = i ? !first : first; if (k && !g_twin) continue; chip_to(k); g_signs = false; g_menu_on = L8(0x08bc9120 | g_top); auto &q = k ? g_lists2 : g_lists; volatile bool &run = k ? g_run2 : g_run; u64 until = plat_ns() + 200000000ull;
        while (!g_half_in[k]) {
            List l; pthread_mutex_lock(&Q); while (q.empty()) { run = false; pthread_mutex_unlock(&Q); k ? b_idle() : ge_idle_wake(); pthread_mutex_lock(&Q); if (!q.empty()) break; if (plat_ns() > until) { pthread_mutex_unlock(&Q); g_late[k]++; goto next; } struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); ts.tv_nsec += 8000000; if (ts.tv_nsec >= 1000000000) ts.tv_nsec -= 1000000000, ts.tv_sec++; pthread_cond_timedwait(&g_go, &Q, &ts); }
            run = true; l = q.front(); q.pop_front(); pthread_mutex_unlock(&Q); u64 t0 = plat_ns(); execute(l); g_ge_ns += plat_ns() - t0;
        }
        next:;
    }
    if (!dumb) ov_run(), present_(); g_dumb = g_mute || quiet();
}
static void *ge_main(void *) {
    plat_thread_started("ge", 0); g_dumb = g_mute || quiet(); if (!gfx_open(&g_w, &g_h)) fatal("no display"); R[0xe9] = 0;
    for (;;) {
        if (g_split) { SPL = true; two(); continue; }
        List l; pthread_mutex_lock(&Q); while (g_lists.empty() && !g_split) { g_run = false; pthread_mutex_unlock(&Q); ge_idle_wake(); pthread_mutex_lock(&Q); if (!g_lists.empty() || g_split) break; pthread_cond_wait(&g_go, &Q); } if (g_split) { pthread_mutex_unlock(&Q); continue; } g_run = true; l = g_lists.front(); g_lists.pop_front(); pthread_mutex_unlock(&Q); if (l.view >= 0) { bool h = l.view > 0; int w = l.view == 2; if (h != SPL || w != WHO_) { SPL = h; WHO_ = w; H_ = Half{}; g_dirty = ~0u; g_vkind = g_pkind = -1; g_signs = false; } } u64 t0 = plat_ns(); execute(l); g_ge_ns += plat_ns() - t0;
    }
}
void ge_start() { pthread_t t; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 512 << 10); pthread_create(&t, &a, ge_main, nullptr); }
u32 ge_enqueue(u32 l, u32 stall, u32 cb, u32, bool) { Lock q(Q); g_lists.push_back({++g_nlist, l, stall, cb, view_of(l)}); g_run = true; pthread_cond_signal(&g_go); return g_nlist; }
bool ge_busy() { Lock q(Q); return g_run || !g_lists.empty(); }
void ge_flip(u32 a, u32, u32) { if ((a & 0x1fffff) == COPY || !a) return; Lock q(Q); g_lists.push_back({0, 0, 0, 0, -1}); g_run = true; pthread_cond_signal(&g_go); }
u32 ge_enqueue2(u32 l, u32 stall, u32 cb, u32, bool) { Lock q(Q); g_lists2.push_back({++g_nlist, l, stall, cb}); g_run2 = true; pthread_cond_signal(&g_go); return g_nlist; }
bool ge_busy2() { Lock q(Q); return g_run2 || !g_lists2.empty(); }
void ge_flip2(u32 a, u32, u32) { if ((a & 0x1fffff) == COPY || !a) return; Lock q(Q); g_lists2.push_back({0, 0, 0, 0}); g_run2 = true; pthread_cond_signal(&g_go); }
void gx_log() { { static u32 f0; u32 f = std::max(1u, g_frame - f0); f0 = g_frame; LOG("a picture: %.2f ms of lists, %.2f of them waiting for the graphics chip; %d draws, %d vertices", (g_ge_ns - g_wait_ns) / 1e6 / f, g_wait_ns / 1e6 / f, g_prims / f, g_verts / f); g_ge_ns = g_wait_ns = 0; } LOG("%u frames shown; %d draws, %d vertices, %u textures made, %u KB of them, %d things missing; %d shapes kept (%u KB), used %d times; %d sharper pictures in, %d to come", g_presented, g_prims, g_verts, g_ntex, g_tex_bytes >> 10, g_missing, (int)g_kept.size(), g_kept_bytes >> 10, g_kept_hits, g_hd_up, g_hd_wait); g_prims = g_verts = g_kept_hits = 0; g_ntex = 0; g_missing = 0; }
u32 g_tex_kb() { return g_tex_bytes >> 10; }
