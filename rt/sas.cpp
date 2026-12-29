// The PSP's 32 voices (sceSas) and its ATRAC3 streams.
#include "rt.h"
#include <algorithm>
#include "at3/at3_decoders.h"
static pthread_mutex_t S = PTHREAD_MUTEX_INITIALIZER;
struct Env { int at = 0, dt = 1, st = 1, rt = 1; s64 a, d, s, r, sl; s64 h; int phase; };      // phase: 0 off 1 attack 2 decay 3 sustain 4 release
struct Voice { bool on = false, ended = true, loop = false; u32 vag = 0, size = 0, pitch = 4096; int l = 0, r = 0; Env e{}; u32 at = 0, loopat = ~0u; s16 blk[28]; int bi = 28, h1 = 0, h2 = 0; s16 prev = 0, cur = 0; u32 frac = 0; bool dry = false; };
static Voice g_v[32]; static u32 g_grain = 512;
enum { L_INC, L_DEC, L_BENT, E_DEC, E_INC, DIRECT }; static const s64 TOP = 0x40000000;
static s64 walk(s64 h, int t, s64 r) { switch (t) { case L_INC: return h + r; case L_DEC: return h - r; case L_BENT: return h + (h <= 0x30000000 ? r : r >> 2); case E_DEC: return h - ((h * r) >> 32) - 1; case E_INC: return h + (((TOP - h) * r) >> 32) + 1; } return r; }
static s64 simple(int n) { n &= 127; if (n == 127) return 0; s64 r = ((7 - (n & 3)) << 26) >> (n >> 2); return r ? r : 1; } static s64 expo(int n) { n &= 127; if (n == 127) return 0; s64 r = ((7 - (n & 3)) << 24) >> (n >> 2); return r ? r : 1; }
static bool next_block(Voice &v) {
    if (v.dry || v.at + 16 > v.size) { if (v.loop && v.loopat != ~0u && !v.dry) v.at = v.loopat; else return false; }
    u32 a = v.vag + v.at; int b0 = L8(a), fl = L8(a + 1); if (fl == 7) return false; static const int f1[] = {0, 60, 115, 98, 122}, f2[] = {0, 0, -52, -55, -60}; int sh = b0 & 15, p = std::min(b0 >> 4, 4); if (fl == 6 || fl == 2 && v.loopat == ~0u) v.loopat = v.at;
    for (int i = 0; i < 28; i++) { int d = L8(a + 2 + i / 2); s32 s = (s16)((i & 1 ? d & 0xf0 : d << 4 & 0xf0) << 8) >> sh; s = s + ((v.h1 * f1[p] + v.h2 * f2[p]) >> 6); s = std::max(-32768, std::min(32767, s)); v.h2 = v.h1; v.h1 = s; v.blk[i] = s; }
    v.at += 16; if (fl == 3) { if (v.loop) v.at = v.loopat == ~0u ? 0 : v.loopat; else v.dry = true; } if (fl == 1) v.dry = true; v.bi = 0; return true;
}
static void env_step(Voice &v) { Env &e = v.e; switch (e.phase) { case 1: e.h = walk(e.h, e.at, e.a); if (e.h >= TOP || e.h < 0) e.h = TOP, e.phase = 2; break; case 2: e.h = walk(e.h, e.dt, e.d); if (e.h <= e.sl) e.h = std::max<s64>(0, e.sl), e.phase = 3; break; case 3: e.h = std::max<s64>(0, std::min(TOP, walk(e.h, e.st, e.s))); break; case 4: e.h = walk(e.h, e.rt, e.r); if (e.h <= 0) e.h = 0, v.on = false, v.ended = true; break; } }
static std::vector<s32> g_bus;
static void voices(u32 n) {
    g_bus.assign(n * 2, 0);
    for (Voice &v : g_v) { if (!v.on) continue; for (u32 i = 0; i < n; i++) { v.frac += v.pitch; while (v.frac >= 4096) { v.frac -= 4096; if (v.bi >= 28 && !next_block(v)) { v.on = false; v.ended = true; v.e.h = 0; break; } v.prev = v.cur; v.cur = v.blk[v.bi++]; } if (!v.on) break; s32 s = v.prev + ((v.cur - v.prev) * (s32)v.frac >> 12); s = (s32)(s * (v.e.h >> 15) >> 15); g_bus[i * 2] += s * v.l >> 12; g_bus[i * 2 + 1] += s * v.r >> 12; env_step(v); if (!v.on) break; } }
}
static Voice *vo(u32 i) { return i < 32 ? &g_v[i] : nullptr; }
HLE(__sceSasInit) { Lock l(S); g_grain = a1; for (Voice &v : g_v) v = Voice(); LOG("sas: %u samples, %u voices, mode %u, %u Hz", a1, a2, a3, t0); return 0; }
HLE(__sceSasSetVoice) { Lock l(S); Voice *v = vo(a1); if (!v) return 0x80420010; v->vag = a2; v->size = a3; v->loop = t0; v->at = 0; v->loopat = ~0u; return 0; }
HLE(__sceSasSetPitch) { Lock l(S); if (Voice *v = vo(a1)) v->pitch = a2; return 0; }
HLE(__sceSasSetVolume) { Lock l(S); if (Voice *v = vo(a1)) v->l = (s32)a2, v->r = (s32)a3; return 0; }
HLE(__sceSasSetSimpleADSR) { Lock l(S); Voice *v = vo(a1); if (!v) return 0; Env &e = v->e; u32 b1 = a2 & 0xffff, b2 = a3 & 0xffff; int n; e.at = b1 & 0x8000 ? L_BENT : L_INC; e.a = simple(b1 >> 8); n = b1 >> 4 & 15; e.dt = E_DEC; e.d = n ? 0x80000000ll >> n : 0x7fffffff; e.st = b2 >> 14; e.s = e.st == E_DEC ? expo(b2 >> 6) : simple(b2 >> 6); e.rt = b2 & 32 ? E_DEC : L_DEC; n = b2 & 31; e.r = n == 31 ? 0 : e.rt == L_DEC ? n == 30 ? 0x40000000 : n == 29 ? 1 : 0x10000000 >> n : n ? 0x80000000ll >> n : 0x7fffffff; e.sl = (s64)((b1 & 15) + 1) << 26; return 0; }
HLE(__sceSasSetADSR) { Lock l(S); Voice *v = vo(a1); if (!v) return 0; Env &e = v->e; if (a2 & 1) e.a = (s32)a3; if (a2 & 2) e.d = (s32)t0; if (a2 & 4) e.s = (s32)t1; if (a2 & 8) e.r = (s32)t2; return 0; }
HLE(__sceSasSetKeyOn) { Lock l(S); Voice *v = vo(a1); if (!v) return 0; v->on = true; v->ended = false; v->at = 0; v->dry = false; v->bi = 28; v->h1 = v->h2 = 0; v->prev = v->cur = 0; v->frac = 0; v->loopat = ~0u; v->e.h = 0; v->e.phase = 1; return 0; }
HLE(__sceSasSetKeyOff) { Lock l(S); Voice *v = vo(a1); if (v && v->on) v->e.phase = 4; return 0; }
HLE(__sceSasGetEndFlag) { Lock l(S); u32 m = 0; for (int i = 0; i < 32; i++) if (g_v[i].ended) m |= 1u << i; return m; }
HLE(__sceSasCoreWithMix) { Lock l(S); voices(g_grain); for (u32 i = 0; i < g_grain * 2; i++) { s32 q = (s16)L16(a1 + i * 2) * (s32)(i & 1 ? a3 : a2) >> 12; q += g_bus[i]; S16(a1 + i * 2, std::max(-32768, std::min(32767, q))); } return 0; }
OK(__sceSasRevType) OK(__sceSasRevEVOL) OK(__sceSasRevVON)
// ---- ATRAC3 and ATRAC3plus. A place in the stream is counted from the file's start and on past its end when it goes round.
struct Atr { bool used = false; u32 buf, size, file, data, align, bias; int ch, spf; bool plus; u32 end, off, ls, le; bool haveloop; int loops; u64 rd, wr; s64 cur; int skip; ATRAC3PContext *p = nullptr; ATRAC3Context *a = nullptr; u32 rate; std::vector<u8> extra; };
static Atr g_a[6];
static u32 frame_at(const Atr &t, u32 s) { return (s + t.off) / t.spf; } static u32 last(const Atr &t) { return t.data + (t.file - t.data) / t.align * t.align; }
static u32 loop_from(const Atr &t) { u32 f = t.haveloop ? frame_at(t, t.ls) : 0; return t.data + f * t.align; } static u32 loop_to(const Atr &t) { return t.haveloop ? std::min(last(t), t.data + (frame_at(t, t.le) + 1) * t.align) : last(t); }
static u32 file_at(const Atr &t, u64 p) { if (!t.loops) return p; u32 e = loop_to(t), b = loop_from(t); return p < e ? p : b + (p - e) % (e - b); }
static u64 stop(const Atr &t) { return t.loops ? ~0ull : last(t); }
static u64 at_open(u32 buf, u32 have, u32 size) {
    int id = 0; while (id < 6 && g_a[id].used) id++; if (id == 6) return 0x80630003; Atr &t = g_a[id]; t = Atr(); u8 h[512]; u32 n = std::min(have, 512u); from_guest(h, buf, n); auto l32 = [&](u32 o) { return h[o] | h[o + 1] << 8 | h[o + 2] << 16 | (u32)h[o + 3] << 24; }; auto l16 = [&](u32 o) { return h[o] | h[o + 1] << 8; };
    if (memcmp(h, "RIFF", 4)) { LOG("atrac: no RIFF at %08x", buf); return 0x80630006; } t.file = l32(4) + 8; u32 o = 12; t.end = 0;
    while (o + 8 <= n) { u32 q = l32(o + 4); if (!memcmp(h + o, "fmt ", 4)) { t.plus = l16(o + 8) == 0xfffe; t.ch = l16(o + 10); t.rate = l32(o + 16); t.align = l16(o + 20); if (!t.plus) t.extra.assign(h + o + 26, h + o + 26 + 14); } else if (!memcmp(h + o, "fact", 4)) { t.end = l32(o + 8); t.off = q >= 8 ? l32(o + 12) : 0; } else if (!memcmp(h + o, "smpl", 4) && l32(o + 8 + 28) > 0) { t.haveloop = true; t.ls = l32(o + 8 + 36 + 8); t.le = l32(o + 8 + 36 + 12); if (t.ls >= t.off) t.ls -= t.off, t.le -= t.off; } else if (!memcmp(h + o, "data", 4)) { t.data = o + 8; break; } o += 8 + q; }
    if (!t.data || !t.align) return 0x80630006; t.spf = t.plus ? 2048 : 1024; t.off += t.plus ? 368 : 69; t.buf = buf; t.size = size; t.rd = t.data; t.wr = have; t.skip = t.off; if (!t.end) t.end = (t.file - t.data) / t.align * t.spf; int al = t.align; if (t.plus) t.p = atrac3p_alloc(t.ch, &al); else t.a = atrac3_alloc(t.ch, &al, t.extra.data(), 14); t.used = true; LOGV("atrac %d: %s, %d channels, %u samples, frame %u, file %u KB, buffer %u KB, loop %d", id, t.plus ? "3plus" : "3", t.ch, t.end, t.align, t.file >> 10, size >> 10, t.haveloop); return id;
}
static Atr *at(u32 i) { return i < 6 && g_a[i].used ? &g_a[i] : nullptr; }
static int remain(const Atr &t) { if (!t.loops && t.wr >= last(t)) return t.file <= t.size ? -1 : -2; return (int)((t.wr - std::min(t.wr, t.rd)) / t.align); }
HLE(sceAtracSetHalfwayBufferAndGetID) { Lock l(S); return at_open(a0, a1, a2); }
HLE(sceAtracReleaseAtracID) { Lock l(S); Atr *t = at(a0); if (!t) return 0x80630005; if (t->p) atrac3p_free(t->p); if (t->a) atrac3_free(t->a); t->used = false; return 0; }
HLE(sceAtracDecodeData) {
    Lock l(S); Atr *t = at(a0); if (!t) return 0x80630005; static float fl[2][4096]; float *o[2] = {fl[0], fl[1]}; static std::vector<u8> b;
    for (;;) {
        if (t->cur >= t->end && !t->loops) { S32(a2, 0); S32(a3, 1); return 0x80630024; } if (t->rd + t->align > t->wr) { S32(a2, 0); S32(a3, t->rd >= stop(*t)); if (t0) S32(t0, 0); return t->rd >= stop(*t) ? 0x80630024 : 0x80630023; }
        b.resize(t->align + 64); u32 k = (t->rd - t->bias) % t->size, f = std::min(t->align, t->size - k); from_guest(b.data(), t->buf + k, f); if (f < t->align) from_guest(b.data() + f, t->buf, t->align - f); t->rd += t->align; int n = 0; if (t->p) atrac3p_decode_frame(t->p, o, &n, b.data(), t->align); else atrac3_decode_frame(t->a, o, &n, b.data(), t->align); if (n <= 0) { n = t->spf; memset(fl, 0, sizeof fl); }
        int from = std::min(n, t->skip); t->skip -= from; if (from == n) continue; int m = n - from; if (!t->loops) m = std::min<s64>(m, t->end - t->cur); auto c16_ = [](float v) { int q = (int)lrintf(v * 32768.f); return q > 32767 ? 32767 : q < -32768 ? -32768 : q; };
        if (a1) for (int i = 0; i < m; i++) { u32 x = c16_(fl[0][from + i]) & 0xffff, y = t->ch > 1 ? c16_(fl[1][from + i]) & 0xffff : x; S32(a1 + i * 4, x | y << 16); } t->cur += m; if (t->loops) { u32 e = t->haveloop ? t->le + 1 : t->end, bg = t->haveloop ? t->ls : 0; if (t->cur >= e && e > bg) t->cur = bg + (t->cur - e); }
        S32(a2, m); S32(a3, !t->loops && t->cur >= t->end); if (t0) S32(t0, remain(*t)); return 0;
    }
}
HLE(sceAtracGetRemainFrame) { Lock l(S); Atr *t = at(a0); if (!t) return 0x80630005; S32(a1, remain(*t)); return 0; }
HLE(sceAtracGetStreamDataInfo) { Lock l(S); Atr *t = at(a0); if (!t) return 0x80630005; u32 k = (t->wr - t->bias) % t->size, held = t->wr - std::min(t->wr, t->rd), room = std::min(t->size - held, t->size - k), f = file_at(*t, t->wr); if (!t->loops && t->wr >= last(*t)) room = 0; else room = std::min(room, (t->loops ? loop_to(*t) : t->file) - f); if (a1) S32(a1, t->buf + k); if (a2) S32(a2, room); if (a3) S32(a3, f); return 0; }
HLE(sceAtracAddStreamData) { Lock l(S); Atr *t = at(a0); if (!t) return 0x80630005; t->wr += a1; return 0; }
HLE(sceAtracSetLoopNum) { Lock l(S); Atr *t = at(a0); if (!t) return 0x80630005; if (!t->haveloop) return 0x80630021; t->loops = (s32)a1; return 0; }
HLE(sceAtracGetSoundSample) { Lock l(S); Atr *t = at(a0); if (!t) return 0x80630005; if (a1) S32(a1, t->end - 1); if (a2) S32(a2, t->haveloop ? t->ls : ~0u); if (a3) S32(a3, t->haveloop ? t->le : ~0u); return 0; }
HLE(sceAtracGetBitrate) { Lock l(S); Atr *t = at(a0); if (!t) return 0x80630005; S32(a1, t->align * 44100ull * 8 / t->spf / 1000); return 0; }
HLE(sceAtracGetInternalErrorInfo) { if (a1) S32(a1, 0); return 0; }
HLE(sceAtracGetBufferInfoForResetting) { Lock l(S); Atr *t = at(a0); if (!t) return 0x80630005; u32 f = frame_at(*t, a1); f = f > 0 ? f - 1 : 0; u32 p = t->data + f * t->align; S32(a2, t->buf); S32(a2 + 4, std::min(t->size, t->file - std::min(t->file, p))); S32(a2 + 8, t->align * 3); S32(a2 + 12, p); for (int i = 16; i < 32; i += 4) S32(a2 + i, 0); return 0; }
HLE(sceAtracResetPlayPosition) { Lock l(S); Atr *t = at(a0); if (!t) return 0x80630005; u32 f = frame_at(*t, a1), g = f > 0 ? f - 1 : 0; t->rd = t->bias = t->data + g * t->align; t->wr = t->rd + a2; t->cur = a1; t->skip = a1 + t->off - g * t->spf; if (t->p) atrac3p_flush_buffers(t->p); else atrac3_flush_buffers(t->a); return 0; }
