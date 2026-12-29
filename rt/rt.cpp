// Image, logging, memory helpers, mathematics of the vector unit.
#include "rt.h"
#include <map>
#include <stdarg.h>
#include <stdlib.h>
u32 g_entry; GuestFn *g_tab; thread_local Ctx *t_ctx;
#ifndef TWIN
int g_verbose; std::string g_root = "data/";
static pthread_mutex_t g_ll = PTHREAD_MUTEX_INITIALIZER;
void log_out(const char *s);
void logf_(const char *f, ...) { char b[2048]; int n = snprintf(b, 64, "%9.3f [%u] ", plat_ns() / 1e9, t_ctx ? t_ctx->tid : 0); va_list a; va_start(a, f); vsnprintf(b + n, sizeof b - n - 2, f, a); va_end(a); Lock l(g_ll); log_out(b); }
#endif
bool rt_load(const char *p) {
    FILE *f = fopen(p, "rb"); if (!f) return false; setvbuf(f, nullptr, _IONBF, 0); u32 h[4]; if (fread(h, 4, 4, f) != 4) { fclose(f); return false; }
    auto le = [](u32 v) { return GBE ? __builtin_bswap32(v) : v; }; u32 base = le(h[1]); g_entry = le(h[3]); if (base != CODE_BASE) { fclose(f); return false; }
    std::vector<u8> b(65536); u32 at = base; for (size_t n; (n = fread(b.data(), 1, b.size(), f)) > 0; at += n) to_guest(at, b.data(), n); fclose(f);
    g_tab = (GuestFn *)calloc(CODE_SIZE / 4, sizeof(GuestFn)); for (u32 i = 0; i < g_function_count; i++) g_tab[(g_functions[i].addr - CODE_BASE) >> 2] = g_functions[i].fn; return true;
}
void to_guest(u32 g, const void *h, u32 n) { const u8 *s = (const u8 *)h; if (!GBE) { memcpy((void *)(uintptr_t)g, s, n); return; } while (n && g & 3) S8(g++, *s++), n--; for (; n >= 4; n -= 4, g += 4, s += 4) { u32 w; memcpy(&w, s, 4); P32(g) = __builtin_bswap32(w); } while (n--) S8(g++, *s++); }
void from_guest(void *h, u32 g, u32 n) { u8 *d = (u8 *)h; if (!GBE) { memcpy(d, (void *)(uintptr_t)g, n); return; } while (n && g & 3) *d++ = L8(g++), n--; for (; n >= 4; n -= 4, g += 4, d += 4) { u32 w = __builtin_bswap32(P32(g)); memcpy(d, &w, 4); } while (n--) *d++ = L8(g++); }
void gzero(u32 g, u32 n) { while (n && g & 3) S8(g++, 0), n--; memset((void *)(uintptr_t)g, 0, n & ~3u); g += n & ~3u; for (n &= 3; n--; ) S8(g++, 0); }
std::string gstr(u32 g) { std::string s; if (g < ARENA_BASE || g >= ARENA_END) return "?"; for (u32 ch; (ch = L8(g++)) && s.size() < 4096; ) s += (char)ch; return s; }
u32 gcall(Ctx *c, u32 sp, u32 fn, u32 a, u32 b, u32 d, u32 e, u32 f) { c->r[8] = f; return GO(fn)(c, (sp - 128) & ~15u, a, b, d, e); }
extern "C" {
}
void trace_();
extern "C" {
static u32 none(Ctx *, u32, u32, u32, u32, u32) { return 0; }
GuestFn go_none(u32 a) { static int k; if (k++ < 40) { LOG("call to %08x, where there is no function", a); trace_(); } return none; }
void BADOP(u32 pc, u32 w) { fatal("instruction %08x at %08x", w, pc); }
void BADJUMP(u32 pc, u32 t) { fatal("jump at %08x to %08x", pc, t); }
void BREAK(u32 pc) { static int k; if (k++ < 20) LOG("break at %08x", pc); }
float vsin(float x) { x = fmodf(x, 4); if (x == 0 || x == 2 || x == -2) return 0; if (x == 1 || x == -3) return 1; if (x == -1 || x == 3) return -1; return sinf(x * 1.57079633f); }
float vcos(float x) { x = fmodf(x, 4); if (x == 1 || x == -1 || x == 3 || x == -3) return 0; if (x == 0) return 1; if (x == 2 || x == -2) return -1; return cosf(x * 1.57079633f); }
float vexp2(float x) { return exp2f(x); } float vlog2(float x) { return log2f(x); } float vasin(float x) { return asinf(x) * .636619772f; }
float H2F(u32 h) { u32 s = (h & 0x8000) << 16, e = h >> 10 & 31, m = h & 1023; if (e == 31) return U2F(s | 0x7f800000 | m); if (!e) { float f = m * (1.f / 16777216); return s ? -f : f; } return U2F(s | (e + 112) << 23 | m << 13); }
static u32 f2h(float f) { u32 u = F2U(f), s = u >> 16 & 0x8000; int e = (int)(u >> 23 & 255) - 112; u32 m = u & 0x7fffff; if ((u >> 23 & 255) == 255) return s | 0x7c00 | m >> 13; if (e >= 31) return s | 0x7c00; if (e <= 0) return e < -10 ? s : s | (m | 0x800000) >> (14 - e); return s | e << 10 | m >> 13; }
u32 F2H2(float a, float b) { return f2h(a) | f2h(b) << 16; }
static pthread_mutex_t g_jl = PTHREAD_MUTEX_INITIALIZER; static std::map<u32, jmp_buf *> g_jb;
jmp_buf *jb_new(Ctx *, u32 at) { Lock l(g_jl); jmp_buf *&p = g_jb[at]; if (!p) p = (jmp_buf *)malloc(sizeof(jmp_buf)); return p; }      // a place on the stack comes back again and again
void LONGJMP(Ctx *, u32 at, u32 v) { jmp_buf *p; { Lock l(g_jl); p = g_jb[at]; } if (!p) fatal("longjmp to nowhere"); longjmp(*p, v ? v : 1); }
}
