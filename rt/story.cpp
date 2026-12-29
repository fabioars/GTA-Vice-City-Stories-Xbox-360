// What the port's own menus ask of the game: a new campaign, a saved one, saving by itself.
#include "rt.h"
#include "../gen/protos.h"
#include "sc.h"
#include <math.h>
#include <stdlib.h>
#include <algorithm>
#include "port.h"
extern volatile int g_match;
#define GP 0x48bb1d60u
#define MENU 0x48bc9100u
#define CAMERA 0x48bc7e30u
int g_want; std::string g_want_save;
std::string g_pick;      // the saving window takes this one without asking (save.cpp)
// ---- the game's script commands, called from here: a script of our own that is never run, its words written as they are needed
enum { SC = PORT_RAM, SC_IP = PORT_RAM + 0x300, SC_SP = 512 }; s32 sc_out[8];
u32 sc(Ctx *c, u32 sp, u32 op, std::initializer_list<Arg> in, int out) {
    u32 base = L32(0x48baab84); if (!base) return 0; static bool ready; if (!ready) { ready = true; gzero(SC, 536); f_488623ec(c, sp, SC, 0, 0, 0, 0, 0); }
    u32 q = SC_IP; auto b = [&](u32 v) { S8(q, v); q++; }; auto w = [&](u32 v) { for (int i = 0; i < 4; i++) b(v >> i * 8 & 255); }; b(op & 255); b(op >> 8);
    for (const Arg &a : in) if (a.s) { b(10); for (const char *s = a.s; ; s++) { b((u8)*s); if (!*s) break; } } else if (a.f) b(9), w(F2U(a.v)); else b(6), w(a.i);
    for (int i = 0; i < out; i++) b(13 + i), S32(SC + 84 + i * 4, 0); S32(SC + 16, SC_IP - base); S32(SC + 512, 0); S8(SC + 521, 0); S8(SC + 526, 0);
    u32 was = L32(0x48bb1d60 + 7952); S32(0x48bb1d60 + 7952, SC); f_488625e8(c, sp - SC_SP, SC, 0); S32(0x48bb1d60 + 7952, was); for (int i = 0; i < out && i < 8; i++) sc_out[i] = L32(SC + 84 + i * 4); if (L32(SC + 16) + base != q) LOG("command %04x: read %d of %d bytes", op, L32(SC + 16) + base - SC_IP, q - SC_IP); return L8(SC + 520);
}
extern "C" u32 f_48ab5fcc(Ctx *c, u32 sp, u32 r7, u32 r8, u32 r9, u32 r10, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) {      // the game looks for a saved one to go on with: the first menu has already asked
    LOG("the first menu wants %d %s", g_want, g_want_save.c_str());
#ifdef TWIN
    g_want = 3;
#endif
    if (g_want == 3) g_want_save = "LOBBY"; else if (g_want != 2) return 0; to_guest(0x48bc0000 + 760, g_want_save.c_str(), g_want_save.size() + 1); S8(GP - 2240, 0); return 1;
}
void coop_forget();
extern "C" u32 f_488690ac(Ctx *c, u32 sp, u32 r4, u32 r7, u32 r8, u32 r9, u32 r10, u32 r11) { coop_forget(); u32 r = o_488690ac(c, sp, r4, r7, r8, r9, r10, r11); LOG("scripts begin, from a saved one: %u, %u", r4 & 255, r); return r; }
extern "C" u32 f_48ab513c(Ctx *c, u32 sp, u32 r10, u32 r11, float f13, float f14, float f15, float f16, float f17, float f18, float f19) { u32 r = o_48ab513c(c, sp, r10, r11, f13, f14, f15, f16, f17, f18, f19); LOG("the saved game is %s", r & 255 ? "in" : "refused"); g_sets_new = true; int n = 0; for (u32 q = L32(GP + 7956); q && n < 128; q = L32(q)) n++; LOG("dev: missions %d, %d scripts, chain %d", L32(GP + 8136), n, L32(L32(0x48baab84) + 24)); return r; }

