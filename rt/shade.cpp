// The shadow of a man is his own shape laid on the ground: while he is drawn the list says where the ground under him is, and x360/gx.cpp draws him
// once more, flat and dark. The game's round spot under him is left out then.
#include "rt.h"
#include <math.h>
#include <algorithm>
#include "../gen/protos.h"
bool g_shades = true;
enum { LIST = 0x48bc7370, RING = PORT_RAM + 0x2000, SLOTS = 512, GP = 0x48bb1d60 };
struct Spot { u32 e; float x, y, z; u32 t; bool on; float n[3], d; }; static Spot g_spot[256];
static bool in(u32 a) { return a >= RAM_BASE && a < RAM_END && !(a & 3); }
static u32 ms() { return (u32)(now_us() / 1000); }
static const Spot *ground(Ctx *c, u32 sp, u32 e) {      // asked again when he has moved, or now and then
    Spot &s = g_spot[(e >> 4) * 0x9e3779b1u >> 24]; float x = LF(e + 48), y = LF(e + 52), z = LF(e + 56); u32 t = ms(); if (s.e == e && fabsf(x - s.x) + fabsf(y - s.y) + fabsf(z - s.z) < .04f && t - s.t < 500) return s.on ? &s : nullptr;
    s = {e, x, y, z, t, false, {0, 0, 1}, 0}; sp = (sp - 512) & ~15u; u32 p = sp + 64, k = sp + 128, w = sp + 240; for (u32 i = 0; i < 192; i += 4) S32(p + i, 0); for (u32 i = 0; i < 12; i += 4) S32(sp + i, 0); SF(p, x); SF(p + 4, y); SF(p + 8, z);
    if (!(f_48891dd4(c, sp, p, k, w, 1, 0, 0, 0, 1, z - 40) & 255)) return nullptr; float gz = LF(k + 8), nx = LF(k + 16), ny = LF(k + 20), nz = LF(k + 24), l = sqrtf(nx * nx + ny * ny + nz * nz); if (!(l > .5f && l < 1.5f) || nz < .5f) nx = ny = 0, nz = l = 1;
    s.n[0] = nx / l; s.n[1] = ny / l; s.n[2] = nz / l; s.d = -(s.n[0] * x + s.n[1] * y + s.n[2] * gz); s.on = true;
#ifndef __XSDK__
    if (getenv("SHLOG")) { static u32 n; if (n++ % 40 == 0) LOG("shade %x type %d model %d at %.1f %.1f %.1f ground %.2f n %.2f %.2f %.2f by %x", e, L32(e + 0x48) >> 1 & 7, (s16)L16(e + 86), x, y, z, gz, nx, ny, nz, L32(w)); }
#endif
    return &s;
}
static void put(u32 a) { u32 q = L32(LIST); if (q < VRAM_BASE || q >= RAM_END) return; S32(q, 0xfa000000 | (a >> 4 & 0xffffff)); S32(LIST, q + 4); }
static int kind(u32 e) { return in(e) ? L32(e + 0x48) >> 1 & 7 : 0; }      // 2 a vehicle, 3 a man
static const Spot *spot(Ctx *c, u32 sp, u32 e) {      // near enough to be seen as more than a spot, and with ground under him
    int k = kind(e); if (!g_shades || (k != 2 && k != 3)) return nullptr; if (k == 3 && in(L32(e + 1152))) { u32 v = L32(e + 1152); if (kind(v) == 2) e = v, k = 2; }      // who rides is part of what he rides
    enum { CAMERA = 0x48bc7e30 }; float x = LF(e + 48) - LF(CAMERA + 48), y = LF(e + 52) - LF(CAMERA + 52), z = LF(e + 56) - LF(CAMERA + 56), far = k == 2 ? 80 : 45; if (x * x + y * y + z * z > far * far) return nullptr; return ground(c, sp, e);
}
bool shade_on(Ctx *c, u32 sp, u32 e) {
    const Spot *s = spot(c, sp, e); if (!s) return false; static u32 at; u32 a = RING + (at++ % SLOTS) * 32; float h = s->z + (s->d + s->n[0] * s->x + s->n[1] * s->y) / s->n[2], up = kind(s->e) == 2 ? 1.8f : 1.2f;
    float k = .5f * std::max(0.f, 1 - std::max(0.f, h - up) / (up > 1.5f ? 35 : 6)); if (k <= .02f) return false; SF(a, s->n[0]); SF(a + 4, s->n[1]); SF(a + 8, s->n[2]); SF(a + 12, s->d - .02f); SF(a + 16, k); { u32 rw = L32(0x48bc7e30 + 1980), fr = in(rw) ? L32(rw + 4) : 0; if (!in(fr)) return false; for (int i = 0; i < 3; i++) SF(a + 20 + i * 4, LF(fr + 64 + i * 4)); } put(a); return true;
}
void shade_off() { put(0); }
extern "C" void f_48a96658(Ctx *c, u32 sp, u32 r4, u32 r8, u32 r9, u32 r10, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17) { if (spot(c, sp, r4)) return; o_48a96658(c, sp, r4, r8, r9, r10, r11, f12, f13, f14, f15, f16, f17); }
extern "C" u32 f_48a979d4(Ctx *c,u32 sp,u32 r4,u32 r5,u32 r7,u32 r8,u32 r9,u32 r10,u32 r11,float f16,float f17,float f18,float f19) { if (spot(c, sp, r4)) return 0; return o_48a979d4(c,sp,r4,r5,r7,r8,r9,r10,r11,f16,f17,f18,f19); }
