// Two people in the story: the second one is a player of his own in the game's list (the one its multiplayer uses), and whatever the game does for him
// it does with him in focus: who is "the player", and which pad is read, go by that (GP + 7800).
#include "port.h"
#include "route.h"
#include "sc.h"
#include "../gen/protos.h"
#include <math.h>
#include <string.h>
#include <algorithm>
u32 handle(Ctx *c, u32 sp, u32 ped);
enum { GP = 0x48bb1d60, INFO = 0x48bde4b0, INFO_N = 352, CAMERA = 0x48bc7e30, CAM_N = 0xc10 };
#ifdef TWIN
#define ON 0
#define g_coop_here false
void coop_forget() {}
#else
volatile int g_coop;      // 0 alone, 1 the second player is wanted, 2 he is here, 3 he is to leave
#define ON (g_coop == 2 && !g_alone)
#define g_coop_here (g_coop >= 2)
#endif
static bool g_alone;      // a scene of the story: he stands aside, and it is seen whole
int g_turn;      // whose things are in the game's places now
// what the game keeps once and each of the two has his own of: his entry in the list of players (there is room for only one), his pad
struct Piece { u32 at, n; }; static const Piece kOwn[] = {{INFO, INFO_N}, {0x48bde610, 216}, {CAMERA, CAM_N}, {GP - 16976, 4}}; enum { WORDS_ = (INFO_N + 216 + CAM_N + 4) / 4 }; enum { ELSE = PORT_RAM + 0x1000 };      // the other one's, in the game's sight: it asks for the entry of a man it knows
static u32 g_lens[37];      // and what the drawing camera, which there is one of, has from it
static void turn(int k) { if (g_turn == k) return; u32 o = ELSE; for (auto &e : kOwn) for (u32 i = 0; i < e.n; i += 4, o += 4) { u32 v = L32(e.at + i); S32(e.at + i, L32(o)); S32(o, v); }
    u32 rw = L32(CAMERA + 1980), fr = rw ? L32(rw + 4) : 0, *q = g_lens; if (fr) { for (u32 i = 16; i < 144; i += 4, q++) { u32 v = L32(fr + i); S32(fr + i, *q); *q = v; } for (u32 i = 104; i < 124; i += 4, q++) { u32 v = L32(rw + i); S32(rw + i, *q); *q = v; } } g_turn = k; }
