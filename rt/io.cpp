// Files: the disc becomes the folder game, the memory stick the folder save. Slow work is done by a thread of its own.
#include "rt.h"
#include "../gen/protos.h"
#include <algorithm>
#include <errno.h>
#include <sys/mman.h>
#include <unistd.h>
#include <dirent.h>
#include <list>
#include <map>
#include <sys/stat.h>
struct Fd { FILE *f = nullptr; bool whole = false; u64 base = 0; std::string name; u64 len = 0, pos = 0; bool pend = false; s64 res = 0; bool closing = false; };
static std::map<int, Fd *> g_fd; static int g_next = 3; static pthread_mutex_t F = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t g_more = PTHREAD_COND_INITIALIZER, g_done = PTHREAD_COND_INITIALIZER;
struct Job { Fd *f; u32 at, n; }; static std::list<Job> g_jobs; struct Dir { std::vector<std::string> n; size_t at; std::string p; }; static std::map<int, Dir> g_dir;
static std::string path(std::string p) {
    for (char &q : p) if (q == '\\') q = '/'; size_t i = p.find(':'); std::string d = i == std::string::npos ? "" : p.substr(0, i), r = i == std::string::npos ? p : p.substr(i + 1); while (!r.empty() && r[0] == '/') r.erase(0, 1);
    if (d.compare(0, 2, "ms") == 0) return save_dir() + r; std::string u; for (char q : r) u += toupper(q); return g_root + "game/" + u;
}
struct Ent { u32 lbn; u64 size; std::string n; }; static std::vector<Ent> g_disc;      // the disc's own numbering of its sectors, which the game reads by
static void disc() { if (!g_disc.empty()) return; FILE *f = fopen((g_root + "game/disc.idx").c_str(), "r"); if (!f) fatal("no disc.idx"); char b[300]; while (fgets(b, sizeof b, f)) { unsigned l, s; char n[256]; if (sscanf(b, "%u %u %255s", &l, &s, n) == 3) g_disc.push_back({l, s, g_root + "game/" + n}); } fclose(f); }
static u32 lbn_of(std::string p) { disc(); for (size_t i; (i = p.find("//")) != std::string::npos; ) p.erase(i, 1); for (auto &e : g_disc) if (e.n == p) return e.lbn; return 0; }
extern bool g_twin;
static u32 real_read(Fd *f, u32 at, u32 n);
// The city's files are read in pieces of a quarter of a megabyte that stay in memory: the disc is asked once for what lies together, and what is near is there before it is asked for
extern "C" void plat_sleep(uint32_t ms); u32 plat_spare_kb();      // what may be taken for this (xbox.cpp)
bool gfx_reading();
namespace { enum { PIECE = 256 << 10 }; struct Kept { u8 *p; u32 used; }; std::map<u64, Kept> g_kept; pthread_mutex_t K = PTHREAD_MUTEX_INITIALIZER; u32 g_tick, g_most, g_asked, g_missed; volatile u32 g_urgent; bool g_ahead; const Ent *g_near; volatile u32 g_near_at, g_last; volatile bool g_pre; u32 g_waited, g_longest;
u8 *piece_mem() { void *p = mmap(nullptr, PIECE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); return p == MAP_FAILED ? nullptr : (u8 *)p; }
bool piece_read(FILE *h, const Ent &e, u32 i, u8 *to) { u64 o = (u64)i * PIECE; size_t n = std::min<u64>(PIECE, e.size - o); fseek(h, o, SEEK_SET); return fread(to, 1, n, h) == n; }
Kept *piece(FILE *h, const Ent &e, u32 i, bool early) {      // with K held; the reading itself is done without it
    u64 k = (u64)e.lbn << 32 | i; auto q = g_kept.find(k); if (q != g_kept.end()) { q->second.used = ++g_tick; return &q->second; } if (early && g_kept.size() >= g_most) return nullptr; u8 *p = nullptr;
    if (g_kept.size() >= g_most) { auto old = g_kept.begin(); for (auto j = g_kept.begin(); j != g_kept.end(); ++j) if (j->second.used < old->second.used) old = j; p = old->second.p; g_kept.erase(old); } else if (!(p = piece_mem())) { g_most = std::max<u32>(8, g_kept.size()); LOG("the disc's memory ends at %u KB", g_most * (PIECE >> 10)); return nullptr; }
    pthread_mutex_unlock(&K); bool ok = piece_read(h, e, i, p); pthread_mutex_lock(&K); q = g_kept.find(k); if (!ok || q != g_kept.end()) { munmap(p, PIECE); return ok ? &q->second : nullptr; } return &(g_kept[k] = {p, early ? g_tick : ++g_tick});
}
void *ahead(void *) {      // fills what room there is, from where the game last read outwards
    plat_thread_started("pictures", 0); FILE *h = nullptr; const Ent *of = nullptr; u32 far_ = 0, near = 0; for (;;) {
        const Ent *e = g_near; if (!e || g_urgent || (far_ > 6 && gfx_reading())) { plat_sleep(3); continue; } if (g_pre && far_ > 80 && e == of) { plat_sleep(20); continue; } if (e != of) { if (h) fclose(h); h = fopen(e->n.c_str(), "rb"); of = e; if (!h) { g_near = nullptr; continue; } setvbuf(h, nullptr, _IONBF, 0); far_ = 0; near = g_near_at; } if ((u32)std::abs((int)(near - g_near_at)) > 6) near = g_near_at, far_ = 0;
        u32 n = (e->size + PIECE - 1) / PIECE; if (far_ > n) { plat_sleep(100); far_ = near == g_near_at ? n + 1 : 0; near = g_near_at; continue; } bool full = false; for (int s = 0; s < 2; s++) { s64 i = s ? (s64)near - far_ : (s64)near + far_; if (i < 0 || i >= n || (s && !far_)) continue; Lock l(K); if (g_kept.size() >= g_most && (far_ > 24 || g_pre)) { full = true; break; } piece(h, *e, i, far_ > 24); } if (full) { plat_sleep(200); continue; } far_++; plat_sleep(1); }
    return nullptr;
}
void ahead_on() { if (g_ahead) return; g_ahead = true; pthread_t t; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 128 << 10); pthread_create(&t, &a, ahead, nullptr); }
bool kept_read(FILE *h, const Ent &e, u64 o, u32 at, u32 n) {
    if (e.size < (30u << 20) || e.n.size() < 4 || e.n.compare(e.n.size() - 4, 4, ".IMG")) return false; if (!g_most) { g_most = plat_spare_kb() / (PIECE >> 10); LOG("the disc may take %u KB of memory", g_most * (PIECE >> 10)); } if (g_most < 16) return false;
    g_pre = false; u32 t0 = now_us() / 1000; __sync_fetch_and_add(&g_urgent, 1); bool ok = true; { Lock l(K); while (n && ok) { u32 i = o / PIECE, w = o % PIECE, k = std::min<u32>(n, PIECE - w); u32 had = g_kept.size(); (void)had; g_asked++; u64 key = (u64)e.lbn << 32 | i; if (!g_kept.count(key)) g_missed++; Kept *q = piece(h, e, i, false); if (!q) { ok = false; break; } to_guest(at, q->p + w, k); at += k; o += k; n -= k; if (e.size > (60u << 20)) g_near = &e, g_near_at = i; } }
    __sync_fetch_and_sub(&g_urgent, 1); g_last = now_us() / 1000; t0 = g_last - t0; g_waited += t0; if (t0 > g_longest) g_longest = t0; ahead_on();
    static u32 said; if (g_asked - said > 300) said = g_asked, LOG("the disc: %u pieces asked for, %u of them not there yet, %u KB kept; %u ms waited in all, %u the longest", g_asked, g_missed, (u32)g_kept.size() * (PIECE >> 10), g_waited, g_longest), g_longest = 0; return ok;
} }
bool disc_busy() { return g_urgent || (u32)(now_us() / 1000) - g_last < 25; }      // the game itself is reading: everyone else waits
void disc_first() {      // where a new story begins, fetched while the main menu is up
    if (g_near) return; disc(); if (!g_most) g_most = plat_spare_kb() / (PIECE >> 10), LOG("the disc may take %u KB of memory", g_most * (PIECE >> 10)); if (g_most < 200) return; for (auto &e : g_disc) if (e.n.size() > 10 && !e.n.compare(e.n.size() - 10, 10, "MAINLA.IMG")) { g_pre = true; g_near_at = 84144128 / PIECE; g_near = &e; ahead_on(); }
}
static u32 whole_read(Fd *f, u32 at, u32 n) {      // the disc from end to end, put together from the files
    static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; Lock l(m); struct Keep { FILE *f; u32 used; }; static std::map<u32, Keep> open; static u32 tick; u32 g = 0;      // the console holds 32 files open at most in all: here the last few read stay so
    while (n) {
        u32 s = f->pos / 2048; auto i = std::upper_bound(g_disc.begin(), g_disc.end(), s, [](u32 v, const Ent &e) { return v < e.lbn; }); if (i == g_disc.begin()) { gzero(at, n); f->pos += n; return g + n; } --i;
        u64 o = f->pos - i->lbn * 2048ull, end = (i->size + 2047) & ~2047ull; if (o >= end) { gzero(at, n); f->pos += n; return g + n; } u32 k = std::min<u64>(n, end - o), r = o < i->size ? std::min<u64>(k, i->size - o) : 0;
#ifndef __XSDK__
        if (getenv("DISCD")) { static std::map<std::string, u32> seen; u32 &t = seen[i->n]; u32 now = now_us() / 1000; static std::map<std::string, u64> last; u64 &w_ = last[i->n]; bool jump = i->n.find("MUSIC") != std::string::npos && (o > w_ + 500000 || o + 500000 < w_); w_ = o; if (!t || jump || (now | 1) - t > 4000) LOG("disc: %s at %llu", i->n.c_str() + g_root.size(), (unsigned long long)o); t = now | 1; }
#endif
        if (r) { auto k_ = open.find(i->lbn); if (k_ == open.end()) { if (open.size() >= (g_twin ? 5u : 8u)) { auto old = open.begin(); for (auto e = open.begin(); e != open.end(); ++e) if (e->second.used < old->second.used) old = e; fclose(old->second.f); open.erase(old); } FILE *nf = fopen(i->n.c_str(), "rb"); if (nf) setvbuf(nf, nullptr, _IONBF, 0); if (!nf) { LOG("cannot open %s for the disc, error %d", i->n.c_str(), errno); return g; } k_ = open.insert({i->lbn, {nf, 0}}).first; } k_->second.used = ++tick; FILE *h = k_->second.f; u32 got = r; if (!kept_read(h, *i, o, at, r)) { Fd q; q.f = h; q.len = i->size; q.pos = o; got = real_read(&q, at, r); q.f = nullptr; } if (got != r) { LOG("%s: %u bytes of %u at %llu, error %d", i->n.c_str(), got, r, (unsigned long long)o, errno); return g + got; } } if (k > r) gzero(at + r, k - r); at += k; n -= k; g += k; f->pos += k;
    } return g;
}
static u32 real_read(Fd *f, u32 at, u32 n) { if (f->whole) return whole_read(f, at, n); static u8 b[65536]; static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; Lock l(m); u32 g = 0; if (f->pos >= f->len) return 0; n = std::min<u64>(n, f->len - f->pos); fseek(f->f, f->base + f->pos, SEEK_SET); if (!GBE) { g = fread((void *)(uintptr_t)at, 1, n, f->f); f->pos += g; return g; } while (n) { u32 k = fread(b, 1, std::min<u32>(n, sizeof b), f->f); if (!k) break; to_guest(at, b, k); at += k; g += k; n -= k; } f->pos += g; return g; }
static void *worker(void *) { plat_thread_started("disc", 0); for (;;) { Job j; { Lock l(F); while (g_jobs.empty()) pthread_cond_wait(&g_more, &F); j = g_jobs.front(); g_jobs.pop_front(); } u32 r = real_read(j.f, j.at, j.n); Lock l(F); j.f->res = r; j.f->pend = false; pthread_cond_broadcast(&g_done); } }
static Fd *get(u32 i) { Lock l(F); auto k = g_fd.find(i); return k == g_fd.end() ? nullptr : k->second; }
static void settle(Fd *f) { Lock l(F); while (f->pend) pthread_cond_wait(&g_done, &F); }
static u32 open_(u32 name, u32 fl) {
    std::string n = gstr(name), p = path(n); u32 lb, ls; size_t q = n.find("sce_lbn"); u64 base = 0; bool raw = false; if (q != std::string::npos && sscanf(n.c_str() + q, "sce_lbn0x%x_size0x%x", &lb, &ls) == 2) { disc(); for (auto &e : g_disc) if (lb >= e.lbn && lb < e.lbn + (e.size + 2047) / 2048) { p = e.n; base = (lb - e.lbn) * 2048ull; raw = true; } if (!raw) { Fd *d = new Fd; d->whole = true; d->len = ls; d->pos = 0; d->base = lb * 2048ull; Lock l(F); int id = g_next++; g_fd[id] = d; d->res = id; LOG("the whole disc, %u KB", ls >> 10); return id; } } const char *m = fl & 2 ? (fl & 0x400 ? "wb+" : fl & 1 ? "rb+" : "wb") : "rb"; FILE *f = fopen(p.c_str(), m); if (!f && fl & 0x200) f = fopen(p.c_str(), "wb+");
    LOGV("open %s %x: %s", n.c_str(), fl, f ? "ok" : "missing"); if (!f) { LOG("no file %s", p.c_str()); return 0x80010002; } Fd *d = new Fd; d->f = f; d->name = n; fseek(f, 0, SEEK_END); d->len = ftell(f); fseek(f, 0, SEEK_SET); d->base = base; if (raw) d->len = ls; Lock l(F); int id = g_next++; g_fd[id] = d; d->res = id; return id;
}
HLE(sceIoOpen) { Away w; return open_(a0, a1); }
HLE(sceIoOpenAsync) { Away w; u32 r = open_(a0, a1); if ((s32)r < 0) { Lock l(F); int id = g_next++; Fd *d = new Fd; d->res = (s32)r; g_fd[id] = d; return id; } return r; }
static u32 close_(u32 i) { Fd *f = get(i); if (!f) return 0x80010009; settle(f); { Lock l(F); g_fd.erase(i); } if (f->f) fclose(f->f); delete f; return 0; }
HLE(sceIoClose) { Away w; return close_(a0); }
HLE(sceIoCloseAsync) { Fd *f = get(a0); if (!f) return 0x80010009; settle(f); f->closing = true; f->res = 0; return 0; }
HLE(sceIoRead) { Fd *f = get(a0); if (!f || (!f->f && !f->whole)) return 0x80010009; Away w; settle(f); return real_read(f, a1, a2); }
HLE(sceIoReadAsync) { static bool on; Fd *f = get(a0); if (!f || (!f->f && !f->whole)) return 0x80010009; Lock l(F); if (!on) { on = true; pthread_t t; pthread_create(&t, nullptr, worker, nullptr); } f->pend = true; g_jobs.push_back({f, a1, a2}); pthread_cond_signal(&g_more); return 0; }
HLE(sceIoWrite) { if (a0 == 1 || a0 == 2) { std::string s(a2, 0); from_guest(&s[0], a1, a2); LOG("says: %s", s.c_str()); return a2; } Fd *f = get(a0); if (!f || (!f->f && !f->whole)) return 0x80010009; Away w; std::vector<u8> b(a2); from_guest(b.data(), a1, a2); fseek(f->f, f->base + f->pos, SEEK_SET); u32 n = fwrite(b.data(), 1, a2, f->f); f->pos += n; f->len = std::max(f->len, f->pos); return n; }
static s64 seek(Fd *f, s64 o, u32 w) { s64 p = o + (w == 1 ? (s64)f->pos : w == 2 ? (s64)f->len : 0); if (p < 0) return (s32)0x80010016; f->pos = p; return p; }
HLE(sceIoLseek) { Fd *f = get(a0); if (!f) return 0x80010009; settle(f); return seek(f, (s64)(a2 | (u64)a3 << 32), t0); }
HLE(sceIoLseekAsync) { Fd *f = get(a0); if (!f) return 0x80010009; settle(f); f->res = seek(f, (s64)(a2 | (u64)a3 << 32), t0); return 0; }
HLE(sceIoPollAsync) { Fd *f = get(a0); if (!f) return 0x80010009; bool p; { Lock l(F); p = f->pend; } if (p) return 1; if (a1) { S32(a1, (u32)f->res); S32(a1 + 4, (u64)f->res >> 32); } if (f->closing) close_(a0); return 0; }
OK(sceIoChangeAsyncPriority)
HLE(sceIoDevctl) {
    if (a1 == 0x02425818 && a2) { u32 q = L32(a2); if (q) { S32(q, 0x7800); S32(q + 4, 0x7000); S32(q + 8, 0x7000); S32(q + 12, 0x200); S32(q + 16, 0x40); } return 0; }      // how much room the memory stick has
    if (a1 == 0x02025806 || a1 == 0x02425823) { if (t0 && t1 >= 4) S32(t0, 1); return 0; }      // is there one: there is
    if (a1 == 0x02415821 || a1 == 0x02415822) return 0; LOG("devctl %s %x", gstr(a0).c_str(), a1); return 0; }
