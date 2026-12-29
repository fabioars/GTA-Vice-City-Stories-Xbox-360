// Sharper pictures from data/game/hd.lst and hd.dat, read as they are met and shown once here.
// hd.lst: "VHD1", keys, pictures; {palette, data, picture}; {w16 h16 dxt5:8 levels:8 0:16 sector:32 bytes:32}, big-endian.
bool g_hd_on = true;
struct HdKey { u32 pal, dat, tex; }; struct HdInfo { u16 w, h; u8 dxt5, levels; u32 at, n; };
struct Hd { XsdkTexture t{}; Block b; volatile int st = 0; int refs = 0; u32 seen = 0; bool first = false; std::vector<u16> buf; };      // 0 nothing, 1 being read, 2 read, 3 ready, 4 failed
static std::vector<HdKey> g_hk; static std::vector<HdInfo> g_hi; static std::vector<Hd> g_hd; static std::vector<u32> g_hq; static pthread_mutex_t g_hm = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t g_hc = PTHREAD_COND_INITIALIZER; int g_hd_wait, g_hd_up; static FILE *g_hf, *g_hf2;
static void hd_levels(u32 i, const u16 *p) { const HdInfo &d = g_hi[i]; u32 bs = d.dxt5 ? 8 : 4; for (u32 l = 0; l < g_hd[i].t.levels; l++) { u32 w = std::max(1u, (u32)d.w >> l), h = std::max(1u, (u32)d.h >> l), bw = (w + 3) / 4, bh = (h + 3) / 4; xsdk_texture_upload(&g_hd[i].t, l, p, bw * bs * 2); p += bw * bh * bs; } }
static u32 g_lampt[576];      // a vehicle's picture with its lamps on: vehicle * 8 + which (4 head, 0..3 none, tail, brake, reverse)
static u32 g_mark_a, g_mark_n; static std::unordered_map<u32, struct Tex> g_lamp;
static void *hd_main(void *) {
    plat_thread_started("pictures", 3); static std::vector<u16> buf;
    for (;;) {
        u32 i; { Lock l(g_hm); while (g_hq.empty()) pthread_cond_wait(&g_hc, &g_hm); static u32 at; size_t b = 0, lo = 0; bool on = false; for (size_t k = 0; k < g_hq.size(); k++) { u32 a = g_hi[g_hq[k]].at; if (a < g_hi[g_hq[lo]].at) lo = k; if (a >= at && (!on || a < g_hi[g_hq[b]].at)) b = k, on = true; } if (!on) b = lo; i = g_hq[b]; at = g_hi[i].at; g_hq[b] = g_hq.back(); g_hq.pop_back(); } for (int k = 0; k < 30 && disc_busy(); k++) plat_sleep(4);      // in the order they lie in, and after what the game itself is reading
        const HdInfo &d = g_hi[i]; buf.resize(d.n / 2 + 8);
        FILE *hf = d.at >> 31 ? g_hf2 : g_hf; bool ok = hf && !fseek(hf, (long)(d.at & 0x7fffffff) * 2048, SEEK_SET) && fread(buf.data(), 1, d.n, hf) == d.n;      // the map's in a file of their own
#ifdef __XSDK__
        if (ok) hd_levels(i, buf.data());
#else
        u16 one = 1; if (*(u8 *)&one) for (u16 &x : buf) x = x << 8 | x >> 8; g_hd[i].buf = buf;
#endif
        __sync_synchronize(); g_hd[i].st = ok ? 2 : 4;
    }
}
static void hd_open() {
    g_hf2 = fopen((g_root + "game/maps.dat").c_str(), "rb"); if (!g_hf2) LOG("no maps.dat"); else setvbuf(g_hf2, nullptr, _IONBF, 0);
    FILE *f = fopen((g_root + "game/hd.lst").c_str(), "rb"); if (!f) { LOG("no hd.lst"); return; } setvbuf(f, nullptr, _IONBF, 0); g_hf = fopen((g_root + "game/hd.dat").c_str(), "rb"); if (!g_hf) { LOG("no hd.dat"); fclose(f); return; } setvbuf(g_hf, nullptr, _IONBF, 0); fseek(f, 0, SEEK_END); std::vector<u8> b(ftell(f)); fseek(f, 0, SEEK_SET); bool ok = fread(b.data(), 1, b.size(), f) == b.size(); fclose(f); if (!ok || b.size() < 12 || memcmp(b.data(), "VHD1", 4)) { LOG("bad hd.lst"); return; }
    u32 nk = be(&b[4]), nt = be(&b[8]); if (12 + (u64)nk * 12 + (u64)nt * 16 > b.size()) { LOG("short hd.lst"); return; } const u8 *q = &b[12]; for (u32 i = 0; i < nk; i++, q += 12) g_hk.push_back({be(q), be(q + 4), be(q + 8)}); for (u32 i = 0; i < nt; i++, q += 16) g_hi.push_back({(u16)(be(q) >> 16), (u16)be(q), q[4], q[5], be(q + 8), be(q + 12)}); g_hd.resize(nt); if (q + 4 + 576 * 4 <= b.data() + b.size() && !memcmp(q, "LAMP", 4)) for (u32 i = 0; i < 576; i++) g_lampt[i] = be(q + 4 + i * 4);
    pthread_t t; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 128 << 10); pthread_create(&t, &a, hd_main, nullptr); LOG("%u sharper pictures", nt);
}
// The two hashes the list is keyed by (XXH32 and XXH64), over words, so either byte order gives the same.
static inline u32 rl(u32 v, int n) { return v << n | v >> (32 - n); } static inline u64 rq(u64 v, int n) { return v << n | v >> (64 - n); }
static u32 xx32(u32 a, u32 n, u32 seed) {
    const u32 A = 2654435761u, B = 2246822519u, C = 3266489917u, D = 668265263u, E = 374761393u; const u32 *p = (const u32 *)(uintptr_t)a, *e = p + n / 4; u32 h; if (n >= 16) { u32 v[4] = {seed + A + B, seed + B, seed, seed - A}; for (; p + 4 <= e; p += 4) for (int i = 0; i < 4; i++) v[i] = rl(v[i] + p[i] * B, 13) * A; h = rl(v[0], 1) + rl(v[1], 7) + rl(v[2], 12) + rl(v[3], 18); } else h = seed + E;
    h += n; for (; p < e; p++) h = rl(h + *p * C, 17) * D; h ^= h >> 15; h *= B; h ^= h >> 13; h *= C; return h ^ h >> 16;
}
static u64 xx64(u32 a, u32 n, u64 seed) {
    const u64 A = 11400714785074694791ull, B = 14029467366897019727ull, C = 1609587929392839161ull, D = 9650029242287828579ull, E = 2870177450012600261ull; const u32 *p = (const u32 *)(uintptr_t)a, *e = p + n / 4; auto g = [](const u32 *q) { return (u64)q[1] << 32 | q[0]; }; auto rnd = [&](u64 v, u64 x) { return rq(v + x * B, 31) * A; }; u64 h;
    if (n >= 32) { u64 v0 = seed + A + B, v1 = seed + B, v2 = seed, v3 = seed - A; for (; p + 8 <= e; p += 8) v0 = rnd(v0, g(p)), v1 = rnd(v1, g(p + 2)), v2 = rnd(v2, g(p + 4)), v3 = rnd(v3, g(p + 6)); h = rq(v0, 1) + rq(v1, 7) + rq(v2, 12) + rq(v3, 18); for (u64 v : {v0, v1, v2, v3}) h = (h ^ rnd(0, v)) * A + D; } else h = seed + E;
    h += n; for (; p + 2 <= e; p += 2) h = rq(h ^ rnd(0, g(p)), 27) * A + D; if (p < e) h = rq(h ^ (u64)*p * A, 23) * B + C; h ^= h >> 33; h *= B; h ^= h >> 29; h *= C; return h ^ h >> 32;
}
static bool hd_always(int i) { return i >= 0 && g_hi[i].at >> 31; }      // the port's own map, whatever the setting says
static int hd_find(u32 a, u32 f, u32 w, u32 h, u32 bw) {
    if (g_hk.empty()) return -1; u32 px = kBits[f], pal = (f >= 4 && f < 8 ? xx32(g_ca, g_cn, 0xC0108888) ^ (0xC5000000 | R[0xc5]) : 0) ^ (R[0xb8] & 0xf0f), dat = 0;
    if (bw <= w) dat = (u32)xx64(a, px * (bw * h + (w - bw)) / 8 & ~3u, 0xBACD7814); else for (u32 y = 0; y < h; y++) dat = dat * 11 ^ (u32)xx64(a + y * (px * bw / 8), px * w / 8, 0xBACD7814);
    size_t lo = 0, hi = g_hk.size(); while (lo < hi) { size_t m = (lo + hi) / 2; const HdKey &k = g_hk[m]; if (k.pal < pal || (k.pal == pal && k.dat < dat)) lo = m + 1; else hi = m; }
#ifndef __XSDK__
    if (getenv("HDLOG")) LOG("hd %08x %08x f%u %ux%u bw%u: %s", pal, dat, f, w, h, bw, lo < g_hk.size() && g_hk[lo].pal == pal && g_hk[lo].dat == dat ? "yes" : "no");
#endif
    if (lo < g_hk.size() && g_hk[lo].pal == pal && g_hk[lo].dat == dat && g_hi[g_hk[lo].tex].levels) return g_hk[lo].tex; return -1;
}
bool gfx_reading() { return g_hq.size() > 12; }      // those waiting to be read
static const XsdkTexture *hd_get(int i);
void gfx_first() {      // the pictures a new story begins with, fetched while the opening plays
    if (!g_hd_on || g_hd.empty()) return; FILE *f = fopen((g_root + "game/first.lst").c_str(), "rb"); if (!f) return; setvbuf(f, nullptr, _IONBF, 0); std::vector<u8> b(16384); b.resize(fread(b.data(), 1, b.size(), f)); fclose(f); u32 n = 0; for (size_t k = 0; k + 4 <= b.size(); k += 4) { u32 i = be(&b[k]); if (i < g_hd.size() && g_hi[i].levels) hd_get(i), g_hd[i].first = true, n++; } LOG("%u pictures asked for before they are needed", n);
}
// The picture once it is here; asks for it otherwise.
static const XsdkTexture *hd_get(int i) {
    Hd &h = g_hd[i]; const bool still = g_frame - h.seen <= 2; h.seen = g_frame; if (h.st == 3) return &h.t; if (h.st == 1 || h.st == 4) return nullptr;
    if (h.st == 2) {
        if (still && !hd_always(i) && P32(0x48bb1d60 - 1044)) return nullptr;      // in a scene nothing changes while it is being looked at: from the next shot on
        static u32 fr, n; if (fr != g_frame) fr = g_frame, n = 0; if (++n > (GBE ? 8 : 80)) return nullptr;
#ifndef __XSDK__
        hd_levels(i, h.buf.data()); h.buf = {};
#endif
        xsdk_gpu_invalidate(h.b.addr(), h.b.size); h.st = 3; g_hd_wait--; g_hd_up++; return &h.t; }
    if (g_tex_bytes > g_gpu_limit) return nullptr; const HdInfo &d = g_hi[i]; if (!NTOK(xsdk_texture_init(&h.t, d.dxt5 ? XSDK_FORMAT_DXT5 : XSDK_FORMAT_DXT1, d.w, d.h, d.levels, true))) { h.st = 4; return nullptr; }
    h.b = galloc(h.t.size_bytes, 4096); if (h.b.chunk < 0) return nullptr; xsdk_texture_attach(&h.t, h.b.mem()); g_tex_bytes += h.b.size; h.st = 1; g_hd_wait++; { Lock l(g_hm); g_hq.push_back(i); } pthread_cond_signal(&g_hc); return nullptr;
}
static void hd_purge(bool tight) { for (Hd &h : g_hd) if ((tight || !h.first || g_frame - h.seen > 20000) && h.st >= 2 && h.b.chunk >= 0 && !h.refs && g_frame - h.seen > (tight ? 45u : g_tex_bytes < g_gpu_limit / 2 ? 7200u : 900u)) { if (h.st == 2) g_hd_wait--; g_tex_bytes -= h.b.size; later(h.b); h.st = 0; } }
static Tex *lamp() { u32 i = g_mark_n < 576 ? g_lampt[g_mark_n] : 0; if (!i || i >= g_hi.size()) return nullptr; const XsdkTexture *x = hd_get(i); if (!x) return nullptr; Tex &l = g_lamp[i]; l.t = *x; l.w = g_hi[i].w; l.h = g_hi[i].h; l.ok = l.hdon = true; return &l; }
