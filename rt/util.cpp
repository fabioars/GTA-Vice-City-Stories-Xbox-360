// Controller, sound output, the system's own windows.
#include "rt.h"
#include <algorithm>
void story_frame(Ctx *, u32); void dev_frame(Ctx *, u32); std::string plat_name();
Pad pad_usual(Ctx *, u32, const Pad &);
#ifndef TWIN
void plat_pad2(Pad *); void coop_frame(Ctx *, u32);
#endif
extern Pad g_raw; void port_pad(Ctx *, u32, Pad &); void sixty_frame(Ctx *, u32); void keys_frame(); u64 vbl(); u32 plat_game_language();      // the PSP's numbers: 1 English, 2 French, 3 Spanish, 4 German, 5 Italian
OK(sceCtrlSetSamplingMode) OK(sceCtrlSetSamplingCycle)
enum { SELECT = 1, START = 8, UP = 16, RIGHT = 32, DOWN = 64, LEFT = 128, LTRIG = 256, RTRIG = 512, TRIANGLE = 0x1000, CIRCLE = 0x2000, CROSS = 0x4000, SQUARE = 0x8000 };
HLE(sceCtrlReadBufferPositive) {
    Pad p = {};
#ifndef TWIN
    extern int g_ctl; extern Pad g_hands[2]; const bool two = g_ctl; if (two) { extern bool g_playing; extern volatile int g_page; plat_pad2(&p);
#if !defined __XSDK__ && !defined TWIN
        { void cine_bot(Pad &, int); if (!g_page) cine_bot(p, 1); }
#endif
         { extern bool g_call; static bool was; bool b = p.buttons & PAD_BACK; if (b && !was) g_call = true; was = b; } p.buttons &= ~(PAD_BACK | PAD_START); if (g_page || !g_playing) p = {}; else p = pad_usual(c, sp - 512, p); g_hands[1] = p; Pad first = g_raw; g_raw = p; keys_frame(); g_raw = first; } else
#endif
    { plat_pad(&p); port_pad(c, sp, p); g_raw = p; keys_frame(); } u32 b = 0; static const u32 m[][2] = {{PAD_A, CROSS}, {PAD_B, CIRCLE}, {PAD_X, SQUARE}, {PAD_Y, TRIANGLE}, {PAD_LB, LTRIG}, {PAD_RB, RTRIG}, {PAD_START, START}, {PAD_BACK, SELECT}, {PAD_UP, UP}, {PAD_DOWN, DOWN}, {PAD_LEFT, LEFT}, {PAD_RIGHT, RIGHT}}; for (auto &e : m) if (p.buttons & e[0]) b |= e[1];
    auto ax = [](float v) { int q = (int)lrintf(128 + v * 127); return (u32)std::max(0, std::min(255, q)); };
    for (u32 i = 0; i < a1; i++) { u32 q = a0 + i * 16; S32(q, (u32)now_us()); S32(q + 4, b); S32(q + 8, 0); S32(q + 12, 0); S8(q + 8, ax(p.lx)); S8(q + 9, ax(-p.ly)); } 
#ifndef TWIN
    if (two) return a1; g_hands[0] = p; coop_frame(c, sp);
#endif
#ifndef __XSDK__
    dev_frame(c, sp);
#endif
    story_frame(c, sp);
    sixty_frame(c, sp);
    static u32 last; if (g_vcount == last) vbl(); last = g_vcount; return a1;
}
// ---- sound output: a channel takes the next piece once the one before it is played
struct Chan { bool on; u32 len, fmt; u64 free; }; static Chan g_ch[9];
void mix_push(int ch, const s16 *lr, int n, u64 at);
static u64 out(u32 ch, u32 l, u32 r, u32 at) { if (ch > 8) return 0x80260003; Chan &h = g_ch[ch]; if (!at) return 0; u64 t = now_us(), d = h.len * 1000000ull / 44100; if (h.free < t) h.free = t; else sleep_until(h.free); static thread_local std::vector<s16> b; b.resize(h.len * 2); for (u32 i = 0; i < h.len; i++) { int x = (s16)L16(at + (h.fmt ? i * 2 : i * 4)), y = h.fmt ? x : (s16)L16(at + i * 4 + 2); b[i * 2] = x * (int)std::min(l, 0x8000u) >> 15; b[i * 2 + 1] = y * (int)std::min(r, 0x8000u) >> 15; } mix_push(ch, b.data(), h.len, h.free); h.free += d; return h.len; }
HLE(sceAudioChReserve) { int ch = (s32)a0; if (ch < 0) for (ch = 7; ch >= 0 && g_ch[ch].on; ch--); if (ch < 0 || ch > 7) return 0x80260005; g_ch[ch] = {true, a1, a2, 0}; LOG("sound channel %d: %u samples, format %x", ch, a1, a2); return ch; }
HLE(sceAudioChRelease) { if (a0 < 8) g_ch[a0].on = false; return 0; } HLE(sceAudioSetChannelDataLen) { if (a0 < 8) g_ch[a0].len = a1; return 0; }
HLE(sceAudioOutputBlocking) { return out(a0, a1, a1, a2); } HLE(sceAudioOutputPannedBlocking) { return out(a0, a1, a2, a3); }
HLE(sceAudioOutput2Reserve) { g_ch[8] = {true, a0, 0, 0}; return 0; } HLE(sceAudioOutput2OutputBlocking) { return out(8, a0, a0, a1); }
HLE(sceUtilityGetSystemParamInt) { u32 v = a0 == 8 ? plat_game_language() : a0 == 9 ? 1 : 0; if (a1) S32(a1, v); return 0; } HLE(sceUtilityGetSystemParamString) { std::string n = plat_name(); to_guest(a1, n.c_str(), n.size() + 1); return 0; }
