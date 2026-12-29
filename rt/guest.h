// The PSP as the recompiled code sees it. Memory lies at the program's own addresses as host-endian 32-bit words: on a
// big-endian host a byte at a is found at a^3 and a halfword at a^2; words and floats load as they are.
#pragma once
#include <math.h>
#include <setjmp.h>
#include <stdint.h>
#include <string.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
#define ARENA_BASE 0x44000000u      // the video memory; the PSP's 0x08800000 is 0x48800000 here
#define VRAM_BASE  0x44000000u
#define VRAM_SIZE  0x00200000u
#define RAM_BASE   0x48800000u
#define RAM_END    0x4b800000u
#define PORT_RAM   0x4b800000u      // the port's own, for what it hands to the game
#define ARENA_END  0x4b940000u      // the last quarter of a megabyte: the ways drawn on the map (route.cpp)
#define CODE_BASE  0x48804000u
#define CODE_SIZE  0x00370000u
typedef struct Ctx { u32 r[32]; float f[32]; float v[128]; u32 hi, lo, fcc, vcc; u32 sp, tid; void *thread; } Ctx;
typedef u32 (*GuestFn)(Ctx *, u32, u32, u32, u32, u32);
typedef struct { u32 addr; GuestFn fn; } FnEntry;
extern const FnEntry g_functions[]; extern const u32 g_function_count; extern GuestFn *g_tab;
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define GBE 1
#define X8 3
#define X16 2
#else
#define GBE 0
#define X8 0
#define X16 0
#endif
#define SI static inline __attribute__((always_inline))
#define unlikely(x) __builtin_expect(!!(x), 0)
#define P32(a) (*(u32 *)(uintptr_t)(u32)(a))
#define P16(a) (*(u16 *)(uintptr_t)((u32)(a) ^ X16))
#define P8(a)  (*(u8 *)(uintptr_t)((u32)(a) ^ X8))
#define PF(a)  (*(float *)(uintptr_t)(u32)(a))
SI u32 L8(u32 a) { return P8(a); }
SI void S8(u32 a, u32 v) { P8(a) = (u8)v; }
SI u32 L16(u32 a) { return P16(a); }
SI void S16(u32 a, u32 v) { P16(a) = (u16)v; }
SI u32 L32(u32 a) { return P32(a); }
SI void S32(u32 a, u32 v) { P32(a) = v; }
SI float LF(u32 a) { return PF(a); }
SI void SF(u32 a, float v) { PF(a) = v; }
#define LFA LF
#define SFA SF
SI u32 L32U(u32 a) { u32 k = a & 3; if (!k) return P32(a); a &= ~3u; return P32(a) >> k * 8 | P32(a + 4) << (32 - k * 8); }
SI void S32U(u32 a, u32 v) { if (!(a & 3)) { P32(a) = v; return; } for (int i = 0; i < 4; i++) P8(a + i) = (u8)(v >> i * 8); }
SI u32 LWR(u32 a, u32 r) { u32 k = (a & 3) * 8, w = P32(a & ~3u); return k ? (w >> k) | (r & ~(0xffffffffu >> k)) : w; }
SI u32 LWL(u32 a, u32 r) { u32 k = 24 - (a & 3) * 8, w = P32(a & ~3u); return k ? (w << k) | (r & ((1u << k) - 1)) : w; }
SI void SWR(u32 a, u32 r) { u32 k = (a & 3) * 8; a &= ~3u; P32(a) = k ? (P32(a) & ((1u << k) - 1)) | r << k : r; }
SI void SWL(u32 a, u32 r) { u32 k = 24 - (a & 3) * 8; a &= ~3u; P32(a) = k ? (P32(a) & ~(0xffffffffu >> k)) | r >> k : r; }
SI float U2F(u32 u) { float f; memcpy(&f, &u, 4); return f; }
SI u32 F2U(float f) { u32 u; memcpy(&u, &f, 4); return u; }
#define ROR(x, n) ror_(x, n)
SI u32 ror_(u32 x, u32 n) { return n ? x >> n | x << (32 - n) : x; }
SI u32 CLZ(u32 x) { return x ? __builtin_clz(x) : 32; }
#define SMAX(a, b) smax_(a, b)
#define SMIN(a, b) smin_(a, b)
SI u32 smax_(u32 a, u32 b) { return (s32)a > (s32)b ? a : b; }
SI u32 smin_(u32 a, u32 b) { return (s32)a < (s32)b ? a : b; }
SI u32 BITREV(u32 x) { x = (x >> 1 & 0x55555555) | (x & 0x55555555) << 1; x = (x >> 2 & 0x33333333) | (x & 0x33333333) << 2; x = (x >> 4 & 0x0f0f0f0f) | (x & 0x0f0f0f0f) << 4; return __builtin_bswap32(x); }
#define DIV(a, b) do { u32 n_ = a, d_ = b; if (!d_) { lo = (s32)n_ < 0 ? 1u : 0xffffffffu; hi = n_; } else if (n_ == 0x80000000u && d_ == 0xffffffffu) { lo = n_; hi = 0; } else { lo = (u32)((s32)n_ / (s32)d_); hi = n_ - lo * d_; } } while (0)
#define DIVU(a, b) do { u32 n_ = a, d_ = b; if (!d_) { lo = 0xffffffffu; hi = n_; } else { lo = n_ / d_; hi = n_ - lo * d_; } } while (0)
SI u32 F2Z(float f) { return f >= 2147483648.f || f != f ? 0x7fffffffu : f <= -2147483648.f ? 0x80000000u : (u32)(s32)f; }
#ifdef __powerpc__
SI u32 F2R(float f) { union { double d; u32 w[2]; } q; double t; if (f != f) return 0x7fffffffu; __asm__("fctiw %0,%1" : "=f"(t) : "f"((double)f)); q.d = t; return q.w[1]; }
#else
SI u32 F2R(float f) { return f >= 2147483648.f || f != f ? 0x7fffffffu : f <= -2147483648.f ? 0x80000000u : (u32)(s32)lrintf(f); }
#endif
SI u32 F2C(float f) { return F2Z(ceilf(f)); }
SI u32 F2L(float f) { return F2Z(floorf(f)); }
SI float VMIN(float a, float b) { return a < b ? a : b; }
SI float VMAX(float a, float b) { return a > b ? a : b; }
SI float VSAT0(float a) { return a >= 1 ? 1 : a <= 0 ? 0 : a; }
SI float VSAT1(float a) { return a >= 1 ? 1 : a <= -1 ? -1 : a; }
float vsin(float), vcos(float), vexp2(float), vlog2(float), vasin(float); float H2F(u32); u32 F2H2(float, float);
u32 go_bad(Ctx *, u32 a); void BADOP(u32 pc, u32 w); void BADJUMP(u32 pc, u32 t); void BREAK(u32 pc);
SI GuestFn GO(u32 a) { u32 i = (a - CODE_BASE) >> 2; GuestFn f = i < CODE_SIZE / 4 ? g_tab[i] : 0; if (unlikely(!f)) { extern GuestFn go_none(u32); f = go_none(a); } return f; }
jmp_buf *jb_new(Ctx *, u32 at); void LONGJMP(Ctx *, u32 at, u32 v) __attribute__((noreturn));
#define SETJMP(c, a) (u32)setjmp(*jb_new(c, a))
#ifdef __cplusplus
}
#endif
