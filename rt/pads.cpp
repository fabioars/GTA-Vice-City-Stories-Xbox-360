// What each button does: the player's own choice (menu.cpp shows and changes it), turned into the usual layout before keys.cpp reads the pad.
#include "port.h"
#include "keys.h"
#include "over.h"
#include "../gen/protos.h"
#include <algorithm>
#include <math.h>
#include <string.h>
static const u32 kScheme[SCHEMES][KEYS] = {
    {PAD_A, PAD_X, PAD_RT, PAD_LT, PAD_B, PAD_RIGHT | PAD_RB, PAD_LEFT | PAD_LB, PAD_R3, PAD_Y, PAD_UP,   PAD_RT, PAD_LT, PAD_A, 0, PAD_LB, PAD_RB, PAD_X, PAD_B, PAD_L3, PAD_R3, PAD_DOWN, PAD_Y, PAD_UP},      // as it comes
    {PAD_A, PAD_X, PAD_B, PAD_RB, PAD_LB, PAD_RIGHT, PAD_LEFT, PAD_R3, PAD_Y, PAD_UP,   PAD_A, PAD_X, PAD_RB, 0, PAD_LT, PAD_RT, PAD_LB, PAD_B, PAD_L3, PAD_R3, PAD_DOWN, PAD_Y, PAD_UP},      // the first consoles'
    {PAD_A, PAD_X, PAD_RT, PAD_LT, PAD_LB, PAD_RIGHT, PAD_LEFT, PAD_R3, PAD_Y, PAD_UP,   PAD_RT, PAD_LT, PAD_RB, PAD_A, 0, 0, PAD_LB, PAD_X | PAD_B, PAD_L3, PAD_R3, PAD_DOWN, PAD_Y, PAD_UP},      // the brake at the shoulder
    {PAD_A, PAD_X, PAD_RB, PAD_LB, PAD_B, PAD_RIGHT, PAD_LEFT, PAD_R3, PAD_Y, PAD_UP,   PAD_RB, PAD_LB, PAD_A, PAD_RT, 0, 0, PAD_LT, PAD_B | PAD_X, PAD_L3, PAD_R3, PAD_DOWN, PAD_Y, PAD_UP},      // shoulders for triggers
};
u32 g_key[KEYS] = {PAD_A, PAD_X, PAD_RT, PAD_LT, PAD_B, PAD_RIGHT | PAD_RB, PAD_LEFT | PAD_LB, PAD_R3, PAD_Y, PAD_UP, PAD_RT, PAD_LT, PAD_A, 0, PAD_LB, PAD_RB, PAD_X, PAD_B, PAD_L3, PAD_R3, PAD_DOWN, PAD_Y, PAD_UP}; int g_scheme;
void keys_scheme(int k) { g_scheme = k; if (k < SCHEMES) memcpy(g_key, kScheme[k], sizeof g_key); }
void keys_set(int act, u32 b) {      // the one that had the button takes what this one gives up, so that nothing is left without
    u32 was = g_key[act]; if (was == b) return; int a = act < FOOT ? 0 : FOOT, z = act < FOOT ? FOOT : KEYS; for (int i = a; i < z; i++) if (i != act && g_key[i] & b) { u32 left = g_key[i] & ~b; if (!left) for (u32 q = 1; q < 1 << 16; q <<= 1) if (was & q) { left = q; was &= ~q; break; } g_key[i] = left; }
    g_key[act] = b; g_scheme = SCHEMES;
}
bool keys_fit() { for (int i = 0; i < KEYS; i++) if (g_key[i] > 0xffff || g_key[i] & (PAD_START | PAD_BACK)) return false; return g_key[C_GAS] && g_key[C_ENTER] && g_key[K_ENTER] && g_key[K_FIRE]; }
std::string key_name(u32 m) { static const struct { u32 b; int n; } k[] = {{PAD_RT, BT_RT}, {PAD_LT, BT_LT}, {PAD_A, BT_A}, {PAD_B, BT_B}, {PAD_X, BT_X}, {PAD_Y, BT_Y}, {PAD_LB, BT_LB}, {PAD_RB, BT_RB}, {PAD_UP, BT_UP}, {PAD_DOWN, BT_DOWN}, {PAD_LEFT, BT_LEFT}, {PAD_RIGHT, BT_RIGHT}, {PAD_L3, BT_L3}, {PAD_R3, BT_R3}}; std::string o; for (auto &e : k) if (m & e.b) o += (o.empty() ? "" : " / ") + bt_text(e.n); return o.empty() ? "-" : o; }      // as pictures (over.h)

static u32 ped() { return L32(0x48bde4b0u + L8(0x48bb1d60u + 7800) * 352); }
Pad pad_usual(Ctx *c, u32 sp, const Pad &p) {      // BACK then changes the camera, up on the d-pad starts the side missions: what SELECT and up do for the game
    u32 me = ped(); if (!me) return p; Pad o = p; u32 raw = p.buttons | (p.lt > .3f ? PAD_LT : 0) | (p.rt > .3f ? PAD_RT : 0); o.buttons = p.buttons & PAD_START; o.lt = o.rt = 0; bool car = L32(me + 1152) && f_48910b38(c, sp, me);
    auto v = [&](int k) { u32 m = g_key[k]; float r = p.buttons & m & 0x3fff ? 1 : 0; if (m & PAD_LT) r = std::max(r, p.lt); if (m & PAD_RT) r = std::max(r, p.rt); return r; }; auto to = [&](int k, u32 b) { if (raw & g_key[k]) o.buttons |= b; }; u32 used = 0; for (int i = car ? (int)FOOT : 0; i < (car ? (int)KEYS : (int)FOOT); i++) used |= g_key[i];
    if (!car) { to(K_RUN, PAD_A); to(K_JUMP, PAD_X); o.rt = v(K_FIRE); o.lt = v(K_AIM); to(K_ACT, PAD_LB); to(K_NEXT, PAD_RIGHT); to(K_PREV, PAD_LEFT); to(K_BACK, PAD_R3); to(K_ENTER, PAD_Y); if (o.lt > .35f) o.buttons |= p.buttons & (PAD_UP | PAD_DOWN); else to(K_CAM, PAD_BACK); o.buttons |= p.buttons & ~used & (PAD_DOWN | PAD_L3 | PAD_RB); }
    else { o.rt = v(C_GAS); o.lt = v(C_BRAKE); to(C_HAND, PAD_A); to(C_SIDE, PAD_RB); { bool l = raw & g_key[C_LEFT], r = raw & g_key[C_RIGHT]; if (l && r) o.buttons |= PAD_R3; else if (l || r) o.buttons |= PAD_RB, o.rx = l ? -1 : 1; } to(C_SHOOT, PAD_LB); to(C_FIRE, PAD_B); to(C_HORN, PAD_L3); to(C_BACK, PAD_R3); to(C_MIS, PAD_UP); to(C_ENTER, PAD_Y); to(C_CAM, PAD_BACK); o.buttons |= p.buttons & ~used & (PAD_LEFT | PAD_RIGHT | PAD_X); }
    return o;
}
