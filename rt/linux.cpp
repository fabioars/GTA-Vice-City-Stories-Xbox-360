// Host platform for development.
#include "rt.h"
#include "port.h"
#include "match.h"
#include <signal.h>
#include <stdarg.h>
#ifndef __powerpc__
#include <execinfo.h>
#endif
#include <stdlib.h>
#include <sys/mman.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>
static u64 real_() { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000ull + t.tv_nsec; } u64 plat_ns() {      // slowly while it is filmed (REC="a,b;c,d"), faster between
    static u64 t0 = real_(); static struct W { double a, b; } w[24]; static int n = -1; static double slow, out; if (n < 0) { int k = 0; slow = getenv("SLOW") ? atof(getenv("SLOW")) : 1; out = getenv("SLOW0") ? atof(getenv("SLOW0")) : getenv("SLOWAT") || getenv("REC") ? 1 : slow; if (const char *q = getenv("REC")) { while (k < 24 && sscanf(q, "%lf,%lf", &w[k].a, &w[k].b) == 2) { w[k].a = (w[k].a - .15) * 1e9; w[k].b *= 1e9; k++; q = strchr(q, ';'); if (!q) break; q++; } } else if (const char *q = getenv("SLOWAT")) w[0].a = atof(q) * 1e9, w[0].b = 1e15, k = 1; n = k; }
    double r = real_() - t0, v = 0; for (int k = 0; k < n; k++) { double gap = (w[k].a - v) * out; if (r < gap) return (u64)(v + r / out) + 1000000; r -= gap; v = w[k].a; double in = (w[k].b - w[k].a) * slow; if (r < in) return (u64)(v + r / slow) + 1000000; r -= in; v = w[k].b; } return (u64)(v + r / out) + 1000000; }
