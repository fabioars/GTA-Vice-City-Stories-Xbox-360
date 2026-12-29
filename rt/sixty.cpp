// Sixty pictures a second. The game waits for two of the screen's refreshes; it measures its own time, but a few things
// in it go by the picture. What needs care, and where, was learnt from ThirteenAG's Fusion Fix (its notes and tests).
#include "rt.h"
#include "../gen/protos.h"
#include "patch.h"
#include <vector>
u32 g_vbls = 1, g_ride; bool g_sixty = true; float g_fov = 1;
#define NOW L32(0x48bb3b4c)
static bool sixty() { return g_vbls < 2; }
extern "C" float aim_share(void) { return sixty() ? std::min(2.f, LF(0x48bb3b5c) * .6f) : 1; }      // the step's unit is a 50th of a second
// Someone shooting from a vehicle fires each picture: once a 30th of a second, then.
extern "C" void f_48a45338(Ctx *c, u32 sp, u32 r4,u32 r5,u32 r6,u32 r8,u32 r9,u32 r10,u32 r11,float f13,float f14,float f15,float f16,float f17,float f18,float f19) { if (g_ride) { g_ride = 0; static u32 now, before; if (NOW != now) before = now, now = NOW; if (sixty() && now * 3 / 100 == before * 3 / 100) return; } return o_48a45338(c, sp, r4,r5,r6,r8,r9,r10,r11,f13,f14,f15,f16,f17,f18,f19); }
// A plane at rest is held still unless its pedal is down; theirs is the throttle. (Five: a plane; status four: left by its driver.)
extern "C" float rest_pedal(u32 v, float gas) { return L32(v + 0x354) == 5 && (L32(v + 0x48) >> 4 & 31) != 4 ? LF(v + 0x78c) : gas; }
extern "C" float view_angle(float deg) { if (L8(0x48bc7e30 + 0x804) || g_fov == 1) return deg; return std::max(1.f, std::min(150.f, deg * g_fov)); }      // not in the story's scenes
// ---- missions whose scripts add a fixed amount each time round
struct Step { const char *name; u8 op; float from; }; static const Step kSteps[] = {{"PHI_A2", 8, .015f}, {"DIA_C2", 10, .06f}, {"LOU_B1", 10, .04f}, {"LOU_B1", 10, .03f}, {"LOU_B1", 10, .01f}, {"UMB_B2", 8, .005f}, {"GON_C4", 8, .005f}, {"RENC7", 8, 0}};
struct Fix { u32 at; int size; u32 was, now; }; static std::vector<Fix> g_fixes; static bool g_fixed, g_concert, g_playing, g_landing;
static u32 rd(u32 a, int n) { u32 v = 0; for (int i = 0; i < n; i++) v |= L8(a + i) << i * 8; return v; } static void wr(u32 a, int n, u32 v) { for (int i = 0; i < n; i++) S8(a + i, v >> i * 8 & 255); }
static void fixes(bool on) { for (auto &f : g_fixes) { u32 from = on ? f.was : f.now, to = on ? f.now : f.was; if (rd(f.at, f.size) == from) wr(f.at, f.size, to); } g_fixed = on; }
static bool named(u32 a, const char *s) { for (;; s++, a++) { if (L8(a) != (u8)*s) return false; if (!*s) return true; } }
extern "C" void mission_begins(void) {
    g_fixes.clear(); g_concert = g_playing = g_landing = false; u32 base = L32(0x48baab84) + L32(0x48bb3ca4), n = L32(0x48bb3cb0); if (base < RAM_BASE || n > 0x200000 || base + n > RAM_END) return;
    u32 q = base; if (rd(q, 2) == 0x1ea) q += 2; if (rd(q, 3) != 0x0a0238) return; q += 3; g_concert = named(q, "RENC7"); g_landing = named(q, "LAN_C1"); { char s[16] = {}; for (int i = 0; i < 15; i++) s[i] = L8(q + i); LOG("mission %s", s); }
    auto add = [&](u32 at, int size, u32 now) { g_fixes.push_back({at, size, rd(at, size), now}); };
    for (auto &s : kSteps) if (named(q, s.name)) { u32 want = s.from ? F2U(s.from) : 0x3f400409, hit = 0; int k = 0; for (u32 a = base; a + 9 < base + n; a++) if (L8(a) == s.op && !L8(a + 1) && rd(a + 5, 4) == want) hit = a + 5, k++; if (k == 1) add(hit, 4, want - 0x800000); else LOG("mission %s: step %g found %d times", s.name, s.from, k); }      // half of it
    if (named(q, "GON_C4")) { static const u8 p[12] = {0x2f, 4, 0x11, 8, 0x58, 0x1b, 0x4c, 1, 0x11, 8, 0x58, 0x1b}; for (u32 a = base; a + 12 < base + n; a++) { int i = 0; while (i < 12 && L8(a + i) == p[i]) i++; if (i == 12) { add(a + 4, 2, 14000); add(a + 10, 2, 14000); break; } } }
    if (named(q, "LAN_C10")) { int k = 0; u32 hit = 0; for (u32 a = base; a + 6 < base + n; a++) if (L8(a) == 11 && !L8(a + 1) && L8(a + 5) == 11) hit = a + 5, k++; if (k == 1) add(hit, 1, 44); }
    fixes(sixty());
#ifndef __XSDK__
    if (getenv("MDUMP")) { char b[64]; snprintf(b, 64, "/tmp/vcs/m_%08x_%d.bin", base, (int)(NOW & 0xffffff)); u32 s0 = L32(0x48baab84); FILE *o = fopen(b, "wb"); for (u32 a = s0; a < base + n; a++) fputc(L8(a), o); fclose(o); LOG("script from %08x, mission at +%x", s0, base - s0); }
#endif
}
extern "C" void mission_began(u32 script) { if (g_landing && sixty()) S32(script + 0x200, NOW + 200); g_landing = false; }      // the player lands before the scene poses him
static bool on_mission() { u32 s = L32(0x48baab84), o = L32(0x48bb3c80); return s && o && o < 0x200000 && L32(s + o) == 1; }
void sixty_frame(Ctx *c, u32 sp) {      // once for each time the game looks at the pad
    bool slow = false; if (g_concert) { if (!on_mission()) { if (g_playing) g_concert = false; } else { g_playing = true; u32 t = L32(0x48baf748), a = sp - 256; if (t) { static const char k[] = "REN7_O9"; for (int i = 0; i < 8; i++) S8(a + i, k[i]); slow = f_489f64fc(c, a - 64, t, a, 0, 0, 0) & 255; } } }      // the concert goes by the picture throughout
    u32 v = g_sixty && !slow ? 1 : 2; if (v != g_vbls) { g_vbls = v; fixes(v < 2); LOG("%d pictures a second", v < 2 ? 60 : 30); }
}