u32 coop_ped(int k) { return k == g_turn ? L32(INFO) : L32(ELSE); }
struct Turn { int was = g_turn; Turn(int k) { turn(k); } ~Turn() { turn(was); } };
static int whose(u32 ped) { return ped && ped == coop_ped(1) ? 1 : 0; }
static u32 pos(int k, int i) { u32 p = coop_ped(k), v = p ? L32(p + 1152) : 0; return (v ? v : p) + 48 + i * 4; }
static float far2(int k, u32 at) { float x = LF(pos(k, 0)) - LF(at), y = LF(pos(k, 1)) - LF(at + 4); return x * x + y * y; }
static int nearest(u32 e) { return far2(1, e + 48) < far2(0, e + 48); }
static int car_of(u32 v) { u32 d = L32(v + 900); if (d) { if (d == coop_ped(1)) return 1; if (d == coop_ped(0)) return 0; } for (int k = 0; k < 2; k++) if (u32 p = coop_ped(k); p && L32(p + 1152) == v) return k; return nearest(v); }
#ifdef TWIN
static bool match_hurt(u32, u32, u32, float) { return true; } static bool versus() { return false; }
#else
static bool match_hurt(u32 ped, u32 by, u32 how, float d); static bool versus();
#endif
static bool friends(u32 p, u32 by) { if (!by || p == by || versus()) return false; u32 a = coop_ped(0), b = coop_ped(1); if (p != a && p != b) return false; u32 o = p == a ? b : a; return by == o || ((L32(by + 72) >> 1 & 7) == 2 && L32(by + 900) == o); }      // neither hurts the other
static bool hurt(u32 ped, u32 by, u32 how, float &d) {      // what is done to a man, before it is done
#ifndef __XSDK__
    if (getenv("HURT") && (ped == L32(INFO) || ped == L32(ELSE))) LOG("hurt: %x by %x with %d: %g of %g", ped, by, how, d, LF(ped + 1252));
#endif
    extern volatile int g_lobby; if (how == 47 && (g_lobby || g_coop_here) && (ped == L32(INFO) || ped == L32(ELSE))) { d = (d - 14) * .6f; if (d <= 0) return false; }      // a fall among players: a step or a wall costs nothing
    return match_hurt(ped, by, how, d);
}
extern "C" u32 f_489474c4(Ctx *c, u32 sp, u32 r4) { return g_coop_here && r4 && r4 == L32(ELSE) ? ELSE : o_489474c4(c, sp, r4); }      // the entry of this man
// ---- pads
int g_ctl;
extern "C" u32 f_4898b448(Ctx *c, u32 sp, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) {
    u32 r = o_4898b448(c, sp, f12, f13, f14, f15, f16, f17, f18, f19); if (!ON) return r; u32 off = L16(0x48bde610 + 154);
    Turn t(1); g_ctl = 1; f_4898e288(c, sp - 256, 0x48bde610, 0, f12, f13, f14, f15, f16, f17, f18, f19); g_ctl = 0; S16(0x48bde610 + 154, off); return r;
}
// ---- he thinks as himself
extern "C" u32 f_4894a4f0(Ctx *c, u32 sp, u32 r4) { if (!ON) return o_4894a4f0(c, sp, r4); Turn t(whose(r4)); return o_4894a4f0(c, sp, r4); }
extern "C" u32 f_489253f8(Ctx *c, u32 sp, u32 r4, u32 r8, u32 r9, u32 r10, u32 r11) { if (!ON) return o_489253f8(c, sp, r4, r8, r9, r10, r11); Turn t(whose(r4)); return o_489253f8(c, sp, r4, r8, r9, r10, r11); }
#include "coop.inc"
// ---- he sees as himself: his camera follows him, and once the game has drawn its picture (the upper half) it is asked for his (the lower half)
#ifdef TWIN
static
#endif
volatile int g_view; extern bool g_playing; static u32 g_sky[7];      // which half is being drawn: 0 the whole screen, 1 the upper one, 2 the lower one
static bool apart() { return ON && g_playing && !L8(CAMERA + 0x804); }
#define F4_9 0, 0, 0, 0, 0, 0
// What the camera looks at is known to the game by the place where it is written down, and wiped there when the thing goes; the other one's camera is elsewhere at that moment, and would go on looking at a car that is no more
static bool stands(u32 e) {      // a thing that still is
    if (!e) return false; for (int i = 0; i < 2; i++) { u32 P = L32(GP - (i ? 15976 : 15972)); if (!P) continue; u32 at = L32(P), n = L32(P + 8); int size = i ? 0 : 2080; if (!size) continue; if (e >= at && e < at + n * size) return (e - at) % size == 0 && !(L8(L32(P + 4) + (e - at) / size) & 0x80); } return true;
}
static void look(int k) { u32 me = L32(INFO); if (!me || !g_coop_here) return; for (u32 o : {224, 832, 1440, 1984}) { u32 e = L32(CAMERA + o); if (e && !stands(e)) S32(CAMERA + o, me), LOG("camera %d was looking at a thing that is gone", k + 1); } u32 v = L32(me + 1152); if (v && !stands(v)) S32(me + 1152, 0); }
#if !defined __XSDK__ && !defined TWIN
void cine_cam(Ctx *, u32); void cine_look(int);
#endif
extern "C" void f_48a225a4(Ctx *c, u32 sp, u32 r4, u32 r10, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) {
    const bool two = !g_turn && apart(); if (two) g_view = 1; if (!g_turn) look(0); o_48a225a4(c, sp, r4, r10, r11, f12, f13, f14, f15, f16, f17, f18, f19);
#if !defined __XSDK__ && !defined TWIN
    cine_look(0); if (!g_turn) cine_cam(c, sp);
#endif
    if (!two) return; { Turn t(1); look(1); o_48a225a4(c, sp, r4, r10, r11, f12, f13, f14, f15, f16, f17, f18, f19);
#if !defined __XSDK__ && !defined TWIN
      cine_look(1);
#endif
    } g_view = 0;
}
static void dirty(Ctx *c, u32 sp) { u32 rw = L32(CAMERA + 1980); if (rw) f_48972d80(c, sp, L32(rw + 4)); }
extern "C" void f_48934b9c(Ctx *c, u32 sp, u32 r4, u32 r5, u32 r6, u32 r7, u32 r8, u32 r9, u32 r10, u32 r11, float f14, float f15, float f16, float f17, float f18, float f19) {
    if (apart() && !g_turn) { g_view = 1; dirty(c, sp); u32 k[] = {r4, r5, r6, r7, r8, r9, r10}; memcpy(g_sky, k, sizeof k); } o_48934b9c(c, sp, r4, r5, r6, r7, r8, r9, r10, r11, f14, f15, f16, f17, f18, f19);
}
// The finished list is not always handed over at once: it may wait for the one before it. Which half it draws goes by where it ends.
static struct End { u32 at; int view; } g_ends[4]; static u32 g_nend;
int view_of(u32 list) { int v = -1;      // -1: a list of another kind (the copy to the screen), which belongs with the one before it
    u32 best = ~0u; list &= 0x0fffffff; for (auto &e : g_ends) if (e.at >= list && e.at - list < best) best = e.at - list, v = e.view; return v; }