static void stat_(u32 at, u64 len, bool dir, const std::string &p) { gzero(at, 88); S32(at, dir ? 0x11ff : 0x21ff); S32(at + 4, dir ? 0x10 : 0x20); S32(at + 8, (u32)len); S32(at + 12, len >> 32); if (!dir) S32(at + 64, lbn_of(p)); }
HLE(sceIoGetstat) { Away w; std::string p = path(gstr(a0)); struct stat s; if (stat(p.c_str(), &s)) return 0x80010002; stat_(a1, s.st_size, S_ISDIR(s.st_mode), p); return 0; }
HLE(sceIoDopen) { Away w; std::string p = path(gstr(a0)); DIR *d = opendir(p.c_str()); if (!d) return 0x80010002; Dir q; q.at = 0; q.p = p; while (dirent *e = readdir(d)) if (e->d_name[0] != 0x2e) q.n.push_back(e->d_name); closedir(d); int id = g_next++; g_dir[id] = q; return id; }
HLE(sceIoDread) { auto i = g_dir.find(a0); if (i == g_dir.end()) return 0x80010009; Dir &d = i->second; if (d.at >= d.n.size()) return 0; std::string n = d.n[d.at++]; struct stat s = {}; stat((d.p + "/" + n).c_str(), &s); stat_(a1, s.st_size, S_ISDIR(s.st_mode), d.p + "/" + n); to_guest(a1 + 88, n.c_str(), n.size() + 1); return 1; }
HLE(sceIoDclose) { g_dir.erase(a0); return 0; }

// The city's pieces: the heap they are kept in takes all the memory that is left, as the game does when it is told that there is more than a PSP's
extern "C" void f_4887f14c(Ctx *c, u32 sp, u32 r4) { S8(0x48bb1d60 - 1836, 0); o_4887f14c(c, sp, r4); }