// A half of a divided screen is twice as wide as the screen the game knows: more is seen to the sides, and what is out of sight is reckoned with that
extern int g_split; static const float WIDE = 1.55f;
#ifdef TWIN
#define HALVES g_split
#else
extern volatile int g_view;
#define HALVES (g_split || g_view)      // two programs, or two people in the story (coop.cpp)
#endif
extern "C" void f_4893a7a4(Ctx *c, u32 sp, u32 r4, u32 r5, float f12, float f13) { if (HALVES) f12 *= WIDE, f13 *= 2; o_4893a7a4(c, sp, r4, r5, f12, f13); }
extern "C" void f_48a1db40(Ctx *c, u32 sp, u32 r4) {
    if (!HALVES) { o_48a1db40(c, sp, r4); return; } const u32 F = 0x48bb1d60 - 16976, W = 0x48bb1d60 - 8744; float f = LF(F), t = tanf(f * .00872665f); u32 w = L32(W), h = L32(W + 4);
    float a = atanf(t * WIDE), b = atanf(t * WIDE / 2 * 9 / 16 * 1.02f); SF(F, a / .00872665f); S32(W, 10000); S32(W + 4, (u32)(10000 * b / a)); o_48a1db40(c, sp, r4); SF(F, f); S32(W, w); S32(W + 4, h);
}
