#pragma once
#include <pthread.h>
#include "guest.h"
#include "../gen/nids.h"
#include <stdio.h>
#include <string>
#include <vector>
#include <functional>
#ifdef __XSDK__
#define HLE2(f) extern "C" u64 f([[maybe_unused]] Ctx *c, [[maybe_unused]] u32 sp, [[maybe_unused]] u32 a0, [[maybe_unused]] u32 a1, [[maybe_unused]] u32 a2, [[maybe_unused]] u32 a3, [[maybe_unused]] u32 t0, [[maybe_unused]] u32 t1, [[maybe_unused]] u32 t2, [[maybe_unused]] u32 t3)
#else      // counted, for development
#define HLE2(f) HLE3(f)
#define HLE3(f) static u64 i_##f([[maybe_unused]] Ctx *c, [[maybe_unused]] u32 sp, [[maybe_unused]] u32 a0, [[maybe_unused]] u32 a1, [[maybe_unused]] u32 a2, [[maybe_unused]] u32 a3, [[maybe_unused]] u32 t0, [[maybe_unused]] u32 t1, [[maybe_unused]] u32 t2, [[maybe_unused]] u32 t3); extern "C" u64 f([[maybe_unused]] Ctx *c, [[maybe_unused]] u32 sp, [[maybe_unused]] u32 a0, [[maybe_unused]] u32 a1, [[maybe_unused]] u32 a2, [[maybe_unused]] u32 a3, [[maybe_unused]] u32 t0, [[maybe_unused]] u32 t1, [[maybe_unused]] u32 t2, [[maybe_unused]] u32 t3) { static SysN n(#f); n.n++; return i_##f(c, sp, a0, a1, a2, a3, t0, t1, t2, t3); } static u64 i_##f([[maybe_unused]] Ctx *c, [[maybe_unused]] u32 sp, [[maybe_unused]] u32 a0, [[maybe_unused]] u32 a1, [[maybe_unused]] u32 a2, [[maybe_unused]] u32 a3, [[maybe_unused]] u32 t0, [[maybe_unused]] u32 t1, [[maybe_unused]] u32 t2, [[maybe_unused]] u32 t3)
#endif
struct SysN { const char *s; u32 n = 0; SysN *next; static SysN *all; SysN(const char *a) : s(a), next(all) { all = this; } };
#define HLE(n) HLE2(h_##n)
#define OK(n) HLE2(h_##n) { return 0; }
void logf_(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
[[noreturn]] void fatal(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
extern int g_verbose; extern std::string g_root;
#define LOG logf_
#define LOGV(...) do { if (g_verbose) logf_(__VA_ARGS__); } while (0)
struct Lock { pthread_mutex_t *m; Lock(pthread_mutex_t &x) : m(&x) { pthread_mutex_lock(m); } ~Lock() { pthread_mutex_unlock(m); } };
bool rt_load(const char *image_path); extern u32 g_entry; void kernel_start(); void kernel_run();
void to_guest(u32 g, const void *h, u32 n); void from_guest(void *h, u32 g, u32 n); std::string gstr(u32 g); void gzero(u32 g, u32 n);
u32 gcall(Ctx *c, u32 sp, u32 fn, u32 a = 0, u32 b = 0, u32 d = 0, u32 e = 0, u32 f = 0);
extern thread_local Ctx *t_ctx; u64 now_us();
// kernel
void k_lock(); void k_unlock();
void irq_ge(u32 fn, u32 id, u32 arg); void ge_idle_wake();      // from the GE's thread
void sleep_until(u64 us); extern volatile u32 g_vcount;
struct Away { Away(); ~Away(); };      // the caller leaves the PSP's one processor to the others while it waits for the outside
// GE
void ge_start(); u32 ge_enqueue(u32 list, u32 stall, u32 cb, u32 ctx, bool head); bool ge_busy(); void ge_flip(u32 addr, u32 width, u32 fmt);
// platform
struct Pad { float lx, ly, rx, ry, lt, rt; u32 buttons; bool connected; };
enum { PAD_A = 1, PAD_B = 2, PAD_X = 4, PAD_Y = 8, PAD_LB = 16, PAD_RB = 32, PAD_START = 64, PAD_BACK = 128, PAD_UP = 256, PAD_DOWN = 512, PAD_LEFT = 1024, PAD_RIGHT = 2048, PAD_L3 = 4096, PAD_R3 = 8192 };
void plat_pad(Pad *p); u64 plat_ns(); void plat_thread_started(const char *name, int prio); void plat_audio(const s16 *stereo, int frames, int rate); std::string save_dir();
bool gfx_open(u32 *w, u32 *h); void gfx_packs(); void gfx_first(); bool gfx_reading(); bool disc_busy(); void disc_first();

#ifdef TWIN      // the second program (twin.py): its own of everything here but what the two share
#undef LOG
#define LOG(f, ...) logf_("(2) " f, ##__VA_ARGS__)
#undef LOGV
#define LOGV(...) do { } while (0)
void plat_pad2(Pad *p); void plat_rumble2(float l, float r); void plat_thread_twin(const char *, int); u32 ge_enqueue2(u32 list, u32 stall, u32 cb, u32 ctx, bool head); bool ge_busy2(); void ge_flip2(u32 addr, u32 width, u32 fmt); void mix_push2(int ch, const s16 *lr, int n, u64);
#define plat_pad plat_pad2
#define plat_rumble plat_rumble2
#define plat_thread_started plat_thread_twin
#define ge_enqueue ge_enqueue2
#define ge_busy ge_busy2
#define ge_flip ge_flip2
#define mix_push mix_push2
#define plat_name plat_name2
#endif
