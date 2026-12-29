// Xbox 360 platform: start-up, the game's memory, controller, sound, log.
#include <pthread.h>
#include "../rt/rt.h"
#include "../rt/port.h"
#include "../rt/over.h"
#include <algorithm>
#include <stdarg.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include "xsdk/audio.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/thread.h"
#include "xsdk/xam.h"
static u32 g_w = 1280, g_h = 720;
u64 plat_ns() { static u64 t0; struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); u64 n = (u64)t.tv_sec * 1000000000ull + t.tv_nsec; if (!t0) t0 = n - 1000000; return n - t0; }
static std::string g_id; std::string save_dir() { return "game:/save/" + (g_id.empty() ? "" : g_id + "/"); } SysN *SysN::all; void trace_() {} void plat_nap(u32 ms) { struct timespec t = {0, (long)ms * 1000000}; nanosleep(&t, nullptr); }
// ---- the log: kept in memory and written by a thread of its own, so that nothing waits for the disk
static char g_lq[64 << 10]; static u32 g_ln; static FILE *g_log; static pthread_mutex_t g_lm = PTHREAD_MUTEX_INITIALIZER, g_lio = PTHREAD_MUTEX_INITIALIZER;
void log_out(const char *s) { pthread_mutex_lock(&g_lm); u32 n = strlen(s); if (g_ln + n + 1 < sizeof g_lq) { memcpy(g_lq + g_ln, s, n); g_ln += n; g_lq[g_ln++] = '\n'; } pthread_mutex_unlock(&g_lm); }
void log_flush() { static char b[sizeof g_lq]; pthread_mutex_lock(&g_lio); pthread_mutex_lock(&g_lm); u32 n = g_ln; memcpy(b, g_lq, n); g_ln = 0; pthread_mutex_unlock(&g_lm); if (n && g_log) { fwrite(b, 1, n, g_log); fflush(g_log); } pthread_mutex_unlock(&g_lio); }
void plat_quit();
void fatal(const char *f, ...) { char b[1024]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); LOG("FATAL %s", b); log_flush(); plat_nap(200); XamLoaderTerminateTitle(); for (;;) plat_nap(100); }
// The PSP's memory at the addresses the code was made for.
static bool memory(u32 at, u32 end); bool plat_memory(u32 at, u32 end) { return memory(at, end); }
void plat_thread_twin(const char *n, int) { std::string s = n; xsdk_thread_move(s == "wireless" ? 1 : s == "clock" ? 1 : s == "disc" ? 3 : 0); }      // the second player's
static bool memory(u32 at, u32 end) {
    void *b = (void *)(uintptr_t)at; uint32_t n = end - at; NTSTATUS s = NtAllocateVirtualMemory(&b, &n, MEM_RESERVE | MEM_COMMIT | MEM_LARGE_PAGES, PAGE_READWRITE, 0);
    if (!NT_SUCCESS(s) || (uintptr_t)b != at) { LOG("memory at %08X: 0x%08X, %p", (unsigned)at, (unsigned)s, b); return false; } return true;
}
// 4: the PSP's processor. 2: its graphics chip. 5: sound. 3: the disc. 1: the clock.
void plat_thread_started(const char *n, int) { std::string s = n; xsdk_thread_move(s == "ge" ? 2 : s == "sound" ? 5 : s == "disc" || s == "pictures" ? 3 : s == "clock" || s == "wireless" ? 1 : 4); }
static u32 g_user; static u32 g_motor;
static void lang_first() { switch (XGetLanguage()) { case 9: g_lang = 0; break; case 5: g_lang = 2; break; case 4: g_lang = 3; break; case 3: g_lang = 4; break; case 6: g_lang = 5; break; case 2: g_lang = 6; break; case 12: g_lang = 7; break; case 11: g_lang = 9; break; default: g_lang = 1; } }
void plat_rumble(float l, float r) {
    u32 a = (u32)(std::max(0.0f, std::min(1.0f, l)) * 65535), b = (u32)(std::max(0.0f, std::min(1.0f, r)) * 65535); if ((a ^ b << 16) == g_motor) return; g_motor = a ^ b << 16;
    INPUT_VIBRATION s = {}; s.left_motor_speed = a; s.right_motor_speed = b; XamInputSetState(g_user, 0, &s);
}
void plat_rumble2(float l, float r) {
    extern u32 g_user2; static u32 was; if (g_user2 > 3) return; u32 a = (u32)(std::max(0.0f, std::min(1.0f, l)) * 65535), b = (u32)(std::max(0.0f, std::min(1.0f, r)) * 65535); if ((a ^ b << 16) == was) return; was = a ^ b << 16; INPUT_VIBRATION s = {}; s.left_motor_speed = a; s.right_motor_speed = b; XamInputSetState(g_user2, 0, &s);
}
u32 g_user2 = 4;
u32 plat_game_language() { static const u32 k[LANGS] = {3, 1, 3, 2, 4, 5, 1, 4, 1, 4}; return k[g_lang]; }
static void pad_of(const INPUT_STATE &s, Pad *p) {
    const INPUT_GAMEPAD &g = s.gamepad; p->connected = true;
    p->lx = g.thumb_lx / 32767.0f; p->ly = g.thumb_ly / 32767.0f; p->rx = g.thumb_rx / 32767.0f; p->ry = g.thumb_ry / 32767.0f;
    p->lt = g.left_trigger / 255.0f; p->rt = g.right_trigger / 255.0f;
    static const struct { u32 x, b; } m[] = {{INPUT_GAMEPAD_A, PAD_A}, {INPUT_GAMEPAD_B, PAD_B}, {INPUT_GAMEPAD_X, PAD_X}, {INPUT_GAMEPAD_Y, PAD_Y}, {INPUT_GAMEPAD_LEFT_SHOULDER, PAD_LB}, {INPUT_GAMEPAD_RIGHT_SHOULDER, PAD_RB},
        {INPUT_GAMEPAD_START, PAD_START}, {INPUT_GAMEPAD_BACK, PAD_BACK}, {INPUT_GAMEPAD_DPAD_UP, PAD_UP}, {INPUT_GAMEPAD_DPAD_DOWN, PAD_DOWN}, {INPUT_GAMEPAD_DPAD_LEFT, PAD_LEFT}, {INPUT_GAMEPAD_DPAD_RIGHT, PAD_RIGHT}, {INPUT_GAMEPAD_LEFT_THUMB, PAD_L3}, {INPUT_GAMEPAD_RIGHT_THUMB, PAD_R3}};
    for (auto &e : m) if (g.buttons & e.x) p->buttons |= e.b;
}
void plat_pad(Pad *p) {
    memset(p, 0, sizeof *p);
    static u32 &user = g_user; INPUT_STATE s = {};
    if (XamInputGetState(user, 0, &s) != ERROR_SUCCESS) { bool ok = false; for (u32 u = 0; u < 4 && !ok; u++) if (XamInputGetState(u, 0, &s) == ERROR_SUCCESS) { user = u; ok = true; } if (!ok) return; }
    pad_of(s, p);
}
void plat_pad2(Pad *p) {      // the first controller that is not the first player's
    memset(p, 0, sizeof *p); u32 &user = g_user2; INPUT_STATE s = {}; if (user != g_user && user < 4 && XamInputGetState(user, 0, &s) == ERROR_SUCCESS) { pad_of(s, p); return; }
    for (u32 u = 0; u < 4; u++) if (u != g_user && XamInputGetState(u, 0, &s) == ERROR_SUCCESS) { user = u; pad_of(s, p); return; }
}
void plat_signin() { u32 r = XamShowSigninUI(1, 0); LOG("XamShowSigninUI %08X", (unsigned)r); }
bool plat_system_ui() { return xsdk_system_ui_open(); }
static volatile bool g_hush;
static void leave() { g_hush = true; plat_rumble(0, 0); extern volatile bool g_mute; g_mute = true; plat_nap(120); for (int i = 0; i < 6; i++) ov_frame([] {}); plat_nap(200); log_flush(); }
void plat_quit() { LOG("back to the dashboard"); leave(); XamLoaderLaunchTitle(nullptr, 0); XamLoaderTerminateTitle(); for (;;) plat_nap(100); }
void plat_restart() { LOG("back to the first menu"); leave(); { char d[16] = "VCSAGAIN"; u32 t = (u32)time(nullptr); memcpy(d + 8, &t, 4); xsdk_launch("game:/default.xex", d, 12); } LOG("could not start again"); for (;;) plat_nap(100); }
// 16-bit stereo at the mixer's rate into the kernel's 48 kHz float frames.
void plat_audio(const s16 *d, int n, int rate) {
    static bool open, dead; static float *f; static int at; static float pos, l0, r0;
    if (dead) return; if (g_hush) memset(const_cast<s16 *>(d), 0, n * 4);
    if (!open) { NTSTATUS s = xsdk_audio_open(12); if (!NT_SUCCESS(s)) { LOG("xsdk_audio_open 0x%08X", (unsigned)s); dead = true; return; } open = true; }
    const float step = rate / 48000.0f;
    for (int i = 0; i < n; i++) {
        float l = d[i * 2] / 32768.0f, r = d[i * 2 + 1] / 32768.0f;
        for (; pos < 1; pos += step) {
            if (!f) { NTSTATUS s; do s = xsdk_audio_next_frame(1000, &f); while (s == STATUS_IO_TIMEOUT); if (s != STATUS_SUCCESS) { dead = true; return; } memset(f, 0, XSDK_AUDIO_FRAME_FLOATS * 4); at = 0; }
            f[XSDK_AUDIO_FRONT_LEFT * 256 + at] = l0 + (l - l0) * pos; f[XSDK_AUDIO_FRONT_RIGHT * 256 + at] = r0 + (r - r0) * pos;
            if (++at == XSDK_AUDIO_FRAME_SAMPLES) { xsdk_audio_queue_frame(); f = nullptr; }
        }
        pos -= 1; l0 = l; r0 = r;
    }
}