static u32 info() { return 0x48bde4b0u + L8(GP + 7800) * 352; }
u32 handle(Ctx *c, u32 sp, u32 ped) { return f_48b67368(c, sp, L32(GP - 15976), ped); }
static bool on_mission() { u32 s = L32(0x48baab84), o = L32(0x48bb3c80); return s && o && o < 0x200000 && L32(s + o) == 1; }
static bool cutscene() { return L8(CAMERA + 0x804) != 0; } static float fade() { return LF(CAMERA + 2644); }
// ---- the port's settings, told to the game; what is changed in the game's own menu comes back
#define PREFS L32(GP + 5876)
static void sets_give(Ctx *c, u32 sp) { u32 p = PREFS; if (!p) return; S32(p + 12, g_bright); S32(p + 32, g_sfx); S32(p + 28, g_music); S8(p + 8, g_subs); S8(GP - 16129, g_invert); ask(f_48a060bc, c, sp, g_sfx); ask(f_48a0605c, c, sp, g_music); }
static void sets_take() { u32 p = PREFS; if (!p) return; int b = L32(p + 12), s = L32(p + 32), m = L32(p + 28); bool u = L8(p + 8), v = L8(GP - 16129); if (b == g_bright && s == g_sfx && m == g_music && u == g_subs && v == g_invert) return; g_bright = b; g_sfx = s; g_music = m; g_subs = u; g_invert = v; config(true); }
// ---- saving by itself: the game's own way of putting all it knows in one piece, into memory of the port's, and then a file of its own
static bool g_catch; void save_later(const std::string &id, u32 g, u32 size, const std::string &title);
extern "C" void f_48ab5cc4(Ctx *c, u32 sp, u32 r4, u32 r10, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) {
    if (!g_catch) { o_48ab5cc4(c, sp, r4, r10, r11, f12, f13, f14, f15, f16, f17, f18, f19); return; } save_later("S92FA", L32(r4 + 4), L32(r4 + 8), gstr(r4 + 176));
}
#define VAR(n) (L32(0x48baab84) + (n) * 4)      // a variable of the game's script
// Runs a part of the game's script to its RETURN, as if called from one of our own.
static void part(Ctx *c, u32 sp, u32 at) {
    u32 base = L32(0x48baab84), q = SC_IP; sc(c, sp, 0x5a, {}, 2); const u8 b[10] = {0x7b, 3, 0, 0, 8, 6, (u8)at, (u8)(at >> 8), (u8)(at >> 16), (u8)(at >> 24)}; for (u8 x : b) S8(q, x), q++; u32 end = q - base;
    S16(SC + 516, 0); S32(SC + 508, 0); S32(SC + 512, 0); S32(SC + 16, SC_IP - base); u32 was = L32(GP + 7952); S32(GP + 7952, SC);
    int n = 0; do { f_488625e8(c, sp - SC_SP, SC, 0); } while ((L32(SC + 16) ^ end) & 0x3fffff && ++n < 4000); S32(GP + 7952, was); S16(SC + 516, 0); S32(SC + 508, 0); if (n >= 4000) LOG("part %d of the script did not return", at);
}
static bool save_now(Ctx *c, u32 sp) {
    u32 p = f_48960424(c, sp); if (L32(GP - 1044)) return false;      // not inside a building: there the game would want to know which
    // what the script of a safe house notes down first
    u32 h = L32(VAR(782)); s32 in[2] = {(s32)L32(VAR(281)), (s32)L32(VAR(282))}; S32(VAR(4), 1); S32(VAR(789), 1); S32(VAR(281), -1); S32(VAR(282), -1); SF(VAR(284), LF(p + 48)); SF(VAR(285), LF(p + 52)); SF(VAR(286), LF(p + 56)); sc(c, sp, 0x4d5, {LF(p + 48), LF(p + 52), LF(p + 56), 0, 1});
    float turn = LF(VAR(287)); { float a = atan2f(-LF(p + 16), LF(p + 20)) * 57.29578f; SF(VAR(287), a < 0 ? a + 360 : a); } part(c, sp, 50359); sc(c, sp, 0x2fe, {h}, 1); S32(VAR(275), sc_out[0]); S32(VAR(276), L32(info() + 172)); sc(c, sp, 0x5a, {}, 2); S32(VAR(2168), sc_out[0]); S32(VAR(2167), sc_out[1]);
    bool ok = false; auto back = [&] { S32(VAR(4), 0); S32(VAR(789), 0); S32(VAR(281), in[0]); S32(VAR(282), in[1]); SF(VAR(287), turn); return ok; };
    if (L32(GP - 2260) || (s32)L32(GP - 2236) >= 0) return back(); S32(GP - 2260, PORT_RAM + 0x10000); S32(GP - 2256, PORT_RAM + 0x100000); u32 e = L32(0x48bc0000 + 29552 + 12);
    g_catch = true; ask(f_48ab6e88, c, sp); g_catch = false; S32(0x48bc0000 + 29552 + 12, e); f_48ab50bc(c, sp); autosaved(); ok = true; return back();
}
static void save_watch(Ctx *c, u32 sp, bool free_) {      // after each mission passed, once the player is on his own again
    static int was = -1, calm; int n = L32(GP + 8136); static bool due; if (was < 0 || n < was || n > was + 3) was = n; if (n != was) was = n, due = true; if (!due || !g_autosave) { due = due && g_autosave; return; }
    if (!free_ || on_mission()) { calm = 0; return; } if (++calm < 90) return; calm = 0; if (!save_now(c, sp)) return; due = false; LOG("saving by itself after mission %d", n);
}
static int chains() { int n = 0; for (int i = 6; i < 18; i++) n += std::max(0, (s32)L32(VAR(i))); return n; }
// ---- cheats
bool g_cheat[CH_ONOFF]; int g_tempo = 1, g_skies; volatile int g_stars, g_hour; Stat g_stat; struct Ask { int k, v; }; static std::vector<Ask> g_asks; static pthread_mutex_t M = PTHREAD_MUTEX_INITIALIZER;
// ---- anyone in the city, as the player: the way the game changes his clothes, with the model picked by its number
static int g_force = -1; enum { MODELS = GP + 24, MODELS_N = GP + 7656 };
extern "C" u32 f_48aec930(Ctx *c, u32 sp, u32 r4, u32 r5) { if (g_force < 0) return o_48aec930(c, sp, r4, r5); if (r5) S32(r5, g_force); return L32(L32(MODELS) + g_force * 4); }
void skin_on(Ctx *c, u32 sp, u32 ped, int id) {
    if (id <= 0 || id >= (int)L32(MODELS_N) || !L32(L32(MODELS) + id * 4) || (s16)L16(ped + 86) == id) return; sp -= 64; S32(sp, 0x00726c70); g_force = id; ask(f_4890ee04, c, sp - 64, ped, sp); g_force = -1; f_48a11208(c, sp - 64); ask(f_48ad3610, c, sp - 64, 0u); f_48a11214(c, sp - 64, 0, 0); f_4890ef00(c, sp - 64, ped); LOG("now of model %d", (s16)L16(ped + 86));
}
#ifdef __XSDK__
#define FLIP 0.f
#else
#define FLIP (getenv("FLIP") ? 180.f : 0.f)
#endif
void cheat_ask(int k, int v) { Lock l(M); g_asks.push_back({k, v}); }
static const struct { int id; const char *n; } kCars[] = {{170, "Splitz-6 ATV"}, {171, "Admiral"}, {172, "Cheetah"}, {173, "Little Willie"}, {174, "Baggage Handler"}, {175, "Banshee"}, {176, "Perennial"}, {177, "Blista Compact"}, {178, "BMX"}, {179, "Mountain Bike"}, {180, "Bobcat"}, {181, "Bulldozer"}, {182, "Burrito"}, {183, "Cabbie"}, {184, "Caddy"}, {185, "Cuban Speeder"}, {186, "Polaris V8"}, {187, "Deluxo"}, {188, "Armadillo"}, {189, "Air Ambulance"}, {190, "WinterGreen"}, {191, "VCPD WinterGreen"}, {192, "Esperanto"}, {193, "FBI Washington"}, {194, "Fire Truck"}, {195, "Glendale"}, {196, "Greenwood"}, {197, "Hermes"}, {198, "Bovver'64"}, {199, "Idaho"}, {200, "Landstalker"}, {201, "Manana"}, {202, "Ventoso"}, {203, "Oceanic"}, {204, "VCPD Cheetah"}, {205, "Sanchez"}, {206, "Stallion"}, {207, "VCPD Cruiser"}, {208, "Domestobot"}, {209, "Patriot"}, {210, "Pony"}, {211, "Sentinel"}, {212, "PCJ-600"}, {213, "Maverick"}, {214, "Reefer"}, {215, "Speeder"}, {216, "Linerunner"}, {217, "Walton"}, {218, "Barracks OL (black)"}, {219, "Predator"}, {220, "Flatbed"}, {221, "Barracks OL"}, {222, "Biplane"}, {223, "Moonbeam"}, {224, "Rumpo"}, {225, "Yola"}, {226, "Taxi"}, {227, "Ambulance"}, {228, "Stretch"}, {229, "Faggio"}, {230, "Quad"}, {231, "Biker Angel"}, {232, "Freeway"}, {233, "JetSki"}, {234, "VCPD Enforcer"}, {235, "Boxville"}, {236, "Benson"}, {237, "Coach"}, {238, "Mule"}, {239, "Voodoo"}, {240, "Securicar"}, {241, "Trashmaster"}, {243, "Yankee"}, {244, "Mr. Whoopee"}, {245, "Sandking"}, {246, "Rhino"}, {247, "Dinghy"}, {248, "Marquis"}, {249, "Rio"}, {250, "Tropic"}, {251, "Forklift"}, {252, "Streetfighter"}, {253, "Virgo"}, {254, "Stinger"}, {255, "BF Injection"}, {256, "Phoenix"}, {257, "Squallo"}, {258, "Jetmax"}, {259, "Mesa Grande"}, {260, "VCN Maverick"}, {261, "VCPD Maverick"}, {262, "Sparrow"}, {263, "Sea Sparrow"}, {264, "Violator"}, {265, "Cholo Sabre"}, {266, "Comet"}, {267, "Cuban Hermes"}, {268, "FBI Rancher"}, {269, "Gang Rancher"}, {270, "Infernus"}, {271, "Regina"}, {272, "Sabre"}, {273, "Sabre Turbo"}, {274, "Sentinel XS"}, {275, "Hunter"}, {276, "Washington"}, {277, "Coast Guard"}, {278, "Skimmer"}, {279, "VCPD Chopper"}};      // in the order of their photos
int cheat_cars() { return sizeof kCars / sizeof *kCars; } const char *cheat_car(int k) { return kCars[k].n; } int car_id(int k) { return kCars[k].id; }
bool car_road(int k) { static const short no[] = {173, 185, 188, 189, 198, 208, 213, 214, 215, 219, 222, 225, 233, 247, 248, 249, 250, 257, 258, 260, 261, 262, 263, 264, 275, 277, 278, 279}; for (int i : no) if (i == kCars[k].id) return false; return true; }
static void set8(int off, bool on, bool *was) { if (on != *was) { S8(GP + off, on); *was = on; } }
static void guns(Ctx *c, u32 sp, u32 h, std::initializer_list<std::pair<int, int>> l) { for (auto &e : l) { sc(c, sp, 0x106, {h, e.first, e.second}); } }
static void cheats(Ctx *c, u32 sp, u32 p, bool free_) {
    u32 h = handle(c, sp, p), v = f_489602c8(c, sp); static bool god, green, mad, riot, black, armed, tough; static int clock_ = -1, tempo = 1;
    if (g_cheat[CH_GOD] != god) { god = g_cheat[CH_GOD]; sc(c, sp, 0x1b1, {h, god, god, god, god, god}); } if (god && LF(p + 1252) > 0) SF(p + 1252, std::max(LF(p + 1252), 100.f));
    if (g_cheat[CH_AMMO]) for (int i = 0; i < 10; i++) { u32 w = p + 1396 + i * 28; u32 t = L32(w + 4); if (t && t < 60 && (s32)L32(w + 16) > 0 && (s32)L32(w + 16) < 500) S32(w + 16, 500); }
    if (g_cheat[CH_LAW] && L32(p + 2320)) sc(c, sp, 0x9b, {h});
    if (v) { if (g_cheat[CH_TOUGH]) SF(v + 636, LF(v + 632)), tough = true; (void)tough; }
    set8(-8160, g_cheat[CH_GREEN], &green); set8(5480, g_cheat[CH_MAD], &mad); set8(-3212, g_cheat[CH_BLACK], &black); set8(-11828, g_cheat[CH_ARMED], &armed); if (g_cheat[CH_RIOT] != riot) { riot = g_cheat[CH_RIOT]; ask(f_48989c58, c, sp); }
    static bool grip; set8(1778, g_cheat[CH_GRIP], &grip);
    if (g_cheat[CH_CLOCK]) { if (clock_ < 0) clock_ = L8(GP + 7648) * 60 + L8(GP + 7649); else if (L8(GP + 7648) * 60 + L8(GP + 7649) != clock_) f_48941948(c, sp, clock_ / 60, clock_ % 60); } else clock_ = -1;
    if (g_tempo != tempo) { tempo = g_tempo; SF(GP + 7672, tempo == 0 ? .5f : tempo == 2 ? 1.6f : 1.f); } else if (tempo != 1 && free_) SF(GP + 7672, tempo == 0 ? .5f : 1.6f);
#if !defined __XSDK__ && !defined TWIN
    if (getenv("GUNS")) { static u32 t0, at; u32 t = plat_ms(); if (!t0 && t > 20000) t0 = t, cheat_ask(CH_GUN1 + atoi(getenv("GUNS")) - 1, 0); if (t - at > 500) { at = t; std::string o; for (int i = 0; i < 10; i++) o += " " + std::to_string(L32(p + 1396 + i * 28 + 4)); LOG("guns:%s slot %d", o.c_str(), L8(p + 1929)); } }
#endif
    std::vector<Ask> q; { Lock l(M); q.swap(g_asks); }
    for (auto &a : q) switch (a.k) {
    case CH_STARS: if (a.v) sc(c, sp, 0x98, {h, a.v}); else sc(c, sp, 0x9b, {h}); break; case CH_HOUR: f_48941948(c, sp, a.v, 0); clock_ = -1; break; case CH_SKY: if (!a.v) sc(c, sp, 0x10a, {}); else { static const int w[6] = {0, 4, 0, 1, 2, 3}; f_48afb4e8(c, sp, w[a.v]); } break;
    case CH_HEALTH: SF(p + 1252, L8(info() + 336)); SF(p + 1256, L8(info() + 337)); if (v) SF(v + 636, LF(v + 632)); break; case CH_MONEY: sc(c, sp, 0x94, {h, 250000}); break;
    case CH_GUN1: ask(f_48988e04, c, sp); break; case CH_GUN2: ask(f_489890ac, c, sp); break; case CH_GUN3: ask(f_48989338, c, sp); break; case CH_CAR: { int id = kCars[a.v].id; static u32 mine; sc(c, sp, 0x160, {id}); sc(c, sp, 0x228, {}); if (mine) sc(c, sp, 0x113, {mine}); float d = 6; u32 q = v ? v : p; sc(c, sp, 0x48, {id, LF(q + 48) + LF(q + 16) * d, LF(q + 52) + LF(q + 20) * d, LF(q + 56) + 1.f}, 1); mine = sc_out[0]; sc(c, sp, 0xd1, {mine, atan2f(-LF(q), LF(q + 4)) * 57.29578f + FLIP}); sc(c, sp, 0x162, {id}); break; } case CH_BOOM: ask(f_48989b10, c, sp); break;
    case CH_SKIN: { extern const short kSkins[]; if (!L32(p + 1152)) skin_on(c, sp, p, kSkins[a.v]); break; }
    case CH_OFF: for (bool &b : g_cheat) b = false; g_tempo = 1; g_skies = 0; break; }
}
// ---- the controller shakes with what happens
static void rumble(u32 p, u32 v, bool on) {
    static float hp, car; static u32 pw, pv, clip, slot; static int t; static float big, small_; if (!on || p != pw) { hp = LF(p + 1252) + LF(p + 1256); pw = p; pv = 0; if (t) t = 0, plat_rumble(0, 0); return; }
    auto kick = [&](float a, float b, int n) { if (t <= 0 || a + b >= big + small_) big = a, small_ = b, t = n; }; float h = LF(p + 1252) + LF(p + 1256); if (h < hp - .5f) kick(std::min(1.f, .35f + (hp - h) / 40), .4f, 10); hp = h;
    if (v) { float k = LF(v + 636); if (v == pv && k < car - 1) kick(std::min(1.f, .25f + (car - k) / 120), std::min(1.f, (car - k) / 60), 12); car = k; } pv = v;
    u32 s = L8(p + 1929), w = p + 1396 + s * 28, n = L32(w + 12); if (s == slot && n < clip && L32(w + 4) > 10) kick(.15f, .45f, 5); slot = s; clip = n;
    if (t > 0) { if (g_vib_on) plat_rumble(big, small_); if (--t == 0) plat_rumble(0, 0); }
}
// ---- the pages stop the city
bool g_playing;      // there is a player, and neither a scene nor a menu
static bool g_still; static void pause_(Ctx *c, u32 sp, bool on) { if (on == g_still) return; g_still = on; if (on) { S8(GP + 8360, 1); f_48ad3204(c, sp); } else { S8(GP + 8360, 0); f_48ad31e8(c, sp); } }
#ifndef __XSDK__
__attribute__((noinline)) void wp_mark() { asm(""); }
#endif
#ifdef TWIN
enum { ME_ = 1 };
#else
enum { ME_ = 0 };
#endif
extern bool g_piloted; static u32 g_load0 = plat_ms();
extern bool g_shades; static void g_shadesoff() { g_shades = false; }
void story_frame(Ctx *c, u32 sp) {      // on the game's own thread, each time it looks at the pad
    sp -= 1024; u32 p = f_48960424(c, sp); bool menu = L8(MENU + 32); static bool was; if (menu != was) { was = menu; if (!menu) sets_take(); }
#ifndef TWIN
    extern bool b_piloted asm("b_g_piloted"); if (g_loading && g_lobby) { if ((g_piloted && (g_lobby != 2 || b_piloted)) || plat_ms() > 180000 + g_load0) g_loading = false; } else
#endif
    if (g_loading && !g_lobby) { static int n; static u32 t0; if (!t0) t0 = plat_ms(); extern volatile int g_match; if (++n > 4 && ((fade() < 250 && g_match != 1) || plat_ms() - t0 > (g_match ? 25000u : 12000u))) g_loading = false, LOG("the game has something to show, %u ms after it began to run", plat_ms() - t0); }
    { static u32 was_; static int n; u32 a = g_loads[ME_]; if (a != was_) was_ = a, n = 0; if (a && ++n > 4 && (menu || (p && fade() < 250))) loading_done(ME_); }
    if (!p) { g_playing = false; return; }
    static bool first = true; if (first) first = false, g_sets_new = true; if (g_sets_new && !menu) { g_sets_new = false; sets_give(c, sp); }
    bool pad = L16(f_4898b428(c, sp, 0) + 154) == 0; g_playing = !menu && !cutscene() && fade() < 200; bool free_ = g_playing && pad && LF(p + 1252) > 0; extern volatile int g_lobby; const bool net = g_lobby;
    if (!net) pause_(c, sp, g_page && !menu); if (g_page && !net) { g_stat = {f_4899103c(c, sp), chains(), (int)L32(GP + 8912), (int)L32(GP + 9032), (int)L32(GP + 9036), (int)L32(GP + 9300), (int)L32(GP + 9308), (int)L32(info() + 172)}; }
    if (!net) cheats(c, sp, p, free_); g_stars = L32(p + 2320); g_hour = L8(GP + 7648); if (!g_page && !net && !g_match) save_watch(c, sp, free_); rumble(p, f_489602c8(c, sp), free_ && !g_page); { void route_frame(Ctx *, u32), room_frame(); route_frame(c, sp - 512); room_frame(); }
#ifndef __XSDK__
    if (getenv("MENUD")) { static u32 o[256]; static int seen[256]; std::string t; for (int i = 0; i < 256; i++) { u32 v = L32(MENU + i * 4); if (v != o[i]) { if (seen[i]++ < 25) { char b[40]; snprintf(b, 40, " %d:%x>%x", i * 4, o[i], v); t += b; } o[i] = v; } } if (!t.empty()) LOG("menu%s", t.c_str()); }
    { extern void wp_mark(); static int d; static const char *q = getenv("WPT"); if (q && !d && plat_ns() / 1e9 > atof(q)) d = 1, wp_mark(); }
    { static u32 n; if (getenv("WHERE") && ++n % 150 == 0) LOG("dev: at %.1f %.1f %.1f, health %g, missions %d, on %d, free %d, page %d fade %g", LF(p + 48), LF(p + 52), LF(p + 56), LF(p + 1252), L32(GP + 8136), on_mission(), free_, g_page, fade()); }
    { static bool did; if (getenv("PASS1") && !did && plat_ns() / 1e9 > atof(getenv("PASS1"))) { did = true; u32 s = L32(0x48baab84); std::string o; for (int i : {3, 6, 7, 8, 18, 19, 1444, 1445, 789}) o += " " + std::to_string(i) + "=" + std::to_string((s32)L32(s + i * 4)); LOG("dev: vars%s, on at %d", o.c_str(), L32(0x48bb3c80) / 4); S32(s + 24, 1); for (u32 q = L32(GP + 7956), n = 0; q && n < 128; q = L32(q), n++) { LOG("dev: script %s mission %d wake %d", gstr(q + 527).c_str(), L8(q + 526) | L8(q + 525) << 8, L32(q + 512)); if (L8(q + 526)) S32(q + 512, 0x7fffffff); } S32(s + 789 * 4, 0); S32(GP + 8136, 1); } }
    { static double tt = getenv("TIPT") ? atof(getenv("TIPT")) : 0; static u32 car; static int n; if (tt && plat_ns() / 1e9 > tt) { u32 v = f_489602c8(c, sp); if (!car && v) { car = v; float x = LF(v + 16), y = LF(v + 20), h = sqrtf(x * x + y * y); x /= h; y /= h; float a = getenv("TIPA") ? atof(getenv("TIPA")) : 1.45f; float R[3] = {LF(v), LF(v + 4), LF(v + 8)}, F[3] = {x * cosf(a), y * cosf(a), -sinf(a)}, U[3] = {R[1] * F[2] - R[2] * F[1], R[2] * F[0] - R[0] * F[2], R[0] * F[1] - R[1] * F[0]}; for (int i = 0; i < 3; i++) SF(v + 16 + i * 4, F[i]), SF(v + 32 + i * 4, U[i]); SF(v + 56, LF(v + 56) + 2.6f); } if (car && n++ % 10 == 0) LOG("tip: fwd z %.3f up z %.3f z %.2f turn %.4f %.4f %.4f move %.4f %.4f %.4f flags %x", LF(car + 24), LF(car + 40), LF(car + 56), LF(car + 0x150), LF(car + 0x154), LF(car + 0x158), LF(car + 0x140), LF(car + 0x144), LF(car + 0x148), L32(car + 0x48)); } }
    { static const char *q = getenv("PARADE"); static int id = -1; static double nt; float t, dt; int a, b, car; if (q && sscanf(q, "%f,%f,%d,%d,%d", &t, &dt, &a, &b, &car) == 5) { double now = plat_ns() / 1e9; if (id < 0) id = a, nt = t; if (now > nt && id <= b) { while (id <= b && (!L32(L32(MODELS) + id * 4) || (L32(L32(L32(MODELS) + id * 4) + 16) & 0xff) != (car ? 6 : 7) || (!car && L32(L32(L32(MODELS) + id * 4) + 28) >> 16 >= 0x200))) id++; if (id <= b) { nt = now + dt; LOG("PARADE %d", id); if (car) { static u32 mine; static float o[5], w0; if (!o[0]) { for (int i = 0; i < 3; i++) o[i] = LF(p + 48 + i * 4); o[3] = LF(p + 16); o[4] = LF(p + 20); w0 = atan2f(-o[3], o[4]) * 57.29578f; } for (int i = 0; i < 3; i++) SF(p + 48 + i * 4, o[i]); SF(p + 1252, 100); if (mine) sc(c, sp, 0x49, {mine}); sc(c, sp, 0x160, {id}); sc(c, sp, 0x228, {}); sc(c, sp, 0x48, {id, o[0] + o[3] * 9, o[1] + o[4] * 9, o[2] + .6f}, 1); mine = sc_out[0]; sc(c, sp, 0xd1, {mine, w0 - 140}); sc(c, sp, 0x162, {id}); sc(c, sp, 0x264, {0.f}); sc(c, sp, 0x125, {0.f}); sc(c, sp, 0x325, {mine, 1}); g_shadesoff(); } else { extern bool g_shades; g_shades = false; static float o[3]; if (!o[0]) { for (int i = 0; i < 3; i++) o[i] = LF(p + 48 + i * 4); } sc(c, sp, 0x264, {0.f}); sc(c, sp, 0x125, {0.f}); sc(c, sp, 0x22c, {o[0], o[1], o[2], 60.f, 1}); for (int i = 0; i < 3; i++) SF(p + 48 + i * 4, o[i]); skin_on(c, sp, p, id); sc(c, sp, 0xcf, {handle(c, sp, p), atan2f(-(LF(CAMERA + 48) - LF(p + 48)), LF(CAMERA + 52) - LF(p + 52)) * 57.29578f}); } id++; } } } }
    { static const char *q = getenv("CH"); float t; int k, v, n; if (q && sscanf(q, "%f,%d,%d%n", &t, &k, &v, &n) == 3 && plat_ns() / 1e9 > t) { q += n; if (*q == '/') q++; else q = nullptr; LOG("dev: cheat %d %d", k, v); if (k < CH_ONOFF) g_cheat[k] = v; else if (k == CH_SPEED) g_tempo = v; else if (k == 98) skin_on(c, sp, p, v); else if (k == 96) f_48941948(c, sp, v / 100, v % 100); else if (k == 97) { for (int i = 0; i < (int)L32(MODELS_N); i++) { u32 m = L32(L32(MODELS) + i * 4); if (!m) continue; std::string o; for (int j = 0; j < 400; j++) { u32 v = L8(m + j); o += v > 32 && v < 127 ? (char)v : (char)46; } LOG("model %d:%s", i, o.c_str()); if (i > 320) break; } } else if (k == 99) { sc(c, sp, 0x106, {handle(c, sp, f_48960424(c, sp)), v, 50}); sc(c, sp, 0x107, {handle(c, sp, f_48960424(c, sp)), v}); } else if (k >= 100) S8(GP + (k > 100000 ? 100000 - k : k - 100), v); else cheat_ask(k, v); } }
    { static bool did; if (getenv("AUTOT") && !did && plat_ns() / 1e9 > atof(getenv("AUTOT"))) { did = true; save_now(c, sp); } }
#endif
}
// ---- the pad on its way to the game: BACK opens the port's pause
// The way to the game's room of players lies through its own menus: walked for the player, looking where it stands at each step
int net_room(); bool net_in(), net_up(), net_alone(); extern int g_heard; extern volatile int g_lobby; bool g_piloted;
#ifndef __XSDK__
std::vector<u32> g_seld;
#endif
static u32 g_begun; static bool g_rejoin;      // the match that has been played; and after it the two go to a room again by themselves
static bool pilot(Pad &p) {
    if (!g_lobby || g_piloted) return false; { extern volatile bool g_mute; g_mute = true; } p = {}; p.connected = true; static int st, heard; static u32 due, hold_, mask; static int polls; polls++; u32 t = plat_ms(); if (mask) { if (t < hold_ || polls < 3) { p.buttons = mask; return true; } mask = 0; polls = 0; } if (t < due || polls < 4) return true;
    auto tap = [&](u32 m, u32 wait) { mask = m; polls = 0; hold_ = t + 55; due = t + 55 + wait * 2 / 5; p.buttons = m; }; auto go = [&](int s, u32 wait) { st = s; due = t + wait * 2 / 5; LOG("way to the room: %d", s); }; bool open = L8(MENU + 32);
#ifdef TWIN
    const bool host = false;
#else
    const bool host = g_lobby == 2;
#endif
    if (g_rejoin) { g_rejoin = false; go(host ? 7 : 10, 300); }
    switch (st) {
    case 0: if (g_playing || (L32(0x48bde4b0) && fade() < 200 && !cutscene())) go(1, 300); break;
    case 1: if (open) go(2, 500); else tap(PAD_START, 700); break;
    case 2: if (!open) { go(1, 200); break; } if ((L8(MENU + 28) & 15) != 7) { tap(L8(MENU + 28) < 5 ? PAD_DOWN : PAD_RIGHT, 250); break; } go(3, 200); break;
    case 3: tap(PAD_A, 400); st = 4; break; case 4: tap(PAD_DOWN, 300); st = 5; break; case 5: tap(PAD_A, 600); st = 6; break;
    case 6: if (L8(MENU + 41)) { if (net_room()) { if (g_lobby == 1) { g_piloted = true; break; } go(host ? 7 : 10, 500); } else due = t + 100; } else { static int n; if (++n > 20) n = 0, go(2, 100); else due = t + 100; } break;
    case 7: tap(PAD_DOWN, 300); st = 8; break; case 8: tap(PAD_A, 700); st = 9; break; case 9: if (net_room() == 2) g_piloted = true; else due = t + 200; break;
    case 10: heard = g_heard; tap(PAD_A, 500); st = 11; break; case 11: if (g_heard > heard + 1) go(12, 500); else due = t + 100; break; case 12:
#ifndef __XSDK__
        if (getenv("SELD")) { extern std::vector<u32> g_seld; g_seld.clear(); for (u32 a = 0x48ba0000; a < 0x48be0000; a += 4) g_seld.push_back(L32(a)); }
#endif
        { static int tries; if (tries++ & 1) { st = 13; due = t + 50; break; } }      // the list may open with the room chosen already
        tap(PAD_UP, 300); st = 13; break; case 13:
#ifndef __XSDK__
        if (getenv("SELD")) { extern std::vector<u32> g_seld; std::string o; int n = 0; for (u32 i = 0; i < g_seld.size(); i++) { u32 v = L32(0x48ba0000 + i * 4), w = g_seld[i]; if (v != w && (v < 16 || v == ~0u) && (w < 16 || w == ~0u) && n++ < 60) { char b[40]; snprintf(b, 40, " %x:%x>%x", 0x48ba0000 + i * 4, w, v); o += b; } } LOG("changed%s", o.c_str()); }
#endif
        tap(PAD_A, 1500); st = 14; break; case 14: if (net_in()) g_piloted = true; else if (net_room() == 2) tap(PAD_B, 900), st = 15; else go(12, 300); break; case 15: go(net_room() == 1 ? 11 : 10, 300); heard = g_heard; break;
    }
    if (g_piloted) { extern volatile bool g_mute; if (!g_loading) g_mute = false; LOG("in the room"); } return true;
}
#ifndef TWIN
volatile bool g_open, g_bar; volatile int g_tabk, g_kind = -2;      // the game's own menu
#endif
void port_pad(Ctx *c, u32 sp, Pad &p) {
    if (g_lobby == 2 && g_begun) { static u32 at; if (!L8(0x48bc8fc0 + 233) || !net_alone() || !L32(GP + 5868)) at = 0; else if (!at) at = plat_ms() | 1; else if (plat_ms() - at > 1500) { at = 0; u32 q = L32(GP + 5868) + 68; S32(q, L32(q) | 1); LOG("the other one has left the match"); } }
    if (g_lobby == 2 && g_piloted && g_begun && !g_page) { static u32 at; if (!(L8(MENU + 32) && L8(MENU + 41) && net_room() == 1)) at = 0; else if (!at) at = plat_ms() | 1; else if (plat_ms() - at > 700) at = 0, g_begun = 0, g_piloted = false, g_rejoin = true; }
    if (pilot(p)) return;
#if !defined __XSDK__ && !defined TWIN
    { void cine_pad(Pad &), cine_bot(Pad &, int); cine_pad(p); if (!g_page) cine_bot(p, 0); }
#endif
#ifndef TWIN
    g_kind = g_lobby == 1 && L8(MENU + 32) ? net_room() ? net_room() == 2 || net_in() ? (int)L8(0x48bc8fd4) : -1 : -1 : -2;
    {   // the game's own menu (map and the rest): START leaves it from anywhere, the shoulders turn its pages, up goes into a page, and its last page is the port's own
        static int shut, want = -1, tick; static u32 pb; static bool multi, was; const bool left = was; bool open = L8(MENU + 32) && !g_lobby && !g_loading && !g_page; was = open; tick++; g_open = open; g_bar = L8(MENU + 30) == 1; g_tabk = L8(MENU + 28) & 15; const bool pulse = tick % 6 < 3;
        if (open) { u32 b = p.buttons, n = b & ~pb; pb = b; bool bar = L8(MENU + 30) == 1; int tab = L8(MENU + 28) & 15; auto press = [&](u32 k) { p = {}; p.connected = true; if (pulse) p.buttons = k; }; if (n & PAD_START) shut = 1; static int side; int sd = b & PAD_RIGHT || p.lx > .6f ? 1 : b & PAD_LEFT || p.lx < -.6f ? -1 : 0; static u32 held_; if (sd != side) held_ = plat_ms() + 420; int go_ = n & PAD_RB ? 1 : n & PAD_LB ? -1 : bar && sd && (sd != side || plat_ms() > held_) ? sd : 0; if (go_ && sd == side && !(n & (PAD_LB | PAD_RB))) held_ = plat_ms() + 170; side = sd; if (go_ && !shut) want = ((want >= 0 ? want : tab) + go_ + 8) & 7;      // one row of eight, round and round
            if (shut) { press(PAD_B); return; } if (want >= 0) { if (tab == want && bar) want = -1, p = {}; else if (!bar) press(PAD_B); else { u32 e = L32(L32(MENU + 4) + want * 4); if (e) ask(f_4882f6e8, c, sp - 512, (u32)MENU, L32(e)); LOGV("menu page %d -> %d", tab, want); want = -1; p = {}; p.connected = true; } return; }      // straight there: the game keeps them in two rows, and by its own buttons others came up on the way
            if (bar) { p.buttons &= ~(PAD_LEFT | PAD_RIGHT); p.lx = 0; bool up = b & PAD_UP || p.ly > .6f; if (n & PAD_A && tab == 7) { shut = 1; multi = true; p = {}; return; } p.buttons &= ~(PAD_UP | PAD_DOWN); p.ly = 0; if (up && tab != 7 && tab != 1) p.buttons |= PAD_A; } p.buttons &= ~(PAD_LB | PAD_RB);
        } else { pb = p.buttons; want = -1; if (shut) { shut = 0; if (multi) multi = false, g_page = PG_MATCH; } static u32 stuck; if (left) stuck = p.buttons & (PAD_START | PAD_A | PAD_B); stuck &= p.buttons; p.buttons &= ~stuck; }
    }
#endif
    static u32 was; static bool hold; u32 b = p.buttons, n = b & ~was; was = b; if (g_loading) { p = {}; return; } if (g_page) { hold = true; p = {}; return; } if (hold) { if (b) { p = {}; return; } hold = false; }
#ifdef TWIN
    if (g_lobby) p.buttons &= ~PAD_BACK; else
#endif
    if (n & PAD_BACK && (g_playing || g_piloted)) { g_page = PG_STORY; hold = true; p = {}; return; } p.buttons &= ~PAD_BACK; Pad pad_usual(Ctx *, u32, const Pad &); if (g_playing) p = pad_usual(c, sp - 512, p);
}