static void ends(int view) { u32 at = L32(0x48bc0000 + 29552) & 0x0fffffff; g_ends[g_nend++ & 3] = {at, view}; }
extern u32 g_vbls;
extern "C" u32 f_48934f28(Ctx *c, u32 sp, u32 r4, u32 r7, u32 r8, u32 r9, u32 r10, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) {
    if (!g_turn) ends(g_view); const bool half = g_view && !g_turn; u32 pace = g_vbls; if (half) g_vbls = 0; u32 r = o_48934f28(c, sp, r4, r7, r8, r9, r10, r11, f12, f13, f14, f15, f16, f17, f18, f19); if (!half) return r; g_vbls = pace;
    { Turn t(1); g_view = 2; dirty(c, sp); S32(GP + 7908, 0);      // the lights that the upper half has gathered light it alone
      u32 d = L32(GP - 23440), *k = g_sky; float x = LF(GP - 16976); (void)x; sp -= 64;
      f_48934b9c(c, sp, k[0], k[1], k[2], k[3], k[4], k[5], k[6], 0, F4_9); f_4889e7c4(c, sp, 0, F4_9); f_488907e8(c, sp, L32(GP + 8896), LF(d + 11148)); f_48890970(c, sp, L32(GP + 8896), LF(d + 11152)); f_4893608c(c, sp, 0, F4_9); f_48936138(c, sp, 0, F4_9); f_48936130(c, sp); f_48a1c9e4(c, sp, CAMERA, LF(d + 11152)); f_48936250(c, sp, 0, F4_9);
      f_489365bc(c, sp, 0, 0, 0, 0, 0, 0, 0, F4_9); f_48936f58(c, sp, 0, 0, 0, 0, 0, 0, 0, 0, F4_9); f_489366d8(c, sp, 0, 0, 0, 0, 0, 0, 0, F4_9); f_4897ee30(c, sp, 0, 0, 0, 0, 0, 0, 0, F4_9); ends(2); r = o_48934f28(c, sp, 1, 0, 0, 0, 0, 0, 0, 0, F4_9); }
    g_view = 0; return r;
}
#ifndef TWIN
#define N8_ 0, 0, 0, 0, 0, 0, 0, 0
static void born(Ctx *c, u32 sp) {
    u32 a = coop_ped(0); sp -= 512; float x = LF(a + 48), y = LF(a + 52), z = LF(a + 56), ux = LF(a + 16), uy = LF(a + 20); { u32 o = ELSE; for (auto &e : kOwn) for (u32 i = 0; i < e.n; i += 4, o += 4) S32(o, e.at == 0x48bde610 ? 0 : L32(e.at + i)); S32(ELSE, 0); }
    { u32 rw = L32(CAMERA + 1980), fr = L32(rw + 4), *q = g_lens; for (u32 i = 16; i < 144; i += 4) *q++ = L32(fr + i); for (u32 i = 104; i < 124; i += 4) *q++ = L32(rw + i); }
    Turn t(1); f_48946d60(c, sp, 0, 0, 0, 0, 0, 0, 0, 0, 0); u32 b = L32(INFO); if (!b) { LOG("no second player"); g_coop = 0; return; }
    f_48911320(c, sp, b, 2); f_48946e58(c, sp, 0, 0, 0, 0, 0, 0, N8_); SF(b + 48, x + ux * 1.2f); SF(b + 52, y + uy * 1.2f); SF(b + 56, z + .1f); f_48946ea8(c, sp, 0, 0, 0, 0, 0, 0, N8_);
    int n = 0; for (u32 i = 0; i < CAM_N; i += 4) if (L32(CAMERA + i) == a) S32(CAMERA + i, b), LOG("his camera looks at him: +%u", i), n++; (void)n;
    g_coop = 2; LOG("the second player: %x beside %x at %.1f %.1f %.1f", b, a, x, y, z);
}
static u32 car_handle(u32 v) { u32 P = L32(GP - 15972), k = (v - L32(P)) / 2080; return k << 8 | L8(L32(P + 4) + k); }
static void out(Ctx *c, u32 sp, int k, float x, float y, float z) { Turn t(k); u32 p = coop_ped(k); sc(c, sp, 0x216, {handle(c, sp, p), x, y, z}); }
static int seat(u32 v) { int n = L8(v + 565); for (int i = 0; i < n && i < 8; i++) if (!L32(v + 904 + i * 4)) return i; return -1; }
static bool alive(u32 p) { u32 s = L32(p + 2228); return LF(p + 1252) > 0 && s != 57 && s != 58 && s != 65; }
static void ride(Ctx *c, u32 sp, int k, u32 v, int s) { Turn t(k); sc(c, sp, 0x298, {handle(c, sp, coop_ped(k)), car_handle(v), s}); LOG("player %d rides along, seat %d", k + 1, s); }
static u32 g_deck;      // the boat he stands on
static u32 boat_of(u32 h) { if (!h) return 0; u32 P = L32(GP - 15972); return L8(L32(P + 4) + (h >> 8)) == (h & 255) ? L32(P) + (h >> 8) * 2080 : 0; }
static void beside(Ctx *c, u32 sp) {      // to the first one's side, or into his car
    u32 a = coop_ped(0), b = coop_ped(1), v = L32(a + 1152); S8(b + 90, (L8(b + 90) & 7) | (L8(a + 90) & 0xf8)); if (L32(b + 1152)) out(c, sp, 1, LF(b + 48), LF(b + 52), LF(b + 56) + .5f); int s = v ? seat(v) : -1;
    if (v && s >= 0) { ride(c, sp, 1, v, s); return; } if (v && L32(v + 852) == 1 && !L32(b + 1152)) { Turn t(1); g_deck = car_handle(v); out(c, sp, 1, LF(v + 48), LF(v + 52), LF(v + 56) + 1.5f); sc(c, sp, 0x2b6, {handle(c, sp, b), g_deck, 0.f, -1.2f, .9f, 0, 360.f, 28}); LOG("the second player stands on the boat"); return; } u32 e = v ? v : a; if (v) out(c, sp, 1, LF(v + 48) - LF(v + 16) * 4.5f, LF(v + 52) - LF(v + 20) * 4.5f, LF(v + 56));
    else { static const float k[][2] = {{1.2f, 0}, {-1.2f, 0}, {1, -1}, {-1, -1}, {1, 1}, {-1, 1}, {0, -1.3f}, {0, 1.3f}, {0, -.5f}}; float x = LF(a + 48), y = LF(a + 52), z = LF(a + 56), n = sqrtf(LF(a + 16) * LF(a + 16) + LF(a + 20) * LF(a + 20)), ux = n > .01f ? LF(a + 16) / n : 0, uy = n > .01f ? LF(a + 20) / n : 1;      // the first place that he can be seen in, with no wall between
        for (auto &q : k) { out(c, sp, 1, x + uy * q[0] + ux * q[1], y - ux * q[0] + uy * q[1], z - 1.f); if (ask(f_489069ac, c, sp, a, b, 0u)) break; } }
    Turn t(1); sc(c, sp, 0xcf, {handle(c, sp, b), atan2f(-LF(e + 16), LF(e + 20)) * 57.29578f}); sc(c, sp, 0x221, {}); LOG("the second player is put at the first one's side");
}
static void guns(Ctx *c, u32 sp) {      // what the first one carries
    u32 a = coop_ped(0), b = coop_ped(1); Turn t(1); u32 h = handle(c, sp, b); for (int i = 0; i < 10; i++) { u32 q = a + 1396 + i * 28; int w = L32(q + 4), n = L32(q + 16); if (w > 0 && w < 40) sc(c, sp, 0x106, {h, w, std::max(1, std::min(n, 9999))}); }
}
extern const short kSkins[]; extern const int kSkinsN; void skin_on(Ctx *, u32, u32, int);
int g_outfit = 1;
static void dress(Ctx *c, u32 sp) {      // as whoever was chosen, so that they can be told apart
    u32 a = coop_ped(0), b = coop_ped(1); if (L32(b + 1152)) return; Turn t(1); int o = g_outfit % kSkinsN; if (kSkins[o] == (s16)L16(a + 86)) o = (o + 1) % kSkinsN; skin_on(c, sp, b, kSkins[o]);
}
static void aside(Ctx *c, u32 sp, bool on) {
    if (on == g_alone) return; u32 a = coop_ped(0), b = coop_ped(1), v = L32(b + 1152); LOG(on ? "a scene: the second player stands aside" : "the second player is back");
    if (on) { bool drove = v && L32(v + 900) == b, both = v && L32(a + 1152) == v; if (v) out(c, sp, 1, LF(b + 48), LF(b + 52), LF(b + 56) + .5f); if (drove && both) { out(c, sp, 0, LF(a + 48), LF(a + 52), LF(a + 56) + .5f); S32(a + 2196, 0x12); ask(f_4892ba54, c, sp, a, v); LOG("the first one takes the wheel: %x", L32(v + 900)); } Turn t(1); f_48946e58(c, sp, 0, 0, 0, 0, 0, 0, N8_); }
    else { Turn t(1); f_48946ea8(c, sp, 0, 0, 0, 0, 0, 0, N8_); } g_alone = on; if (!on) { beside(c, sp); if (L16(a + 86) == L16(b + 86)) dress(c, sp); }
}
u32 handle(Ctx *, u32, u32); 
#include "match.inc"
void coop_ask(bool on) { g_coop = on ? 1 : g_coop == 2 ? 3 : 0; }
void coop_forget() { turn(0); S32(ELSE, 0); g_alone = false; if (g_coop == 2) g_coop = 1; else if (g_coop == 3) g_coop = 0; }      // the game begins anew, with one player
int g_quiet[2]; bool g_call; Pad g_hands[2]; enum { CASH = 172 };
void coop_frame(Ctx *c, u32 sp) {      // on the game's thread, each time it looks at the first pad
    sp -= 1024;
#ifndef __XSDK__
    { static double t = getenv("COOPCUT") ? atof(getenv("COOPCUT")) : 0; static bool in; double n = plat_ns() / 1e9; if (t && n > t && !in) in = true, S8(CAMERA + 0x804, 1), S8(CAMERA + 0x804, 1); if (in && n > t + 5) t = 0, in = false, S8(CAMERA + 0x804, 0); }
#endif
    static int calm; bool scene = L8(CAMERA + 0x804) != 0; calm = g_playing && !scene && LF(CAMERA + 2644) < 10 ? calm + 1 : 0; for (int &q : g_quiet) if (q) q--;
    if (g_coop == 3) { if (!g_alone) { g_coop = 2; aside(c, sp, true); } g_coop = 0; }
    if (g_coop == 1 && calm > (g_match ? 2 : 20) && alive(coop_ped(0))) { if (coop_ped(1)) { g_coop = 2; g_alone = true; aside(c, sp, false); dress(c, sp); guns(c, sp); return; } born(c, sp); if (g_coop == 2) dress(c, sp), guns(c, sp), beside(c, sp); return; } if (g_coop < 2) return; u32 a = coop_ped(0), b = coop_ped(1); if (!a || !b) return;
    if (scene) aside(c, sp, true); else if (g_alone && calm > 3 && alive(a)) aside(c, sp, false); if (g_alone) return;
    if (match_frame(c, sp)) return;
    { static s32 last; static bool any; s32 x = L32(INFO + CASH), y = L32(ELSE + CASH); if (any) x += y - last; last = x; any = true; S32(INFO + CASH, x); S32(ELSE + CASH, x); }      // one purse
    { static int down_; if (!alive(b)) { if (++down_ > 110) { down_ = 0; { Turn t(1); u32 q = sp + 64; SF(q, LF(a + 48)); SF(q + 4, LF(a + 52)); SF(q + 8, LF(a + 56)); SF(q + 12, 0); u32 area = L32(GP - 1044); f_48967f30(c, sp, b, q, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0); S32(GP - 1044, area); SF(b + 1252, 100); } dress(c, sp); guns(c, sp); beside(c, sp); LOG("the second player is up again"); } return; } down_ = 0; }
    if (g_deck) { u32 v = boat_of(g_deck); if (!v || L32(a + 1152) != v || !alive(b)) { u32 h = g_deck; g_deck = 0; if (alive(b)) { Turn t(1); sc(c, sp, 0x2b7, {handle(c, sp, b)}); } (void)h; beside(c, sp); return; } }
    { static int away; float x = LF(pos(0, 0)) - LF(pos(1, 0)), y = LF(pos(0, 1)) - LF(pos(1, 1)); static u32 area; u32 now = L32(GP - 1044); if (now != area && calm > 5) area = now, away = 100;      // through a door, together
      { u32 v = L32(a + 1152); static int adrift; bool boat = v && L32(v + 852) == 1 && L32(v + 900) == a && !g_deck && !L32(b + 1152) && x * x + y * y > 12.f * 12; adrift = boat ? adrift + 1 : 0; if (adrift > 40) adrift = 0, away = 100; }
      away = away >= 100 ? away : (!g_deck && x * x + y * y > 220.f * 220 || LF(b + 56) < LF(a + 56) - 40) && alive(a) ? away + 1 : 0; if (away > 20 || (g_call && alive(a) && x * x + y * y > 36)) away = 0, beside(c, sp); g_call = false; }
    static u32 was[2]; for (int k = 0; k < 2; k++) { u32 n = g_hands[k].buttons & ~was[k]; was[k] = g_hands[k].buttons; if (!(n & PAD_Y) || g_quiet[k]) continue; u32 me = coop_ped(k), he = coop_ped(!k), v = L32(he + 1152); if (L32(me + 1152) || !v || L32(v + 900) != he || !alive(me) || far2(k, v + 48) > 36) continue; int s = seat(v); if (s >= 0) g_quiet[k] = 30, ride(c, sp, k, v, s); }
#ifndef __XSDK__
    { static const char *tp = getenv("COOPTP"); float t, x, y, z; int n = 0; if (tp && sscanf(tp, "%f,%f,%f,%f%n", &t, &x, &y, &z, &n) == 4 && plat_ns() / 1e9 > t) { tp += n; if (*tp == '/') tp++; else tp = nullptr; out(c, sp, 1, x, y, z); LOG("the second one is taken to %.0f %.0f %.0f", x, y, z); } }
    { static const char *hp = getenv("COOPHP"); float t; if (hp && sscanf(hp, "%f", &t) == 1 && plat_ns() / 1e9 > t) { hp = nullptr; sc(c, sp, 0x14b, {handle(c, sp, b), 0}); } }
    if (getenv("COOPLOG")) { static u32 n; if (++n % 8 == 0) for (int k = 0; k < 2; k++) { u32 p = coop_ped(k); Turn t(k); LOG("p%d at %.1f %.1f %.1f health %g state %d car %x cam %.1f %.1f money %d stars %d", k, LF(p + 48), LF(p + 52), LF(p + 56), LF(p + 1252), L32(p + 2228), L32(p + 1152), LF(CAMERA + 48), LF(CAMERA + 52), L32(INFO + CASH), L32(p + 2320)); } }
#endif
}
#endif
// The station a mission asks for, from a given moment of it. When the radio happened to be on that very station already the game noted where it was over where it had to go, and the opening began with another song.
extern "C" void f_4888853c(Ctx *c, u32 sp, u32 r4, u32 r5, u32 r6) { o_4888853c(c, sp, r4, r5, r6); if (L8(r4) && r6 != ~0u && (r5 & 0xff) < 113 && L8(r4 + 1398) == (r5 & 0xff)) S8(r4 + 1398, 0x71); }
// The traffic comes into being, and goes, this much farther away than on the little screen, where a car could appear three houses ahead
static const u32 kFar = 0x48bc7e30 + 1952; static float g_traffic = 1.7f;
struct Farther { float was; Farther() { was = LF(kFar); SF(kFar, was * g_traffic); } ~Farther() { SF(kFar, was); } };
#if !defined __XSDK__ && !defined TWIN
static void traffic_log() { static u8 had[256]; static const bool on = getenv("CARS"); if (getenv("FARK")) g_traffic = atof(getenv("FARK")); if (!on) return; u32 P = L32(0x48bb1d60 - 15972), n = std::min<u32>(L32(P + 8), 256); for (u32 i = 0; i < n; i++) { bool in = !(L8(L32(P + 4) + i) & 0x80); u32 v = L32(P) + i * 2080; if (in && !had[i]) { float dx = LF(v + 48) - LF(kFar - 1952 + 48), dy = LF(v + 52) - LF(kFar - 1952 + 52), d = sqrtf(dx * dx + dy * dy), fx = LF(kFar - 1952), fy = LF(kFar - 1952 + 4); (void)fx; (void)fy; float hx = LF(0x48bc7e30 + 92), hy = LF(0x48bc7e30 + 96); LOG("new car %u at %.0f m, ahead %.2f, times %.2f", i, d, (dx * hx + dy * hy) / d, LF(kFar)); } if (!in && had[i]) LOG("car %u gone", i); had[i] = in; } }
#endif
extern "C" void f_48b411bc(Ctx *c, u32 sp, u32 r7, u32 r8, u32 r9, u32 r10, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) { Farther f; o_48b411bc(c, sp, r7, r8, r9, r10, r11, f12, f13, f14, f15, f16, f17, f18, f19); }
extern "C" void f_48b412d8(Ctx *c, u32 sp, u32 r7, u32 r8, u32 r9, u32 r10, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) { { Farther f; o_48b412d8(c, sp, r7, r8, r9, r10, r11, f12, f13, f14, f15, f16, f17, f18, f19); }
#if !defined __XSDK__ && !defined TWIN
    traffic_log();
#endif
}
// A car keeps its real shape until it is far off; the plain one the little screen made do with took its place fifty metres away
static float g_carlod = 2.6f;
extern "C" void f_48946158(Ctx *c, u32 sp, u32 r4) {
    o_48946158(c, sp, r4); float m = LF(kFar);
#if !defined __XSDK__ && !defined TWIN
    if (getenv("CARLOD")) g_carlod = atof(getenv("CARLOD")); static int n; if (n++ % 600 == 0) LOG("cars: x%.3f, near %.1f, far %.1f, big %.1f, people %.1f", m, sqrtf(LF(GP + 8916)), sqrtf(LF(GP + 8932)), sqrtf(LF(GP + 8928)), sqrtf(LF(GP + 8936)));
#endif
    float near_ = 50 * m * g_carlod, far_ = std::max(110 * m, near_ * 1.35f); SF(GP + 8916, near_ * near_); SF(GP + 8928, near_ * near_); SF(GP + 8932, far_ * far_);
}
// The game cut each triangle of the town that came near the eye into pieces, since the little machine dropped whatever reached too far off its screen; ours cuts by itself. A strip goes out whole, so that what is painted on a wall and the wall stay in one plane
extern "C" void f_48a09b2c(Ctx *c, u32 sp, u32 r4, u32 r5) {
#if !defined __XSDK__ && !defined TWIN
    static const bool cut = getenv("CUTS"); static u32 n; if (++n % 20000 == 1) LOG("strips near the eye: %u", n); if (cut) { o_48a09b2c(c, sp, r4, r5); return; }
#endif
    if (r5 > 2) f_48a094d8(c, sp, r4, r5 - 2, 0);
}
extern "C" void f_48a09cf4(Ctx *c, u32 sp, u32 r4, u32 r5) {
#if !defined __XSDK__ && !defined TWIN
    static const bool cut = getenv("CUTS"); static u32 n; if (++n % 5000 == 1) LOG("loose strips near the eye: %u", n); if (cut) { o_48a09cf4(c, sp, r4, r5); return; }
#endif
    if (r5 > 2) f_48a09a34(c, sp, r4, r5 - 2);
}
// The wheels are chosen by their own distances, and beyond the last there were none: they go with the car
extern "C" u32 f_48945930(Ctx *c, u32 sp, u32 r4, u32 r10, u32 r11, float f16, float f17, float f18, float f19) { float d = LF(GP + 6572); SF(GP + 6572, d / (g_carlod * g_carlod)); u32 r = o_48945930(c, sp, r4, r10, r11, f16, f17, f18, f19); SF(GP + 6572, d); return r; }
// the game's own big words ("Wasted!") stay away in a match: it says who fell with its own, one to each half
extern "C" float f_48ab9448(Ctx *c, u32 sp, u32 r4, u32 r5, u32 r6, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) {
    if (versus()) return 0;
    return o_48ab9448(c, sp, r4, r5, r6, r11, f12, f13, f14, f15, f16, f17, f18, f19);
}
