// The rooms of System Link, drawn as the port's own pages are: what the game would write is caught, and shown in rows (match_ui.inc).
#include "port.h"
#include "../gen/protos.h"
#include "room.h"
enum { GP = 0x48bb1d60, MENU = 0x48bc9100 };
static pthread_mutex_t M = PTHREAD_MUTEX_INITIALIZER; static std::vector<Said> g_now, g_said;
static bool room() { return g_lobby == 1 && !g_loading && !g_page && L8(MENU + 32) && ((L8(MENU + 28) & 15) == 7 || (L8(MENU + 28) & 15) == 8); }
void room_frame() {
#ifndef __XSDK__
    if (getenv("ROOMD")) { static std::string o; char b[90]; snprintf(b, 90, "menu %d tab %d bar %d lev %d 41:%d load %d page %d said %d", L8(MENU + 32), L8(MENU + 28), L8(MENU + 30), L8(MENU + 29), L8(MENU + 41), (int)g_loading, g_page, !g_now.empty()); if (o != b) LOG("%s", b), o = b; }
#endif
    Lock l(M); g_said.swap(g_now); g_now.clear(); } bool room_said(std::vector<Said> &v) { Lock l(M); v = g_said; return !v.empty(); }
// which of the characters each in the room has taken, as the host tells everyone: the room's record holds seven places of ten bytes, an address and a number in each, the list of those near by the names to the addresses
static int taken(const std::string &shown) {
    u32 S = L32(GP + 5868); if (!S) return -1; u32 i = L32(S + 36); if (i > 6 || !L32(S + 92 + i * 152)) return -1; u32 d = S + 92 + i * 152 + 12; for (int k = 0; k < 7; k++) for (int j = 0; j < 8; j++) { u32 e = S + 1156 + j * 134; bool same = false, any = false; if (j < 7) { same = true; for (int b = 0; b < 6; b++) { u8 v = L8(d + 10 + k * 10 + b); if (v != L8(e + b)) same = false; if (v != 255) any = true; } } if (!same || !any) continue; std::string n; for (u32 a = e + 6; n.size() < 40 && L8(a); a++) n += (char)L8(a); if (n.empty() || shown.compare(0, n.size(), n) || shown.size() > n.size() + 2) continue; return L8(d + 16 + k * 10); }
#ifndef __XSDK__
    if (getenv("ROOMD")) { static int c; if (c++ % 200 == 0) { std::string o; char z[24]; for (int q = 0; q < 140; q++) snprintf(z, 24, " %02x", L8(d + q)), o += z; LOG("room %d '%s':%s", i, shown.c_str(), o.c_str()); for (int j = 0; j < 7; j++) { o = ""; for (int q = 0; q < 24; q++) snprintf(z, 24, " %02x", L8(S + 1156 + j * 134 + q)), o += z; LOG("near %d:%s", j, o.c_str()); } } }
#endif
    return -1;
}
static bool g_in; static void said(u32 r4, u32 r5, u32 r6) {
    if (room() && r4 && (s32)r6 >= 0x10 && (s32)r6 < 0xde) { std::string o; for (u32 a = r4, ch; o.size() < 400 && (ch = L16(a)); a += 2) { if (ch == '~') { for (a += 2; L16(a) && L16(a) != '~'; a += 2); if (!L16(a)) break; continue; } if (ch == 0xa0 || ch == 0x3000 || (ch >= 0x2000 && ch < 0x2010)) ch = ' '; if (ch == 0xff1a) ch = ':'; if (ch == ' ' && !o.empty() && o.back() == ' ') continue; if (ch < 128) o += (char)ch; else if (ch < 0x800) o += (char)(0xc0 | ch >> 6), o += (char)(0x80 | (ch & 63)); else if (ch < 0xe000 || ch >= 0xf900) o += (char)(0xe0 | ch >> 12), o += (char)(0x80 | (ch >> 6 & 63)), o += (char)(0x80 | (ch & 63)); }
        const u32 k = GP + 10440;
#ifndef __XSDK__
        if (getenv("ROOMD")) { static int n; if (n++ < 60) LOG("said '%s' %d %d", o.c_str(), r5, r6); }
#endif
        if (L8(k + 3) > 40 && !o.empty()) { Lock l(M); if (g_now.size() < 80) g_now.push_back({(int)(s32)r5, (int)(s32)r6, (int)L32(GP + 1988), 0xff000000u | L8(k) << 16 | L8(k + 1) << 8 | L8(k + 2), o, r5 == 0x177 ? taken(o) : -1}); } }
}
extern "C" u32 f_48b0c138(Ctx *c, u32 sp, u32 r4, u32 r5, u32 r6, float f18, float f19) { said(r4, r5, r6); g_in = true; u32 r = o_48b0c138(c, sp, r4, r5, r6, f18, f19); g_in = false; return r; }
extern "C" u32 f_48b0c1b0(Ctx *c, u32 sp, u32 r4, u32 r5, u32 r6, u32 r7, u32 r8, u32 r9, float f18, float f19) { if (!g_in) said(r4, r5, r6); return o_48b0c1b0(c, sp, r4, r5, r6, r7, r8, r9, f18, f19); }