extern "C" const unsigned char g_xdbf[];
// ---- when something breaks: the log says where, and the game tries to go on past it
struct Fault { u32 code, flags, next, at, params, p[2]; }; struct FaultPtrs { Fault *rec; u8 *ctx; };
static int on_fault(FaultPtrs *f) {
    static volatile int n; int k = __sync_add_and_fetch(&n, 1); const Fault &r = *f->rec; u8 *c = f->ctx; auto reg = [&](int i) -> u32 & { return *(u32 *)(c + 0x18 + i * 8 + 4); }; u32 sp = reg(1);
    if (k <= 12) {
        LOG("FAULT %d: code %08X at %08X, %s %08X, lr %08X, thread %u", k, (unsigned)r.code, (unsigned)r.at, r.p[0] ? "writing" : "reading", (unsigned)r.p[1], (unsigned)*(u32 *)(c + 12), t_ctx ? t_ctx->tid : 0);
        for (int i = 0; i < 32; i += 8) LOG("  r%d: %08X %08X %08X %08X %08X %08X %08X %08X", i, (unsigned)reg(i), (unsigned)reg(i + 1), (unsigned)reg(i + 2), (unsigned)reg(i + 3), (unsigned)reg(i + 4), (unsigned)reg(i + 5), (unsigned)reg(i + 6), (unsigned)reg(i + 7));
        char b[400]; int o = 0; u32 q = sp; for (int i = 0; i < 28; i++) { if (q < 0x10000 || q & 3) break; u32 up = *(volatile u32 *)(uintptr_t)q; if (up <= q || up - q > 0x100000) break; o += snprintf(b + o, sizeof b - o, " %08X", (unsigned)*(volatile u32 *)(uintptr_t)(up + 4)); q = up; } b[o] = 0; LOG("  from%s", b);
    }
    if ((r.code != 0xC0000005 && r.code != 0x80000002) || k > 3000) { LOG("cannot go on"); log_flush(); XamLoaderTerminateTitle(); }
    u32 w = *(u32 *)(uintptr_t)r.at, op = w >> 26, d = w >> 21 & 31, x = w >> 1 & 1023; bool load = op == 32 || op == 34 || op == 40 || op == 42 || op == 58 || (op == 31 && (x == 23 || x == 87 || x == 279 || x == 343 || x == 21 || x == 341 || x == 534 || x == 790 || x == 532)); if (r.code == 0xC0000005 && !r.p[0] && load) *(u64 *)(c + 0x18 + d * 8) = 0;
    *(u32 *)(c + 8) = r.at + 4; return -1;
}
static void fault_open() { HANDLE k = 0; void *p = nullptr; if (XexGetModuleHandle("xboxkrnl.exe", &k) || XexGetProcedureAddress(k, 0x36D, &p) < 0 || !p) { LOG("no fault handler"); return; } ((u32 (*)(u32, u32))p)((u32)(uintptr_t)on_fault, (u32)(uintptr_t)on_fault); }
static u32 free_kb();
u32 plat_spare_kb() { u32 f = free_kb(); return f > (150u << 10) ? std::min<u32>(150u << 10, f - (130u << 10)) : 0; }
static u32 free_kb() { MM_QUERY_STATISTICS_RESULT q = {}; q.size = sizeof q; return MmQueryStatistics(&q) < 0 ? 0 : q.title.available_pages * 4; }
extern volatile u32 g_presented; extern u32 g_gpu_limit; void gx_log(); void sound_start(); void kernel_dump();
std::string plat_other_name() { char n[20] = {}; bool one = false; for (u32 u = 0; u < 4; u++) if (XamUserGetSigninState(u) && XamUserGetName(u, n, 16) == ERROR_SUCCESS && n[0]) { if (one) return n; one = true; } return ""; }
std::string plat_name() { char n[20] = {}; for (u32 u = 0; u < 4; u++) if (XamUserGetSigninState(u) && XamUserGetName(u, n, 16) == ERROR_SUCCESS && n[0]) return n; return "Player"; }
bool plat_who() {      // the saves are kept apart by the console's profile
    for (u32 u = 0; u < 4; u++) { uint64_t id = 0; if (!XamUserGetSigninState(u) || XamUserGetXUID(u, 1, &id) != ERROR_SUCCESS || !id) continue; char h[20]; snprintf(h, sizeof h, "%08X%08X", (unsigned)(id >> 32), (unsigned)id); g_id = h; LOG("profile %s", h); mkdir(("game:/save/" + g_id).c_str(), 0777); return true; } LOG("no profile signed in"); return false;
}
int main() {
    if (*(const volatile unsigned char *)g_xdbf != 'X') return 1;      // keeps the name and icon in the program
    g_root = "game:/"; mkdir("game:/save", 0777); g_log = fopen("game:/log.txt", "wb"); xsdk_thread_move(0);
    LOG("Vice City Stories 360 v1.4.3 - port BOXXY"); fault_open(); lang_first();
    { char d[12] = {}; u32 t = 0; g_again = xsdk_launch_data(d, 12) >= 12 && !memcmp(d, "VCSAGAIN", 8); memcpy(&t, d + 8, 4); if (g_again && (u32)time(nullptr) - t > 90) g_again = false; LOG(g_again ? "started again by itself" : "a fresh start"); }
    if (!memory(0x44000000, 0x44200000) || !memory(0x48400000, ARENA_END)) fatal("no memory for the game"); LOG("%u KB free", free_kb());
    if (!gfx_open(&g_w, &g_h)) fatal("no display");
    config(false); sound_start(); void opening(); opening(); { u32 g_tex_kb(); u32 f = free_kb() + g_tex_kb(); g_gpu_limit = f > (56u << 10) ? std::min<u32>(120u << 20, (f - (40u << 10)) << 10) : 24u << 20; LOG("%u KB free, pictures may take %u KB", f, g_gpu_limit >> 10); } extern volatile bool g_mute; g_loading = g_mute = true; letters_open(); if (g_lobby == 2) g_split = 1; ge_start(); kernel_start(); if (g_lobby == 2 && !twin_start()) g_split = 0, g_lobby = 1; loading_show(); u32 was = 0; int still = 0, sec = 0;
    for (;;) { for (int i = 0; i < 25; i++) plat_nap(20), loading_tick(); log_flush(); if (++sec % 20 == 0 && sec < 1200) gx_log(), LOG("%u KB free", free_kb()); if (g_presented != was) was = g_presented, still = 0; else if (++still == 16) { LOG("the picture has stood still for eight seconds"); kernel_dump(); } }
}