// ---- a match waits for the others to have loaded: they may be longer at it here than the ten seconds that a disc took, and a host who is ready first must not find itself alone
extern "C" u32 f_48adbdfc(Ctx *c, u32 sp, u32 r4, u32 r6, u32 r7, u32 r8, u32 r9, u32 r10, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) {
    static u32 last, since; u32 t = plat_ms(); if (t - last > 5000) since = t; last = t; bool early = t - since < 60000;
    if (early) SF(r4 + 240, 0);
    u32 r = o_48adbdfc(c, sp, r4, r6, r7, r8, r9, r10, r11, f12, f13, f14, f15, f16, f17, f18, f19);
    u32 l = L32(GP + 5872), n = l ? (L32(l + 20) - L32(l + 16)) / 4 : 0; if (r && n < 2 && early) { S8(r4 + 233, 0); r = 0; }
    if (r) g_begun = t, LOG("the match begins: %u here, after %u ms", n, t - since); return r;
}
extern "C" void f_48ac36fc(Ctx*c,u32 sp,u32 r4,u32 r5,u32 r7,u32 r8,u32 r9,u32 r10,u32 r11,float f12,float f13,float f14,float f15,float f16,float f17,float f18,float f19) { u32 l = L32(GP + 5872), s = L32(0x48bc8fc0 + 100), q = L32(GP + 5868); LOG("the match ends: %u %u, %u here, session %d %u, asked %x, %u", r4, r5, l ? (L32(l + 20) - L32(l + 16)) / 4 : 0, s ? L32(s + 12) : -1, s ? L16(s + 52) : 0, q ? L32(q + 68) : 0, L8(0x48bc8fc0 + 140)); o_48ac36fc(c,sp,r4,r5,r7,r8,r9,r10,r11,f12,f13,f14,f15,f16,f17,f18,f19); }
// who has not been heard of for a while is put out, with 25 seconds of grace from the beginning: the grace has to count from this match
extern "C" void f_48ade16c(Ctx*c,u32 sp,u32 r4,u32 r7,u32 r8,u32 r9,u32 r10,u32 r11,float f12,float f13,float f14,float f15,float f16,float f17,float f18,float f19) { if (g_begun && plat_ms() - g_begun < 25000) S32(r4 + 136, L32(GP + 7660)); o_48ade16c(c,sp,r4,r7,r8,r9,r10,r11,f12,f13,f14,f15,f16,f17,f18,f19); }
extern "C" u32 f_4893570c(Ctx *c, u32 sp, u32 r4, u32 r5, u32 r6, u32 r7) { if (!g_loading) loading_ask(ME_); return o_4893570c(c, sp, r4, r5, r6, r7); }      // the game's loading picture, drawn unseen
// The word "Loading..." the game writes on a black screen gives way to the port's own page too
extern "C" void f_489372c0(Ctx *c, u32 sp, u32 r7, u32 r8, u32 r9, u32 r10, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) {
    o_489372c0(c, sp, r7, r8, r9, r10, r11, f12, f13, f14, f15, f16, f17, f18, f19);
    g_word = !g_loading && g_lobby != 2 && LF(GP - 19336) != 0 && fade() >= 250 ? plat_ms() | 1 : 0;
}
