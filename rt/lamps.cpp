// Vehicles' lamps: while one is drawn the list says which picture is its lamps' and which of the lit ones goes in its place
// (x360/hd.inc). Where the game keeps a vehicle's state, and the pictures themselves, are from ThirteenAG's Fusion Fix.
#include "rt.h"
#include <map>
#include "../gen/protos.h"
#include "../x360/lampcars.h"
bool g_lamps = true; bool shade_on(Ctx *, u32, u32); void shade_off();
#define LIST 0x48bc7370u      // where the game writes the chip's next command
static void put(u32 a, u32 n) { u32 q = L32(LIST); if (q < VRAM_BASE || q >= RAM_END) return; S32(q, 0xf9000000 | n); S32(q + 4, 0xf8000000 | (a >> 4 & 0xffffff)); S32(LIST, q + 8); }
static bool in(u32 a) { return a >= RAM_BASE && a < RAM_END && !(a & 3); }
static bool same(u32 a, const char *s) { for (int i = 0; i < 32; i++, s++) { if (L8(a + i) != (u8)*s) return false; if (!*s) return true; } return true; }
static u32 state(u32 v) {
#ifndef __XSDK__
    static int f = getenv("LAMPT") ? atoi(getenv("LAMPT")) : 0; if (f) return f;
#endif

    u32 fl = L8(v + 0x265); if (!(fl & 0x10)) return 0; u32 dmg = L32(v + 0x358) ? 0 : L32(v + 0x3c0); auto broken = [&](int l) { return (dmg >> l * 2 & 3) == 1; }; bool on = fl & 0x40; u32 r = 0;
    if (!broken(2) || !broken(3)) { r = on; if (LF(v + 0x260) > 0 || fl & 0x20) r = 2; if (LF(v + 0x25c) < 0) r = 3; } return r + (on && (!broken(0) || !broken(1)) ? 4 : 0);
}
static u32 raster(u32 v, const char *name) {      // the data of the vehicle's picture of that name
    u32 g = L32(v + 0x50); if (!in(g) || L8(g) == 1) return 0; int n = 0;
    for (u32 l = L32(g + 8); in(l) && l != g + 8 && n < 200; l = L32(l), n++) { u32 geo = L32(l - 8); if (!in(geo)) continue; u32 m = L32(geo + 12), k = L32(geo + 16); if (!in(m) || k > 64) continue; for (u32 i = 0; i < k; i++) { u32 mat = L32(m + i * 4), t = in(mat) ? L32(mat) : 0; if (in(t) && same(t + 16, name)) { u32 r = L32(t); return in(r) ? L32(r + 4) : 0; } } }
    return 0;
}
extern "C" void f_48a7a664(Ctx *c, u32 sp, u32 r4,u32 r5,u32 r7,u32 r8,u32 r9,u32 r10,u32 r11,float f12,float f13,float f14,float f15,float f16,float f17,float f18,float f19) {
    u32 at = 0; if (g_lamps && in(r4) && (L32(r4 + 0x48) >> 1 & 7) == 2) { int m = (s16)L16(r4 + 0x56) - 170; if (m >= 0 && m < (int)(sizeof kLampCars / sizeof *kLampCars) && kLampCars[m].no >= 0) if (u32 s = state(r4)) if ((at = raster(r4, kLampCars[m].name))) put(at & 0x0fffffff | 0x40000000, kLampCars[m].no * 8 + s); }
#ifndef __XSDK__
    { static double nt = getenv("NEARCAR") ? atof(getenv("NEARCAR")) : 0; if (nt && in(r4) && (L32(r4 + 0x48) >> 1 & 7) == 2 && plat_ns() / 1e9 > nt && !L32(r4 + 0x358) && (L8(r4 + 0x265) & 0x10)) { nt += 3; u32 p = f_48960424(c, sp); float d = 5.5; SF(p + 48, LF(r4 + 48) + LF(p + 0) * d); SF(p + 52, LF(r4 + 52) + LF(p + 4) * d); SF(p + 56, LF(r4 + 56) + .7f); LOG("dev: beside a car, model %d", (s16)L16(r4 + 0x56)); } }
    if (getenv("LAMPLOG") && in(r4)) { static int k; if (k++ < 400000 && (L32(r4 + 0x48) >> 1 & 7) == 2) { static std::map<u32, int> seen; int m = (s16)L16(r4 + 0x56); if (!(seen[r4 ^ m]++ % 300)) LOG("car %08x model %d flags %02x type %u gas %g brake %g pos %.0f %.0f %.0f lamps %08x", r4, m, L8(r4 + 0x265), L32(r4 + 0x358), LF(r4 + 0x25c), LF(r4 + 0x260), LF(r4 + 48), LF(r4 + 52), LF(r4 + 56), at); } }
#endif
    bool sh = shade_on(c, sp, r4); o_48a7a664(c, sp, r4,r5,r7,r8,r9,r10,r11,f12,f13,f14,f15,f16,f17,f18,f19); if (at) put(0, 0); if (sh) shade_off();
}
// The rain, for the drops on the glass; and the place in the list between the world and the signs.
extern volatile float g_rain, g_rush;
extern "C" void before_signs(Ctx *c, u32 sp) {
    bool in_ = L32(0x48bb1d60 - 1044) || f_48aae9c4(c, sp - 64) & 255 || f_48aae9e8(c, sp - 64) & 255; g_rain = in_ || L8(0x48bc9100 + 0x20) ? 0 : LF(0x48bb1d60 + 7896); u32 v = f_489602c8(c, sp - 64); float s = 0; if (in(v)) { float x = LF(v + 0x140), y = LF(v + 0x144); s = sqrtf(x * x + y * y); } g_rush = std::min(1.f, s);
    u32 q = L32(LIST); if (q >= VRAM_BASE && q < RAM_END) { S32(q, 0xf7000000); S32(LIST, q + 4); }
}
