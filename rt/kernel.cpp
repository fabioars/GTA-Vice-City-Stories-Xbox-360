// The PSP's kernel: one processor shared by priority, though every thread here is one of the host's. Only the thread that
// holds the processor runs; it changes hands inside system calls, as it would when an interrupt had woken a more urgent one.
#include "rt.h"
#include <algorithm>
#include <list>
#include <map>
#include <stdlib.h>
#include <time.h>
#include <signal.h>
enum St { DORMANT, READY, RUN, WAIT };
enum Why { W_NONE, W_SLEEP, W_DELAY, W_SEMA, W_FLAG, W_VBL, W_END, W_FPL, W_AWAY, W_GE, W_IRQ };
struct Cb { u32 fn, arg; int count; u32 note; int thread; };
struct Th { int id; std::string name; u32 entry, stack, size, attr; int prio, init; St st = DORMANT; pthread_t h; pthread_cond_t cv; Ctx c{}; Why why = W_NONE; int on = 0; u64 until = 0, order = 0; u32 res = 0; int wakeups = 0; u32 exit = 0, need = 0, mode = 0, out = 0; bool cb = false, host = false, dead = false, susp = false; u32 argn = 0, argp = 0; jmp_buf bye; };
struct Sema { std::string name; int n, max; }; struct Flag { std::string name; u32 bits, attr; }; struct Mem { std::string name; u32 at, size; }; struct Fpl { u32 at, size, n; std::vector<bool> used; int mem; };
static pthread_mutex_t K = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t g_tick; static int g_ids = 0x100; static Th *g_cur, *g_irq; static u64 g_seq = 1ull << 32, g_head = 1ull << 32; volatile u32 g_vcount;
static std::map<int, Th *> g_th; static std::map<int, Sema> g_se; static std::map<int, Flag> g_fl; static std::map<int, Mem> g_me; static std::map<int, Fpl> g_fp; static std::map<int, Cb> g_cb;
struct Irq { u32 fn, a, b, d = 0, e = 0, f = 0; }; static std::list<Irq> g_irqs; static std::map<u32, std::pair<u32, u32>> g_sub; static std::map<u32, bool> g_subon;
void k_lock() { pthread_mutex_lock(&K); } void k_unlock() { pthread_mutex_unlock(&K); }
static u64 g_t0; u64 now_us() { return (plat_ns() - g_t0) / 1000; }
static Th *me() { return t_ctx ? (Th *)t_ctx->thread : nullptr; }
static Th *best() { Th *b = nullptr; for (auto &e : g_th) { Th *t = e.second; if (t->st == READY && !t->susp && (!b || t->prio < b->prio || (t->prio == b->prio && t->order < b->order))) b = t; } return b; }
static void give() { Th *b = best(); g_cur = b; if (b) { b->st = RUN; pthread_cond_signal(&b->cv); } }      // the processor is free: to the next
static void hold(Th *t) { while (g_cur != t) pthread_cond_wait(&t->cv, &K); }
static void ready(Th *t, u32 res) { if (t->st != WAIT) return; t->st = READY; t->res = res; t->why = W_NONE; t->until = 0; t->order = ++g_seq; if (!g_cur) give(); }
static void kick() { pthread_cond_signal(&g_tick); }
static void maybe_yield() { Th *t = me(); if (!t || g_cur != t) return; Th *b = best(); if (b && b->prio < t->prio) { t->st = READY; t->order = --g_head; give(); hold(t); } }
static u32 block(Why w, int on, u64 until) { Th *t = me(); t->why = w; t->on = on; t->until = until; t->st = WAIT; if (until) kick(); give(); hold(t); return t->res; }
struct KL { KL() { k_lock(); } ~KL() { maybe_yield(); k_unlock(); } };
Away::Away() { k_lock(); Th *t = me(); if (t && g_cur == t) { t->why = W_AWAY; t->until = 0; t->st = WAIT; give(); } k_unlock(); }
Away::~Away() { k_lock(); Th *t = me(); if (t) { ready(t, 0); if (!g_cur) give(); hold(t); } k_unlock(); }
void sleep_until(u64 us) { k_lock(); if (us > now_us()) block(W_DELAY, 0, us); k_unlock(); }
static bool match(Flag &f, u32 need, u32 mode) { return mode & 1 ? (f.bits & need) != 0 : (f.bits & need) == need; }
static void flag_take(Flag &f, u32 need, u32 mode) { if (mode & 0x20) f.bits &= ~need; else if (mode & 0x10) f.bits = 0; }
static std::vector<Th *> waiters(Why w, int on) { std::vector<Th *> v; for (auto &e : g_th) if (e.second->st == WAIT && e.second->why == w && e.second->on == on) v.push_back(e.second); std::sort(v.begin(), v.end(), [](Th *a, Th *b) { return a->order < b->order; }); return v; }
static void sema_wake(int id) { Sema &s = g_se[id]; for (Th *t : waiters(W_SEMA, id)) if ((int)t->need <= s.n) { s.n -= t->need; ready(t, 0); } }
static void flag_wake(int id) { Flag &f = g_fl[id]; for (Th *t : waiters(W_FLAG, id)) if (match(f, t->need, t->mode)) { if (t->out) S32(t->out, f.bits); flag_take(f, t->need, t->mode); ready(t, 0); } }
static void irq(u32 fn, u32 a, u32 b) { g_irqs.push_back({fn, a, b}); if (g_irq && g_irq->st == WAIT && g_irq->why == W_IRQ) ready(g_irq, 0); }
void irq5(u32 fn, u32 a, u32 b, u32 d, u32 e, u32 f) { k_lock(); g_irqs.push_back({fn, a, b, d, e, f}); if (g_irq && g_irq->st == WAIT && g_irq->why == W_IRQ) ready(g_irq, 0); k_unlock(); }
void irq_ge(u32 fn, u32 id, u32 arg) { k_lock(); irq(fn, id, arg); k_unlock(); }
void ge_idle_wake() { k_lock(); for (auto &e : g_th) if (e.second->st == WAIT && e.second->why == W_GE) ready(e.second, 0); k_unlock(); }
static void run_callbacks() {      // with the lock held
    Th *t = me(); for (;;) { Cb *x = nullptr; int id = 0; for (auto &e : g_cb) if (e.second.thread == t->id && e.second.count) { x = &e.second; id = e.first; break; } if (!x) return; u32 n = x->count, a = x->note, fn = x->fn, arg = x->arg; x->count = 0; k_unlock(); u32 r = gcall(&t->c, t->stack + 0x1000 < t->c.sp ? t->c.sp : t->stack + t->size - 256, fn, n, a, arg); k_lock(); if (r == 1) g_cb.erase(id); }
}
static void notify(int id, u32 arg) { auto i = g_cb.find(id); if (i == g_cb.end()) return; i->second.count++; i->second.note = arg; auto t = g_th.find(i->second.thread); if (t != g_th.end() && t->second->st == WAIT && t->second->cb && t->second->why == W_SLEEP) { t->second->mode = 1; ready(t->second, 0); } }
// ---- the clock: vertical blanks, sleepers
static void *ticker(void *) {
    plat_thread_started("clock", 0);
    u64 next = now_us(); int frac = 0; k_lock();
    for (;;) {
        u64 t = now_us(), w = next; for (auto &e : g_th) if (e.second->st == WAIT && e.second->until) { if (e.second->until <= t) ready(e.second, e.second->why == W_DELAY || e.second->why == W_VBL ? 0 : 0x800201A8); else w = std::min(w, e.second->until); }
        if (t >= next) { next += 16683; if (t > next + 100000) next = t + 16683; g_vcount++; for (auto &e : g_th) if (e.second->st == WAIT && e.second->why == W_VBL) ready(e.second, 0); for (auto &e : g_sub) if (e.first >> 8 == 30 && g_subon[e.first]) irq(e.second.first, e.first & 255, e.second.second); continue; }
        struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); u64 n = ts.tv_nsec + (w - t) * 1000ull + 1000; ts.tv_sec += n / 1000000000; ts.tv_nsec = n % 1000000000; pthread_cond_timedwait(&g_tick, &K, &ts);
    }
    (void)frac; return nullptr;
}
// ---- threads
static void leave(Th *t, u32 code) { t->exit = code; t->st = DORMANT; for (Th *w : waiters(W_END, t->id)) ready(w, code); }
static void *body(void *p) {
    Th *t = (Th *)p; t_ctx = &t->c; plat_thread_started(t->name.c_str(), t->prio); k_lock(); hold(t); k_unlock();
    if (!setjmp(t->bye)) {
        if (t == g_irq) for (;;) { k_lock(); while (g_irqs.empty()) block(W_IRQ, 0, 0); Irq i = g_irqs.front(); g_irqs.pop_front(); k_unlock(); gcall(&t->c, t->stack + t->size - 256, i.fn, i.a, i.b, i.d, i.e, i.f); }
        u32 sp = (t->stack + t->size - 256) & ~15u; u32 ap = 0; if (t->argn) { sp -= (t->argn + 15) & ~15u; for (u32 i = 0; i < t->argn; i++) S8(sp + i, L8(t->argp + i)); ap = sp; sp -= 64; }
        { u32 k = t->stack + t->size - 256; t->c.r[26] = k; gzero(k, 256); S32(k + 0xc0, t->id); S32(k + 0xc8, t->stack); S32(k + 0xf8, ~0u); S32(k + 0xfc, ~0u); }
        t->c.sp = sp; u32 r = GO(t->entry)(&t->c, sp, t->argn, ap, 0, 0); k_lock(); leave(t, r);
    } else k_lock();
    if (g_cur == t) give(); k_unlock(); return nullptr;
}
#define STK_TOP RAM_END
static u32 g_stk = STK_TOP; static std::multimap<u32, u32> g_stkfree;
static u32 stack_new(u32 n) { n = (n + 0xfff) & ~0xfffu; auto i = g_stkfree.lower_bound(n); if (i != g_stkfree.end() && i->first <= n * 2) { u32 a = i->second; g_stkfree.erase(i); return a; } if (g_stk - n < 0x4a000000u) fatal("no room for stacks"); return g_stk -= n; }
static int th_new(const std::string &n, u32 entry, int prio, u32 size, u32 attr) { Th *t = new Th; t->id = ++g_ids; t->name = n; t->entry = entry; t->prio = t->init = prio; t->size = (size + 0xfff) & ~0xfffu; t->attr = attr; t->stack = stack_new(t->size); t->c.thread = t; t->c.tid = t->id; pthread_cond_init(&t->cv, nullptr); g_th[t->id] = t; return t->id; }
static void th_start(Th *t, u32 n, u32 p) { t->argn = n; t->argp = p; t->prio = t->init; t->st = READY; t->order = ++g_seq; t->wakeups = 0; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 512 << 10); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); if (pthread_create(&t->h, &a, body, t)) fatal("no thread"); if (!g_cur) give(); }
HLE(sceKernelCreateThread) { KL l; int id = th_new(gstr(a0), a1, a2, a3, t0); LOG("thread %d %s at %08x, priority %d, stack %x", id, gstr(a0).c_str(), a1, a2, a3); return id; }
HLE(sceKernelStartThread) { KL l; auto i = g_th.find(a0); if (i == g_th.end()) return 0x80020198; if (i->second->st != DORMANT) return 0x800201A4; Th *t = i->second; u32 copy = a2; if (a1) { u32 q = (t->stack + 64) & ~15u; for (u32 k = 0; k < a1; k++) S8(q + k, L8(a2 + k)); copy = q; } th_start(t, a1, copy); return 0; }
static void quit(Ctx *, u32 code, bool del) { k_lock(); Th *t = me(); leave(t, code); if (del) t->dead = true; k_unlock(); longjmp(t->bye, 1); }
HLE(sceKernelExitThread) { quit(c, a0, false); return 0; } HLE(sceKernelExitDeleteThread) { quit(c, a0, true); return 0; }
HLE(sceKernelTerminateDeleteThread) { KL l; auto i = g_th.find(a0); if (i == g_th.end()) return 0x80020198; if (i->second->st != DORMANT) { LOG("thread %s ended by another", i->second->name.c_str()); leave(i->second, 0x800201AC); } i->second->dead = true; return 0; }
HLE(sceKernelGetThreadId) { return c->tid; }
HLE(sceKernelChangeThreadPriority) { KL l; auto i = g_th.find(a0 ? a0 : c->tid); if (i == g_th.end()) return 0x80020198; i->second->prio = a1 ? a1 : me()->prio; return 0; }
OK(sceKernelChangeCurrentThreadAttr) OK(sceKernelReferThreadProfiler) OK(sceKernelReferGlobalProfiler)
HLE(sceKernelSleepThreadCB) { KL l; Th *t = me(); for (;;) { t->cb = true; run_callbacks(); if (t->wakeups) { t->wakeups--; t->cb = false; return 0; } t->mode = 0; block(W_SLEEP, 0, 0); if (!t->mode) { t->cb = false; return 0; } } }
HLE(sceKernelWakeupThread) { KL l; auto i = g_th.find(a0); if (i == g_th.end()) return 0x80020198; Th *t = i->second; if (t->st == WAIT && t->why == W_SLEEP) ready(t, 0); else t->wakeups++; return 0; }
HLE(sceKernelSuspendThread) { KL l; auto i = g_th.find(a0); if (i != g_th.end()) i->second->susp = true; return 0; }
HLE(sceKernelWaitThreadEnd) { KL l; auto i = g_th.find(a0); if (i == g_th.end()) return 0x80020198; if (i->second->st == DORMANT) return i->second->exit; return block(W_END, a0, a1 ? now_us() + L32(a1) : 0); }
static u64 delay(u32 us, bool cb) { KL l; Th *t = me(); t->cb = cb; if (cb) run_callbacks(); block(W_DELAY, 0, now_us() + std::max(us, 1u)); if (cb) run_callbacks(); t->cb = false; return 0; }
HLE(sceKernelDelayThread) { return delay(a0, false); } HLE(sceKernelDelayThreadCB) { return delay(a0, true); }
// ---- semaphores, flags
HLE(sceKernelCreateSema) { KL l; g_se[++g_ids] = {gstr(a0), (int)a2, (int)a3}; LOGV("sema %d %s %d/%d", g_ids, gstr(a0).c_str(), a2, a3); return g_ids; }
HLE(sceKernelDeleteSema) { KL l; for (Th *t : waiters(W_SEMA, a0)) ready(t, 0x800201B5); g_se.erase(a0); return 0; }
HLE(sceKernelSignalSema) { KL l; auto i = g_se.find(a0); if (i == g_se.end()) return 0x80020199; if (i->second.n + (int)a1 > i->second.max && waiters(W_SEMA, a0).empty()) return 0x800201AE; i->second.n += a1; sema_wake(a0); return 0; }
static u64 sema_wait(u32 id, u32 n, u32 to, bool cb) { KL l; auto i = g_se.find(id); if (i == g_se.end()) return 0x80020199; if (cb) run_callbacks(); if (i->second.n >= (int)n && waiters(W_SEMA, id).empty()) { i->second.n -= n; return 0; } Th *t = me(); t->need = n; t->order = ++g_seq; return block(W_SEMA, id, to ? now_us() + L32(to) : 0); }
HLE(sceKernelWaitSema) { return sema_wait(a0, a1, a2, false); } HLE(sceKernelWaitSemaCB) { return sema_wait(a0, a1, a2, true); }
HLE(sceKernelPollSema) { KL l; auto i = g_se.find(a0); if (i == g_se.end()) return 0x80020199; if (i->second.n < (int)a1) return 0x800201AD; i->second.n -= a1; return 0; }
HLE(sceKernelCreateEventFlag) { KL l; g_fl[++g_ids] = {gstr(a0), a2, a1}; return g_ids; }
HLE(sceKernelSetEventFlag) { KL l; auto i = g_fl.find(a0); if (i == g_fl.end()) return 0x8002019A; i->second.bits |= a1; flag_wake(a0); return 0; }
HLE(sceKernelClearEventFlag) { KL l; auto i = g_fl.find(a0); if (i == g_fl.end()) return 0x8002019A; i->second.bits &= a1; return 0; }
HLE(sceKernelPollEventFlag) { KL l; auto i = g_fl.find(a0); if (i == g_fl.end()) return 0x8002019A; if (a3) S32(a3, i->second.bits); if (!match(i->second, a1, a2)) return 0x800201AF; flag_take(i->second, a1, a2); return 0; }
HLE(sceKernelWaitEventFlag) { KL l; auto i = g_fl.find(a0); if (i == g_fl.end()) return 0x8002019A; if (match(i->second, a1, a2)) { if (a3) S32(a3, i->second.bits); flag_take(i->second, a1, a2); return 0; } Th *t = me(); t->need = a1; t->mode = a2; t->out = a3; t->order = ++g_seq; return block(W_FLAG, a0, t0 ? now_us() + L32(t0) : 0); }
// ---- memory
static u32 g_lo, g_hi = 0x4b000000u;
static u32 place(u32 size, bool high, u32 al) {      // first fit from below, or from above
    std::vector<std::pair<u32, u32>> u; for (auto &e : g_me) u.push_back({e.second.at, e.second.at + e.second.size}); std::sort(u.begin(), u.end()); u.push_back({g_hi, g_hi}); u32 at = g_lo, r = 0;
    for (auto &p : u) { u32 a = (at + al - 1) & ~(al - 1); if (p.first >= size && a <= p.first - size) { r = high ? (p.first - size) & ~(al - 1) : a; if (!high) return r; } at = std::max(at, p.second); } return r;
}
static u32 largest() { std::vector<std::pair<u32, u32>> u; for (auto &e : g_me) u.push_back({e.second.at, e.second.at + e.second.size}); std::sort(u.begin(), u.end()); u.push_back({g_hi, g_hi}); u32 at = g_lo, b = 0; for (auto &p : u) { if (p.first > at) b = std::max(b, p.first - at); at = std::max(at, p.second); } return b; }
static int mem_new(const std::string &n, u32 size, u32 type, u32 addr) { size = (size + 255) & ~255u; u32 a = type == 2 ? addr & ~255u : place(size, type == 1 || type == 4, type >= 3 ? std::max(256u, addr) : 256); if (!a) return 0x800200D9; g_me[++g_ids] = {n, a, size}; LOG("memory %d %s: %u KB at %08x", g_ids, n.c_str(), size >> 10, a); return g_ids; }
HLE(sceKernelAllocPartitionMemory) { KL l; return mem_new(gstr(a1), a3, a2, t0); }
HLE(sceKernelFreePartitionMemory) { KL l; g_me.erase(a0); return 0; }
HLE(sceKernelGetBlockHeadAddr) { KL l; auto i = g_me.find(a0); return i == g_me.end() ? 0 : i->second.at; }
HLE(sceKernelMaxFreeMemSize) { KL l; return largest(); }
HLE(sceKernelCreateFpl) { KL l; u32 bs = (a3 + 3) & ~3u; int m = mem_new(gstr(a0), bs * t0, a2 & 0x4000 ? 1 : 0, 0); if (m < 0) return m; g_fp[++g_ids] = {g_me[m].at, bs, t0, std::vector<bool>(t0), m}; return g_ids; }
HLE(sceKernelAllocateFpl) { KL l; auto i = g_fp.find(a0); if (i == g_fp.end()) return 0x8002019D; for (u32 k = 0; k < i->second.n; k++) if (!i->second.used[k]) { i->second.used[k] = true; S32(a1, i->second.at + k * i->second.size); return 0; } LOG("fixed pool full"); return 0x800201B0; }
HLE(sceKernelDeleteFpl) { KL l; auto i = g_fp.find(a0); if (i != g_fp.end()) { g_me.erase(i->second.mem); g_fp.erase(i); } return 0; }
HLE(sceKernelVolatileMemTryLock) { if (a1) S32(a1, 0x48400000); if (a2) S32(a2, 0x400000); return 0; } OK(sceKernelVolatileMemUnlock)
// ---- time
HLE(sceKernelGetSystemTimeWide) { KL l; return now_us(); } HLE(sceKernelGetSystemTimeLow) { KL l; return (u32)now_us(); }
HLE(sceKernelGetSystemTime) { u64 t = now_us(); S32(a0, (u32)t); S32(a0 + 4, t >> 32); return 0; }
HLE(sceKernelSysClock2USec) { u64 t = L32(a0) | (u64)L32(a0 + 4) << 32; if (a1) S32(a1, t / 1000000); if (a2) S32(a2, t % 1000000); return 0; }
HLE(sceKernelSysClock2USecWide) { u64 t = a0 | (u64)a1 << 32; if (a2) S32(a2, t / 1000000); if (a3) S32(a3, t % 1000000); return 0; }
HLE(sceRtcGetTick) { struct tm t = {}; t.tm_year = L16(a0) - 1900; t.tm_mon = L16(a0 + 2) - 1; t.tm_mday = L16(a0 + 4); u32 y = L16(a0), m = L16(a0 + 2); if (m < 3) y--, m += 12; u64 d = 365ull * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + L16(a0 + 4) - 1 - 306; u64 v = ((d * 24 + L16(a0 + 6)) * 60 + L16(a0 + 8)) * 60 + L16(a0 + 10); v = v * 1000000 + L32(a0 + 12); S32(a1, (u32)v); S32(a1 + 4, v >> 32); return 0; }
HLE(sceRtcCompareTick) { u64 x = L32(a0) | (u64)L32(a0 + 4) << 32, y = L32(a1) | (u64)L32(a1 + 4) << 32; return x < y ? (u32)-1 : x > y; }
// ---- callbacks, interrupts
HLE(sceKernelCreateCallback) { KL l; g_cb[++g_ids] = {a1, a2, 0, 0, (int)c->tid}; LOG("callback %s at %08x", gstr(a0).c_str(), a1); return g_ids; }
HLE(sceKernelDeleteCallback) { KL l; g_cb.erase(a0); return 0; } HLE(sceKernelCheckCallback) { KL l; run_callbacks(); return 0; }
static u32 g_intr = 1; HLE(sceKernelCpuSuspendIntr) { u32 o = g_intr; g_intr = 0; return o; } HLE(sceKernelCpuResumeIntr) { g_intr = a0; return 0; }
HLE(sceKernelRegisterSubIntrHandler) { KL l; g_sub[a0 << 8 | (a1 & 255)] = {a2, a3}; LOG("interrupt %u.%u at %08x", a0, a1, a2); return 0; }
HLE(sceKernelReleaseSubIntrHandler) { KL l; g_sub.erase(a0 << 8 | (a1 & 255)); return 0; } HLE(sceKernelEnableSubIntr) { KL l; g_subon[a0 << 8 | (a1 & 255)] = true; return 0; }
// ---- screen, GE
OK(sceDisplaySetMode)
HLE(sceDisplaySetFrameBuf) { LOGV("frame buffer %08x width %u format %u sync %u", a0, a1, a2, a3); ge_flip(a0, a1, a2); return 0; }
u64 vbl() { KL l; block(W_VBL, 0, 0); return 0; } HLE(sceDisplayWaitVblank) { return vbl(); } HLE(sceDisplayWaitVblankStart) { return vbl(); }
struct GeCb { u32 sf, sa, ff, fa; }; GeCb g_gecb[16];
HLE(sceGeSetCallback) { for (int i = 0; i < 16; i++) if (!g_gecb[i].sf && !g_gecb[i].ff) { g_gecb[i] = {L32(a0), L32(a0 + 4), L32(a0 + 8), L32(a0 + 12)}; LOG("GE callback %d: %08x %08x", i, L32(a0), L32(a0 + 8)); return i; } return 0x80000022; }
HLE(sceGeUnsetCallback) { if (a0 < 16) g_gecb[a0] = {}; return 0; }
HLE(sceGeEdramGetSize) { return VRAM_SIZE; } HLE(sceGeEdramGetAddr) { return VRAM_BASE; }
HLE(sceGeListEnQueue) { u32 r = ge_enqueue(a0, a1, a2, a3, false); KL l; return r; }
HLE(sceGeDrawSync) { KL l; if (a0 == 1) return ge_busy() ? 1 : 0; while (ge_busy()) block(W_GE, 0, now_us() + 4000); return 0; }
// ---- the machine itself
HLE(sceKernelExitGame) { LOG("the game leaves"); exit(0); } OK(sceKernelRegisterExitCallback) OK(sceKernelUnloadModule) OK(sceKernelStartModule) OK(sceKernelStopModule) OK(sceKernelStopUnloadSelfModuleWithStatus)
HLE(sceKernelLoadModuleByID) { static int n = 0x8000; return ++n; } HLE(sceKernelGetModuleIdByAddress) { return 0x7001; } HLE(sceKernelGetModuleId) { return 0x7001; }
HLE(sceKernelStdin) { return 0; } HLE(sceKernelStdout) { return 1; } HLE(sceKernelStderr) { return 2; } HLE(sceKernelPrintf) { LOG("print: %s", gstr(a0).c_str()); return 0; }
OK(sceKernelSetCompiledSdkVersion) OK(sceKernelSetCompilerVersion) OK(sceKernelSetGPO) OK(sceKernelDcacheWritebackAll) OK(sceKernelDcacheWritebackInvalidateAll) OK(sceKernelPowerTick) OK(sceKernelPowerLock) OK(sceKernelPowerUnlock) OK(scePowerRegisterCallback) OK(scePowerUnregisterCallback)
HLE(sceUmdCheckMedium) { return 1; } HLE(sceUmdGetDriveStat) { return 0x32; } OK(sceUmdGetErrorStat) OK(sceUmdWaitDriveStat) OK(sceUmdWaitDriveStatWithTimer) static int g_umdcb;
HLE(sceUmdActivate) { KL l; if (g_umdcb) notify(g_umdcb, 0x32); return 0; } HLE(sceUmdRegisterUMDCallBack) { KL l; g_umdcb = a0; notify(a0, 0x32); return 0; } HLE(sceUmdUnRegisterUMDCallBack) { g_umdcb = 0; return 0; }
OK(sceUtilityLoadAvModule)
// ---- start
void kernel_start() {
    g_t0 = plat_ns(); pthread_cond_init(&g_tick, nullptr); g_lo = 0x48e8ac00u; gzero(0x48800000, 0x4000);
    k_lock(); int q = th_new("interrupts", 0, 1, 0x4000, 0); g_irq = g_th[q]; g_irq->st = READY; g_irq->order = ++g_seq; pthread_create(&g_irq->h, nullptr, body, g_irq); give();
    int r = th_new("root", g_entry, 32, 0x40000, 0); std::string p = "disc0:/PSP_GAME/SYSDIR/EBOOT.BIN"; u32 at = 0x48800100; to_guest(at, p.c_str(), p.size() + 1); th_start(g_th[r], p.size() + 1, at); k_unlock();
    pthread_t t; pthread_create(&t, nullptr, ticker, nullptr);
}
void kernel_dump() { static const char *S[] = {"dormant", "ready", "running", "waiting"}, *Wy[] = {"", "sleep", "delay", "sema", "flag", "vblank", "end", "pool", "outside", "GE", "irq"}; for (auto &e : g_th) { Th *t = e.second; LOG("  %d %s: %s %s %d, priority %d%s", t->id, t->name.c_str(), S[t->st], t->st == WAIT ? Wy[t->why] : "", t->on, t->prio, t == g_cur ? " *" : "");
#ifndef __XSDK__
        if (t->st != DORMANT && t->h != pthread_self()) { pthread_kill(t->h, 10); struct timespec q = {0, 20000000}; nanosleep(&q, nullptr); }
#endif
    } }
#ifndef __XSDK__
void th_trace(int id) { auto i = g_th.find(id); if (i != g_th.end() && i->second->st != DORMANT) pthread_kill(i->second->h, 10); }
#endif
