// The Xbox controller on the game's own actions (CPad): triggers, right stick and shoulders do what they do in newer games.
#include "rt.h"
#include "../gen/protos.h"
#include <algorithm>
#include <vector>
#include <string>
#include <math.h>
#include <stdlib.h>
#ifdef TWIN
static int who() { return 0; }
#define QUIET 0
#else
extern int g_turn, g_quiet[2];
#define QUIET g_quiet[g_turn]
static int who() { return g_turn; }      // whose turn it is (coop.cpp)
#endif
static Pad g_nows[2], g_olds[2]; Pad g_raw;
#define g_now g_nows[who()]
#define g_old g_olds[who()]
static u32 bits(const Pad &p) { return p.buttons | (p.lt > .35f ? 1u << 16 : 0) | (p.rt > .35f ? 1u << 17 : 0); }
enum { LT = 1 << 16, RT = 1 << 17 };
void keys_frame() { g_old = g_now; g_now = g_raw; }      // once for each time the game looks at the pad
#define P1 (r4 == f_4898b428(c, sp, 0))      // the player's own pad
#define OFF (L16(r4 + 154) != 0)             // the story holds the controls
static bool held(u32 m) { return bits(g_now) & m; } static bool down(u32 m) { return bits(g_now) & m && !(bits(g_old) & m); } static bool up(u32 m) { return !(bits(g_now) & m) && bits(g_old) & m; }
extern float g_sens; static float eye(float v) { float a = v * (.4f + 1.2f * g_sens); return a < -1 ? -1 : a > 1 ? 1 : a; }
static float curve(float v) { float a = fabsf(v); if (a < .16f) return 0; a = (a - .16f) / .84f; return (v < 0 ? -a : a); }
#define ACT(a) extern "C" u32 f_4898##a(Ctx *c, u32 sp, u32 r4)
#define ORIG(a) o_4898##a(c, sp, r4)
#define GAME(a, v) ACT(a) { if (!P1) return ORIG(a); if (OFF) return 0; return v; }
static u32 full(bool b) { return b ? 255 : 0; }
#define FIRE_F (RT | PAD_B)
#define FIRE_C (PAD_B | PAD_X | PAD_LB)
static u32 car(Ctx *c, u32 sp) { return f_489602c8(c, sp); }
// ---- on foot
GAME(d7c0, held(PAD_A) && fabsf(g_now.lx) + fabsf(g_now.ly) > .5f)      // run
GAME(d640, down(PAD_X))                                                 // jump
GAME(d6a8, held(PAD_X))
GAME(d560, held(LT)) GAME(d5bc, down(LT))                               // aim
GAME(d22c, full(held(car(c, sp) ? FIRE_C : FIRE_F))) GAME(d270, down(car(c, sp) ? FIRE_C : FIRE_F))
GAME(d4b8, down(PAD_LEFT)) GAME(d50c, down(PAD_RIGHT))         // weapons
static bool flick(int s) { float a = g_now.rx * s, b = g_old.rx * s; return a > .5f && b <= .5f; }
GAME(d8a0, held(LT) && flick(-1)) GAME(d8f8, held(LT) && flick(1))      // the next one to aim at
GAME(ce14, held(PAD_R3))                                                // look behind
GAME(dafc, 0) 
ACT(e080) { if (!P1) return ORIG(e080); return (s32)(eye(curve(g_now.rx)) * 128); }
static float tilt() { return L8(0x48bb1d60 - 16129) ? -1.f : 1.f; }      // the menu's INVERT LOOK
ACT(e188) { if (!P1) return ORIG(e188); return (s32)(eye(curve(g_now.ry)) * tilt() * 128); }
// through a sight: the right stick moves it, the left one up and down (or X and A, or the d-pad) brings it nearer and farther
ACT(de2c) { if (!P1) return ORIG(de2c); return (s32)(curve(g_now.rx) * (held(PAD_LB) ? 40 : 100)); }
ACT(df58) { if (!P1) return ORIG(df58); return (s32)(-curve(g_now.ry) * tilt() * (held(PAD_LB) ? 40 : 100)); }
GAME(dd9c, held(PAD_UP | PAD_X) || g_now.ly > .45f) GAME(dde4, held(PAD_DOWN | PAD_A) || g_now.ly < -.45f)
// ---- both
GAME(d168, held(PAD_Y)) GAME(d1b8, QUIET || L8(r4 + 167) || L8(r4 + 156) ? 0 : down(PAD_Y))
ACT(d354) { return P1 ? down(PAD_BACK) : ORIG(d354); }
// ---- driving
GAME(d2d8, (u32)(std::max(0.f, (g_now.rt - .08f) / .92f) * 255)) GAME(d300, down(RT))
GAME(d140, (u32)(std::max(0.f, (g_now.lt - .08f) / .92f) * 255))
GAME(d050, full(held(PAD_A)))                                           // hand brake
GAME(cf8c, held(FIRE_C)) GAME(cfb8, down(FIRE_C)) GAME(d004, up(FIRE_C))
GAME(ce74, held(PAD_L3 | PAD_DOWN)) GAME(cf00, down(PAD_L3 | PAD_DOWN))                       // horn
GAME(d410, down(PAD_RIGHT)) GAME(d464, down(PAD_LEFT))                  // radio
static int side() { static int l; float x = fabsf(g_now.rx) > .3f ? g_now.rx : g_now.lx; if (!held(PAD_RB)) { l = 0; return 0; } if (x < -.3f) l = -1; else if (x > .3f || !l) l = 1; return l; }
GAME(c6d0, side() < 0) GAME(c924, side() > 0) GAME(cb7c, held(PAD_R3))
extern "C" u32 f_4898c2b4(Ctx *c, u32 sp, u32 r4, u32 r5) { if (!P1) return o_4898c2b4(c, sp, r4, r5); return OFF ? 0 : (s32)(curve(g_now.rx) * 127); }      // the turret, the tail rotor
GAME(c3a8, (s32)(curve(-g_now.ry) * 127))
ACT(c1c8) { return ORIG(c1c8); } ACT(c420) { return ORIG(c420); } ACT(c604) { return ORIG(c604); } ACT(c0e8) { return ORIG(c0e8); }
#ifndef __XSDK__
void dev_frame(Ctx *c, u32 sp) {
#ifndef TWIN
    { static const char *w = getenv("WATCH"); static u32 a, n; static std::vector<u8> o; static int cnt[70000]; if (w) sscanf(w, "%x,%u", &a, &n), w = nullptr, o.resize(n); if (n) { std::string s; int k = 0; for (u32 i = 0; i < n; i++) { u8 v = L8(a + i); if (v != o[i]) { if (++cnt[i] < 12 && k++ < 40) { char b[40]; snprintf(b, 40, " +%u:%d>%d", i, o[i], v); s += b; } o[i] = v; } } if (k) LOG("watch%s", s.c_str()); } }
#endif
    if (getenv("HOUR")) { static double t = 34; if (plat_ns() / 1e9 > t) { t = 1e9; f_48941948(c, sp, atoi(getenv("HOUR")), 0); } }
    if (getenv("WEATHER")) { static double t = 34; if (plat_ns() / 1e9 > t) { t += 3; f_48afb4e8(c, sp, atoi(getenv("WEATHER"))); std::string o; for (int v : {+10384,+10388,+10392,+10400,+7760,+7888,+7896,+7900,+8348,+8396,+8400,+8664,+9268,+9748}) { char b[40]; snprintf(b, 40, " %d:%g", v, LF(0x48bb1d60 + v)); o += b; } LOG("dev: weather%s", o.c_str()); } }
    if (getenv("DENS")) { static u64 t; if (plat_ns() - t > 5000000000ull) { t = plat_ns(); LOG("dev: cars x%g people x%g free %x; cars %d of %d x%g; people %d of %d max %d, level mult %g %g flag %x", LF(0x48bb1d60 + 5432), LF(0x48bb1d60 - 11836), f_48abf2d8(c, sp, 0x48bc6500), L32(0x48bb1d60 + 5436), L32(0x48bb1d60 + 5468), LF(0x48bb1d60 + 4260), L32(0x48bb1d60 + 9612), L32(0x48bb1d60 + 9556), L32(0x48bb1d60 - 11824), LF(0x48bb1d60 + 4256), LF(0x48be0000 - 6992 + 304), L16(0x48be0000 - 6992 + 300)); } }
    static const char *tp = getenv("TP"); if (tp) { float t, x, y, z; int n = 0; if (sscanf(tp, "%f,%f,%f,%f%n", &t, &x, &y, &z, &n) == 4) { if (plat_ns() / 1e9 > t) { u32 p = f_48960424(c, sp); if (u32 v_ = car(c, sp)) p = v_; LOG("dev: from %.1f %.1f %.1f to %.1f %.1f %.1f", LF(p + 48), LF(p + 52), LF(p + 56), x, y, z); SF(p + 48, x); SF(p + 52, y); SF(p + 56, z); SF(p + 0x140, 0); tp += n; if (*tp == '/') tp++; else tp = nullptr; } } else tp = nullptr; }
 static double t = getenv("SAVET") ? atof(getenv("SAVET")) : 0; if (t && plat_ns() / 1e9 > t) { t = 0; LOG("dev: saving"); S8(0x48bb1d60 + 4214, 1); S32(0x48be0000 - 6992 + 172, 12345); } }
#endif
