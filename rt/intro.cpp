// Before the game: the opening and the notices.
#include "over.h"
#include <algorithm>
#include <math.h>
#include <stdarg.h>
#include <time.h>
#include <string>
extern "C" {
#include "film/film.h"
}
#include "port.h"
void ov_free(u32 id);
static pthread_mutex_t g_fl = PTHREAD_MUTEX_INITIALIZER; struct Tx { u32 k, w, h; }; static Tx g_tx[8];
extern "C" {
void logf_c(const char *f, ...) { char b[512]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); LOG("%s", b); }
uint32_t plat_ms(void) { return plat_ns() / 1000000; } void plat_sleep(uint32_t ms) { struct timespec t = {0, (long)ms * 1000000}; nanosleep(&t, nullptr); } void plat_core(int n) { static const char *const c[6] = {"0", "clock", "ge", "disc", "4", "sound"}; plat_thread_started(c[n % 6], 0); }
void plat_lock(void) { pthread_mutex_lock(&g_fl); } void plat_unlock(void) { pthread_mutex_unlock(&g_fl); }
// a picture that changes sixty times a second: three in turn, so that none is written while it is drawn
void gfx_tex_set(int id, int w, int h, const uint32_t *px) { Tx &t = g_tx[id]; t.k = (t.k + 1) % 3; t.w = w; t.h = h; ov_raw(0x20000 + id * 4 + t.k, w, h, px); }
int gfx_tex_new(int w, int h, const uint32_t *px) { static int n; int id = ++n % 8; gfx_tex_set(id, w, h, px); return id; } void gfx_tex_free(int id) { for (int k = 0; k < 3; k++) ov_free(0x20000 + id * 4 + k); }
}
void film_add(s32 *acc, int n) { if (pthread_mutex_trylock(&g_fl)) return; fast_mix(acc, n); pthread_mutex_unlock(&g_fl); }
static u32 pressed() { static u32 was = ~0u; Pad p = {}; plat_pad(&p); u32 n = p.buttons & ~was; was = p.buttons; return n; }
static volatile bool g_packed, g_go; bool rt_load(const char *); void gfx_packs();
static Fast *g_f; static float g_al;
static void film_draw() { int t = fast_tex(g_f); if (t <= 0) return; int h, w = fast_size(g_f, &h); float k = std::min(1280.f / w, 720.f / h); if (fabsf(h * k - 720) < 12) k = 720.f / h; u32 a = (u32)(g_al * 255) << 24 | 0xffffff; ov_pic(0x20000 + t - 1, 640 - w * k / 2, 360 - h * k / 2, w * k, h * k, a); }
static bool g_second;      // the first film has the machine to itself
static void first_() { static bool did; if (g_packed && !did) did = true, gfx_first(); }
static void show(const char *n) {      // to its end, or until a button
    g_f = fast_open((g_root + "game/videos/" + n).c_str()); if (!g_f) { g_go = true; return; } u32 out = 0, t0 = plat_ms(); pressed();
    for (;;) { u32 p = pressed(), t = plat_ms(); if (t - t0 < 1000) p = 0; if (p & (PAD_A | PAD_B | PAD_START) && !out) out = t; g_al = out ? 1 - (t - out) / 300.f : 1; if (g_al <= 0 || fast_ended(g_f)) break; if (!g_go && fast_read(g_f)) g_go = true; if (g_second) first_(); ov_frame(film_draw); }
    g_go = true; g_al = 0; ov_frame([] {}); ov_frame([] {}); ov_frame([] {}); fast_close(g_f); g_f = nullptr;
}
void ring_draw(float cx, float cy, u32 c) {      // the turning ring
    enum { N = 24, S = 32 }; int k = plat_ms() / 42 % N; static bool made[N]; if (!made[k]) { static u32 px[S * S]; for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { float dx = x + .5f - S / 2, dy = y + .5f - S / 2, r = sqrtf(dx * dx + dy * dy), in = std::max(0.f, std::min(1.f, 2.4f - fabsf(r - 11))), a = atan2f(dx, -dy) / 6.2831853f - (float)k / N; a -= floorf(a); px[y * S + x] = (u32)(in * (a > .72f ? 1 : .35f) * 255) << 24 | 0xffffff; } ov_raw(0x30000 + k, S, S, px); made[k] = true; }
    ov_pic(0x30000 + k, cx - S / 2, cy - S / 2, S, S, c);
}
static u32 g_t0;
static bool notice_open() {      // BOXXY's own page in the language chosen, without its ring
    std::vector<u8> b(1280 * 720 * 3); FILE *f = fopen((g_root + "game/backgrounds/notice" + std::to_string(g_lang) + ".bin").c_str(), "rb"); if (!f) return false; setvbuf(f, nullptr, _IONBF, 0); size_t n = fread(b.data(), 1, b.size(), f); fclose(f); if (n != b.size()) return false;
    std::vector<u32> px(1280 * 720); for (size_t i = 0; i < px.size(); i++) px[i] = 0xff000000 | b[i * 3 + 2] << 16 | b[i * 3 + 1] << 8 | b[i * 3]; return ov_raw(0x10010, 1280, 720, px.data());
}
static void notices() {
    float s = (plat_ms() - g_t0) / 1000.f, a = std::max(0.f, std::min(1.f, std::min(s / .5f, (10.f - s) / .4f))); u32 k = (u32)(a * 255) << 24; ov_pic(0x10010, 0, 0, 1280, 720, k | 0xffffff); ring_draw(1189, 663, k | 0xffffff);
}
// ---- are the game's files all here? looked at while the opening is up
static std::string g_lack; static int g_nlack, g_nall; static volatile bool g_looked;
static void *look(void *) {
    plat_thread_started("disc", 0); while (!g_go) plat_sleep(5); u32 t0 = plat_ms();      // the first film has the disc to itself until it is all in memory
    if (!rt_load((g_root + "game/image.bin").c_str())) fatal("game/image.bin is missing"); gfx_packs(); LOG("the program and its pictures read in %u ms", plat_ms() - t0); __sync_synchronize(); g_packed = true; FILE *f = fopen((g_root + "game/disc.idx").c_str(), "rb"); auto lack = [&](const std::string &n, const char *why) { if (!g_nlack++) g_lack = n; if (g_nlack <= 12) LOG("%s: %s", n.c_str(), why); };
    if (!f) lack("disc.idx", "missing"); else { char l[400]; while (fgets(l, sizeof l, f)) { unsigned at, n; int k = 0; if (sscanf(l, "%u %u %n", &at, &n, &k) < 2 || !k) continue; std::string p = l + k; while (!p.empty() && (p.back() == '\n' || p.back() == '\r')) p.pop_back(); g_nall++; FILE *g = fopen((g_root + "game/" + p).c_str(), "rb"); if (!g) { lack(p, "missing"); continue; } fseek(g, 0, SEEK_END); if ((u32)ftell(g) != n) lack(p, "incomplete"); fclose(g); } fclose(f); }
    for (const char *n : {"port.pak", "videos/boxxy.bxf", "videos/titles.bxf", "backgrounds/loading1.bin", "backgrounds/loading13.bin", "backgrounds/notice0.bin", "backgrounds/notice9.bin"}) { g_nall++; if (FILE *g = fopen((g_root + "game/" + n).c_str(), "rb")) fclose(g); else lack(n, "missing"); }
    LOG("%d files looked at, %d missing or incomplete", g_nall, g_nlack); g_looked = true; return nullptr;
}
static void lacking() {
    ov_text(640, 180, 62, 0xffed82b4, tv(V_MISSING), 1); ov_text(640, 290, 38, ~0u, std::to_string(g_nlack) + " " + tv(V_MISSOF) + " " + std::to_string(g_nall), 1); ov_text(640, 345, 34, 0xffb8a8c0, std::string(tv(V_FIRST)) + " " + g_lack, 1); ov_text(640, 420, std::min(34.f, 34 * 1200 / ov_width(tv(V_COPY), 34)), ~0u, tv(V_COPY), 1); ov_button(BT_A, 590, 560, 34); ov_text(634, 557, 34, 0xffd8c8e0, tv(V_EXIT));
}
void plat_quit();
static void who_() {      // the console's own window to choose a profile, over the loading picture
    plat_signin(); u32 t0 = plat_ms(); bool seen = false; for (;;) { ov_frame(loading_draw); bool ui = plat_system_ui(); seen |= ui; u32 t = plat_ms() - t0; if (seen ? !ui && t > 700 : t > 4000) break; } plat_who();
}
bool g_again;      // started by itself, from "back to the main menu"
void opening() {
    pthread_t h; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 128 << 10); pthread_create(&h, &a, look, nullptr);
    if (!g_again) show("boxxy.bxf"), g_second = true, show("titles.bxf"); g_go = true; while (!g_packed) ov_frame([] { ring_draw(1189, 663, ~0u); }); first_(); if (!g_known) choose_language(); if (!g_again) { if (notice_open()) { g_t0 = plat_ms(); while (plat_ms() - g_t0 < 10000) ov_frame(notices); ov_frame([] {}); ov_frame([] {}); ov_frame([] {}); ov_free(0x10010); } who_(); } else plat_who(); while (!g_looked) ov_frame(loading_draw);
    if (g_nlack) { pressed(); for (;;) { ov_frame(lacking); if (pressed() & (PAD_A | PAD_B | PAD_START)) plat_quit(); } }
    before_game();
}