void log_out(const char *s) { puts(s); } std::string save_dir() { return g_root + "save/"; } void plat_thread_started(const char *, int) {}
SysN *SysN::all;
struct Step { double t; char k; float a, b, d; }; static std::vector<Step> g_st; std::string g_shots; double g_shot_every = 1; static double g_end = 30;
void plat_pad(Pad *p) { double t = plat_ns() / 1e9; p->connected = true; for (auto &s : g_st) { double l = s.k == 'b' ? (s.b ? s.b : .15) : s.d; if (t < s.t || t > s.t + l) continue; if (s.k == 'b') p->buttons |= (u32)s.a; if (s.k == 'l') p->lx = s.a, p->ly = s.b; if (s.k == 'r') p->rx = s.a, p->ry = s.b; if (s.k == 'g') p->rt = s.a; if (s.k == 'G') p->lt = s.a; } }
static FILE *g_pcm; void plat_audio(const s16 *d, int n, int) { static u64 next; u64 t = plat_ns(); if (next < t) next = t; next += n * 1000000000ull / 44100; if (!g_pcm && getenv("PCM")) g_pcm = fopen(getenv("PCM"), "wb"); if (g_pcm) fwrite(d, 4, n, g_pcm); s64 w = next - plat_ns() - 30000000; if (w > 0) usleep(w / 1000); }
#ifdef __powerpc__
void trace_() { u32 *f = (u32 *)__builtin_frame_address(0); std::string o; for (int i = 0; i < 30 && f; i++) { char b[16]; snprintf(b, 16, " %x", f[1]); o += b; u32 *n = (u32 *)f[0]; if (n <= f) break; f = n; } LOG("  from%s", o.c_str()); }
#else
void trace_() { void *b[40]; int n = backtrace(b, 40); char **s = backtrace_symbols(b, n); std::string o; for (int i = 2; i < n; i++) { std::string q = s[i]; size_t x = q.find("f_48"); if (x != std::string::npos) o += " " + q.substr(x + 2, 8); } LOG("  from%s", o.c_str()); }
#endif
void kernel_dump(); void th_trace(int id);
static void crash(int s, siginfo_t *i, void *) { static __thread bool in; if (in) _exit(2); in = true; LOG("signal %d at %p", s, i->si_addr); trace_(); kernel_dump(); fflush(stdout); _exit(1); }
void fatal(const char *f, ...) { char b[1024]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); LOG("FATAL %s", b); trace_(); kernel_dump(); fflush(stdout); _exit(1); }
#include <stdarg.h>
#ifndef __powerpc__
#include <sys/time.h>
static u32 g_hist[1 << 22]; static u64 g_ntick; static void prof(int, siginfo_t *, void *u) { if (plat_ns() / 1e9 < atof(getenv("PROF"))) return; u64 p = ((ucontext_t *)u)->uc_mcontext.gregs[REG_RIP]; g_ntick++; g_hist[p < (1u << 26) ? p >> 4 : 0]++; }
static void prof_out() { FILE *f = fopen("/tmp/vcs/prof.txt", "w"); fprintf(f, "%llu ticks\n", (unsigned long long)g_ntick); for (u32 i = 0; i < 1u << 22; i++) if (g_hist[i]) fprintf(f, "%x %u\n", i << 4, g_hist[i]); fclose(f); }
#endif
int main(int ac, char **av) {
    for (int i = 1; i < ac; i++) { std::string a = av[i]; if (a == "-v") g_verbose = 1; else if (a == "-e") g_end = atof(av[++i]); else if (a == "-shots") { g_shots = av[++i]; g_shot_every = atof(av[++i]); } else if (a[0] >= '0' && a[0] <= '9') { Step s = {}; char k; sscanf(a.c_str(), "%lf:%c:%f,%f,%f", &s.t, &k, &s.a, &s.b, &s.d); s.k = k; if (k == 'g' || k == 'G' || k == 'h' || k == 'H') s.d = s.b; g_st.push_back(s); } else g_root = a + "/"; }
    setvbuf(stdout, nullptr, _IOLBF, 0); void *m = mmap((void *)ARENA_BASE, ARENA_END - ARENA_BASE, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE | MAP_NORESERVE, -1, 0); if (m != (void *)ARENA_BASE) { perror("arena"); return 1; }
    if (mmap((void *)0x54000000ul, 0x7900000, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE | MAP_NORESERVE, -1, 0) != (void *)0x54000000ul) { perror("second arena"); return 1; }
    static char alt[65536]; stack_t ss = {alt, 0, sizeof alt}; sigaltstack(&ss, nullptr); struct sigaction sa = {}; sa.sa_sigaction = crash; sa.sa_flags = SA_SIGINFO; for (int s : {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT}) sigaction(s, &sa, nullptr);
    { struct sigaction u = {}; u.sa_handler = [](int) { trace_(); }; u.sa_flags = SA_RESTART; sigaction(SIGUSR1, &u, nullptr); }
#ifndef __powerpc__
    if (getenv("PROF")) { struct sigaction u = {}; u.sa_sigaction = prof; u.sa_flags = SA_RESTART | SA_SIGINFO; sigaction(SIGPROF, &u, nullptr); struct itimerval v = {{0, 1000}, {0, 1000}}; setitimer(ITIMER_PROF, &v, nullptr); }
#endif
    if (!getenv("INTRO")) { if (!rt_load((g_root + "game/image.bin").c_str())) { puts("no image"); return 1; } gfx_packs(); }
    config(false); if (const char *l = getenv("UILANG")) g_lang = atoi(l), g_known = true; void sound_start(); sound_start(); if (getenv("AGAIN")) g_again = true; if (getenv("COOP")) { extern volatile int g_coop; g_coop = 1; } if (const char *w = getenv("WANT")) { g_want = atoi(w); if (g_want == 2) g_want_save = getenv("WSAVE") ? getenv("WSAVE") : "S92F1"; } extern volatile bool g_mute; if (getenv("INTRO")) { u32 w, h; gfx_open(&w, &h); void opening(); opening(); g_loading = g_mute = !getenv("NOSHOW"); }
     if (const char *w = getenv("MATCH")) { sscanf(w, "%d,%d", &g_rules.mode, &g_rules.place); match_ask(); g_want = 3; }
     if (const char *l = getenv("LOBBY")) g_lobby = atoi(l), g_want = 3; if (g_lobby == 2) g_split = 1; letters_open(); ge_start(); kernel_start(); if (g_lobby == 2) twin_start(); if (g_loading) loading_show();
    void gx_log(); int sec = 0; double dq = getenv("DUMPS") ? atof(getenv("DUMPS")) : 1e9; int dn = 0; while (plat_ns() / 1e9 < g_end) { if ((int)(plat_ns() / 5e9) != sec) sec = plat_ns() / 5e9, gx_log(); loading_tick(); usleep(dn ? 2300 : 20000); if (plat_ns() / 1e9 > dq && dn < 25) dn++, th_trace(261); } LOG("end"); if (getenv("VTST")) { void vts_out(); vts_out(); }
#ifndef __powerpc__
    if (getenv("PROF")) prof_out();
#endif
    if (getenv("SYSN")) for (SysN *q = SysN::all; q; q = q->next) LOG("  %s %u", q->s, q->n); kernel_dump(); fflush(stdout); _exit(0);
}
u32 plat_game_language() { static const u32 k[LANGS] = {3, 1, 3, 2, 4, 5, 1, 4, 1, 4}; return k[g_lang]; }
std::string plat_other_name() { return ""; } std::string plat_name() { const char *n = getenv("NAME"); return n ? n : "BOXXY"; } void plat_signin() {} bool plat_system_ui() { return false; } bool plat_who() { return true; } void plat_rumble(float l, float r) { if (l + r > 0) LOGV("rumble %g %g", l, r); } void plat_restart() { LOG("restart"); fflush(stdout); _exit(0); }
void plat_pad2(Pad *p) { *p = {}; double t = plat_ns() / 1e9; p->connected = true; for (auto &s : g_st) { double l = s.k == 'B' ? (s.b ? s.b : .15) : s.d; if (t < s.t || t > s.t + l) continue; if (s.k == 'B') p->buttons |= (u32)s.a; if (s.k == 'L') p->lx = s.a, p->ly = s.b; if (s.k == 'R') p->rx = s.a, p->ry = s.b; if (s.k == 'h') p->rt = s.a; if (s.k == 'H') p->lt = s.a; } }
void plat_rumble2(float, float) {} void plat_thread_twin(const char *, int) {} bool plat_memory(u32, u32) { return true; }
void plat_quit() { LOG("quit"); _exit(0); }

u32 plat_spare_kb() { return getenv("SPARE") ? atoi(getenv("SPARE")) : 150 << 10; }
