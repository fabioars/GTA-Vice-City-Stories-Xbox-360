// The port's own menus: before the game, and over it. Each page draws itself and reads the pad once a frame.
#include "over.h"
#include "port.h"
#include "keys.h"
#include <algorithm>
#include <math.h>
#include <sys/stat.h>
#include <dirent.h>
#include <time.h>
#include <functional>
#include "words.inc"
#include "match.h"
#include "words2.inc"
#include "words3.inc"
const char *tv(int k) { return g_lang < LATER ? vW[k][g_lang] : vW2[k][g_lang - LATER]; }
static const char *tx_(int k) { if (g_lang < LATER) return kW[k][g_lang]; for (auto &l : kW2) if (l.k == k) return l.w[g_lang - LATER]; return kW[k][1]; }
static std::string tx(int k) { return tx_(k); } const char *words(int k) { return tx_(k); }
static u32 pc_(u32 c, float a) { return (c & 0xffffff) | (u32)((c >> 24) * a) << 24; }
// ---- what the pages draw with
static int g_ntex; static struct TexT { bool on; } g_t[64]; static int tex_new(int w, int h, const u32 *px) { int k = 1; while (k < 64 && g_t[k].on) k++; g_t[k].on = ov_raw(0x40000 + k, w, h, px); (void)g_ntex; return k; }
static void tex_set(int k, int w, int h, const u32 *px) { ov_raw(0x40000 + k, w, h, px); } void ov_free(u32 id); static void tex_free(int k) { ov_free(0x40000 + k); g_t[k].on = false; }
static void gfx_shape(int k, float x, float y, float w, float h, u32 c) { if (k) ov_pic(0x40000 + k, x, y, w, h, c); else ov_rect(x, y, w, h, c); }
static void gfx_blit(int k, float x, float y, float w, float h, float al, int) { gfx_shape(k, x, y, w, h, (u32)(al * 255) << 24 | (k ? 0xffffff : 0)); }
static std::string keyed(const std::string &s);
enum { LH = 51 }; static float ui_width(const std::string &t, float k) { return ov_width(keyed(t), LH * k); }
static void ui_text(int, const std::string &t_, float x, float y, float k, int al, u32 c) { std::string t = keyed(t_); float e = std::max(1.f, 1.6f * k); int a = al < 0 ? 0 : al == 0 ? 1 : 2; u32 d = (u32)((c >> 24) * .8f) << 24; ov_text(x - e, y + e, LH * k, d, t, a); ov_text(x + e, y + e, LH * k, d, t, a); ov_text(x, y, LH * k, c, t, a); }
static bool picture(const std::string &n, int *tex) {
    std::vector<u8> b(1280 * 720 * 3); size_t got = 0; std::vector<u32> px(1280 * 720, 0xff100404); bool ok = false; if (FILE *f = fopen((g_root + "game/backgrounds/" + n).c_str(), "rb")) { setvbuf(f, nullptr, _IONBF, 0); got = fread(b.data(), 1, b.size(), f); ok = got >= 1280 * 720 * 2; fclose(f); }
    if (got == b.size()) for (size_t i = 0; i < px.size(); i++) px[i] = 0xff000000 | b[i * 3 + 2] << 16 | b[i * 3 + 1] << 8 | b[i * 3]; else
    if (ok) for (size_t i = 0; i < px.size(); i++) { u32 v = b[i * 2] | b[i * 2 + 1] << 8, r = v >> 11, g = v >> 5 & 63, q = v & 31; px[i] = 0xff000000 | (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (q << 3 | q >> 2); }
    if (*tex) tex_set(*tex, 1280, 720, px.data()); else *tex = tex_new(1280, 720, px.data()); return ok;
}
static u32 g_load_at; static void backdrop_() { ov_rect(0, 0, 1280, 720, 0xff180322); }
enum { ARTS = 13 }; static struct { int tex[2], now = -1, fade; FILE *f; std::vector<u8> b; size_t got; bool next; u32 since, last, load; int bag[ARTS], left; } A;
static int art_pick() { static u32 z; if (!z) z = (u32)time(nullptr) * 2654435761u ^ (u32)(plat_ns() >> 10); static int was = -1; if (!A.left) { for (int i = 0; i < ARTS; i++) A.bag[i] = i; A.left = ARTS; } for (;;) { z = z * 1664525 + 1013904223; int k = (z >> 16) % A.left, a = A.bag[k]; if (a == was) continue; A.bag[k] = A.bag[--A.left]; return was = a; } }
static bool art_read(int slot, size_t most) {      // true: the picture is there
    if (!A.f) { A.f = fopen((g_root + "game/backgrounds/loading" + std::to_string(art_pick() + 1) + ".bin").c_str(), "rb"); if (!A.f) return false; setvbuf(A.f, nullptr, _IONBF, 0); A.b.resize(1280 * 720 * 2); A.got = 0; }
    size_t n = fread(A.b.data() + A.got, 1, std::min(most, A.b.size() - A.got), A.f); A.got += n; if (n && A.got < A.b.size()) return false; fclose(A.f); A.f = nullptr; if (A.got < A.b.size()) return false;
    static std::vector<u32> px; px.resize(1280 * 720); for (size_t i = 0; i < px.size(); i++) { u32 v = A.b[i * 2] | A.b[i * 2 + 1] << 8, r = v >> 11, g = v >> 5 & 63, q = v & 31; px[i] = 0xff000000 | (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (q << 3 | q >> 2); }
    if (A.tex[slot]) tex_set(A.tex[slot], 1280, 720, px.data()); else A.tex[slot] = tex_new(1280, 720, px.data()); return true;
}
static void art_draw() {
    u32 t = plat_ms(); if (A.now < 0 || A.load != g_load_at || t - A.last > 3000) { if (A.f) fclose(A.f), A.f = nullptr; A.load = g_load_at; A.next = false; A.fade = 0; int k = A.now < 0 ? 0 : !A.now; A.now = art_read(k, 1280 * 720 * 2) ? k : -1; A.since = plat_ms(); }
    t = A.last = plat_ms(); if (A.now < 0) { backdrop_(); return; } u32 on = t - A.since; if (!A.next && on > 600) A.next = art_read(!A.now, 98304);
    gfx_blit(A.tex[A.now], 0, 0, 1280, 720, 1, 0); if (!A.fade && A.next && on > 5000) A.fade = t | 1; if (A.fade) { float k = (t - A.fade) / 800.f; gfx_blit(A.tex[!A.now], 0, 0, 1280, 720, std::min(1.f, k), 1); if (k >= 1) { A.now = !A.now; A.next = false; A.fade = 0; A.since = t; } }
}
static void art_drop() { if (A.now < 0 || plat_ms() - A.last < 3000) return; for (int &x : A.tex) if (x) tex_free(x), x = 0; if (A.f) fclose(A.f), A.f = nullptr; std::vector<u8>().swap(A.b); A.now = -1; }
bool g_autosave = true; static volatile u32 g_saved_at; void autosaved() { g_saved_at = plat_ms() | 1; }
void loading_draw() { art_draw(); ov_rect(0, 590, 1280, 130, 0, 0xb0000000); ui_text(0, tv(V_LOADING), 1166, 647, .62f, 1, 0xffffffff); ring_draw(1189, 663, 0xffffffff); if (g_autosave) { std::string n = tx(W_A_NOTE); float k = std::min(.42f, 760 / std::max(1.f, ui_width(n, 1))); ring_draw(66, 663, 0xb0ffffff); ui_text(0, n, 90, 653, k, -1, 0xb0ffffff); } }
static u32 g_was[2] = {~0u, ~0u}; static u32 keys(int who, Pad *out = nullptr) { Pad p = {}; if (who) plat_pad2(&p); else plat_pad(&p); if (out) *out = p; u32 s = (p.ly > .6f ? PAD_UP : p.ly < -.6f ? PAD_DOWN : 0) | (p.lx > .6f ? PAD_RIGHT : p.lx < -.6f ? PAD_LEFT : 0), b = p.buttons | s, n = b & ~g_was[who]; g_was[who] = b; return n; }
static void row(int slot, float x, float y, float w, bool on, const std::string &a, const std::string &b = "", float h = 44) { float z = h < 34 ? .54f : h < 40 ? .6f : .68f; if (on) gfx_shape(0, x, y, w, h, 0xd8b0285c); ui_text(slot, a, x + 18, y + 4 - (44 - h) * .3f, z, -1, on ? 0xffffffff : 0xffb8b8b8); if (!b.empty()) ui_text(slot + 1, on ? "<  " + b + "  >" : b, x + w - 18, y + 4 - (44 - h) * .3f, z, 1, on ? 0xffffffff : 0xffb8b8b8); }
// The names of buttons as their pictures: "LT / RT" and the like, words apart; what is not all names stays as it is
std::string bt_keys(const std::string &s) {
    static const struct { const char *n; int k; } all[] = {{"Y", BT_Y}, {"X", BT_X}, {"A", BT_A}, {"B", BT_B}, {"LB", BT_LB}, {"RB", BT_RB}, {"LT", BT_LT}, {"RT", BT_RT}, {"LS", BT_LS}, {"RS", BT_RS}, {"L3", BT_L3}, {"R3", BT_R3}, {"BACK", BT_BACK}, {"START", BT_START}};
    if (s == "< >") return bt_text(BT_LR); std::string o; size_t i = 0; while (i < s.size()) { size_t e = s.find(' ', i); if (e == std::string::npos) e = s.size(); std::string w = s.substr(i, e - i); if (w == "/" || w == "+") o += " " + w + " "; else { int k = -1; for (auto &a : all) if (w == a.n) k = a.k; if (k < 0) return s; o += bt_text(k); } i = e + 1; } return o.empty() ? s : o;
}
// A hint is the buttons, then two spaces or a colon, then what they do ("A  Select", "A: select", "LT / RT  Zoom"); several stand four or more spaces apart. Each one's buttons become pictures.
static std::string hint_keys(const std::string &p) { size_t e = std::string::npos, n = 0; for (auto s : {"  ", " : ", ": "}) { size_t q = p.find(s); if (q != std::string::npos && q && q < e) e = q, n = strlen(s); } if (e == std::string::npos) return p; std::string h = p.substr(0, e), k = bt_keys(h); return k == h ? p : k + " " + p.substr(e + n); }
static std::string keyed(const std::string &s) { if (s.size() < 3 || s.find_first_of("ABXYLRS<") == std::string::npos) return s; std::string o; size_t i = 0; while (i < s.size()) { size_t e = s.find("    ", i); if (e == std::string::npos) { o += hint_keys(s.substr(i)); break; } size_t z = s.find_first_not_of(' ', e); if (z == std::string::npos) z = s.size(); o += hint_keys(s.substr(i, e - i)) + s.substr(e, z - e); i = z; } return o; }
static void hint(const std::string &s, float y = 640) { float x = 64; size_t i = 0; int n = 0; while (i < s.size()) { size_t e = s.find("      ", i); std::string p = s.substr(i, e == std::string::npos ? e : e - i); ui_text(290 + n, p, x, y, .5f, -1, 0xffa8a8a8); x += ui_width(p, .5f) + 28; n++; if (e == std::string::npos) break; i = e + 6; } }
static void panel(float x, float y, float w, float h, const std::string &t) { gfx_shape(0, x, y, w, h, 0xc8000000); gfx_shape(0, x, y, w, 4, 0xffb0285c); if (!t.empty()) ui_text(220, t, x + 22, y + 14, .95f, -1, 0xffffffff); }
static bool repeat(const Pad &p, int *d) { static u32 hold, step; bool side = p.buttons & (PAD_LEFT | PAD_RIGHT) || fabsf(p.lx) > .6f; u32 now = plat_ms(); if (!side) { hold = 0; return false; } if (!hold) { hold = step = now; return false; } if (now - hold > 350 && now - step > 70) { step = now; *d = p.buttons & PAD_RIGHT || p.lx > .6f ? 1 : -1; return true; } return false; }
static void veil(u32 c = 0xa0000000) { gfx_shape(0, 0, 0, 1280, 720, c); }
static void foot(const std::string &s) { gfx_shape(0, 0, 676, 1280, 44, 0xd0000000); hint(s, 682); }
static void keys_hint() { gfx_shape(0, 56, 664, 520, 36, 0xb0000000); hint(tx(W_L_KEYS), 668); } static std::string num_(int n) { return std::to_string(n); }
volatile int g_page; static int g_at; static const char *const kLang[LANGS] = {"Português (Brasil)", "English", "Español", "Français", "Deutsch", "Italiano", "日本語", "Русский", "Filipino", "Polski"};
// ---- the settings and the buttons, kept in one file for all who play here
int g_lang = 1; bool g_known, g_vib_on = true, g_invert, g_subs = true; float g_sens = .5f; int g_bright = 288, g_sfx = 112, g_music = 96; volatile bool g_sets_new;
extern int g_outfit; extern bool g_route;
void config(bool wr) {
    std::string p = g_root + "save/config.txt"; FILE *f = fopen(p.c_str(), wr ? "wb" : "rb"); if (!f) return;
    if (wr) { fprintf(f, "1 %d %d %d %d %d %d %d %d %d %d %d %d %d %d\nkeys %d", g_lang, g_sixty, g_hd_on, g_lamps, g_drops_on, (int)lrintf(g_fov * 100), g_bright, g_sfx, g_music, g_subs, g_vib_on, g_invert, (int)lrintf(g_sens * 100), g_autosave, g_scheme); for (int i = 0; i < KEYS; i++) fprintf(f, " %u", (unsigned)g_key[i]); fprintf(f, "\noutfit2 %d\nroute %d\n", g_outfit, g_route); }
    else { int v[15] = {}, n = 0; while (n < 15 && fscanf(f, "%d", v + n) == 1) n++; if (n == 15 && v[0] == 1 && v[1] >= 0 && v[1] < LANGS) { auto lim = [](int a, int b, int c) { return std::max(b, std::min(c, a)); }; g_known = true; g_lang = v[1]; g_sixty = v[2]; g_hd_on = v[3]; g_lamps = v[4]; g_drops_on = v[5]; g_fov = lim(v[6], 80, 130) / 100.f; g_bright = lim(v[7], 64, 480); g_sfx = lim(v[8], 0, 127); g_music = lim(v[9], 0, 127); g_subs = v[10]; g_vib_on = v[11]; g_invert = v[12]; g_sens = lim(v[13], 0, 100) / 100.f; g_autosave = v[14]; }
        int k; if (fscanf(f, " keys %d", &k) == 1 && k >= 0 && k <= SCHEMES) { if (k < SCHEMES) keys_scheme(k); else { bool ok = true; for (int i = 0; i < KEYS; i++) { unsigned b; if (fscanf(f, "%u", &b) != 1) { ok = false; break; } g_key[i] = b; } g_scheme = SCHEMES; if (!ok || !keys_fit()) keys_scheme(0); } } }
    if (wr) { Rules &r = g_rules; fprintf(f, "match %d %d %d %d %d %d\n", r.mode, r.place, r.car[0], r.car[1], r.skin[0], r.skin[1]); for (int i = 0; i < MT_N; i++) fprintf(f, "rule %d %d %d\n", i, r.goal[i], r.mins[i]); }
    if (!wr) { char l[256]; int k, a, b, d, e, g; Rules &r = g_rules; while (fgets(l, sizeof l, f)) if (sscanf(l, "outfit2 %d", &k) == 1 && k >= 0 && k < kSkinsN) g_outfit = k; else if (sscanf(l, "route %d", &k) == 1) g_route = k != 0; else if (sscanf(l, "match %d %d %d %d %d %d", &k, &a, &b, &g, &d, &e) == 6) { r.mode = k >= 0 && k < MT_N ? k : 0; r.place = a >= 0 && a < PLACES ? a : 0; r.car[0] = b >= 0 && b < cheat_cars() ? b : 2; r.car[1] = g >= 0 && g < cheat_cars() ? g : 5; r.skin[0] = d >= 0 && d < kSkinsN ? d : 0; r.skin[1] = e >= 0 && e < kSkinsN ? e : 0; } else if (sscanf(l, "rule %d %d %d", &k, &a, &b) == 3 && k >= 0 && k < MT_N && a >= 0 && a < GOALS && b >= 0 && b < MINS) r.goal[k] = a, r.mins[k] = b; }
    fclose(f);
}
// ---- before the game
static std::function<void()> g_fn; static void go(std::function<void()> f) { g_fn = std::move(f); ov_frame([] { g_fn(); }); }
void choose_language() {
    int at = g_lang; bool done = false; keys(0);
    static const char *const head[LANGS] = {"Escolha o idioma", "Choose your language", "Elige el idioma", "Choisis la langue", "Sprache wählen", "Scegli la lingua", "言語を選択してください", "Выберите язык", "Pumili ng wika", "Wybierz język"}, *const foot_[LANGS] = {"Continuar", "Continue", "Continuar", "Continuer", "Weiter", "Continua", "決定", "Продолжить", "Magpatuloy", "Kontynuuj"};
    while (!done) go([&] {
        u32 p = keys(0); if (p & PAD_UP) at = (at + LANGS - 1) % LANGS; if (p & PAD_DOWN) at = (at + 1) % LANGS; g_lang = at; if (p & (PAD_A | PAD_START)) { config(true); done = true; }
        art_draw(); ov_rect(0, 0, 1280, 720, 0x40000000, 0x40000000); panel(40, 30, 500, 654, ""); ui_text(0, head[at], 290, 46, 1, 0, 0xffffffff); for (int i = 0; i < LANGS; i++) { if (i == at) gfx_shape(0, 60, 112 + i * 51, 460, 46, 0xd8b0285c); ui_text(0, kLang[i], 290, 114 + i * 51, .8f, 0, i == at ? 0xffffffff : 0xffa8a8a8); }
        float fw = ui_width(foot_[at], .66f); ov_button(BT_A, 290 - fw / 2 - 34, 641, 32); ui_text(0, foot_[at], 290 - fw / 2 + 6, 640, .66f, -1, 0xffe0e0e0);
    });
}
struct SaveGame { std::string id, name, when, key; }; static std::vector<SaveGame> g_saves;
static void find_saves() {
    g_saves.clear(); for (int n = 1; n <= 9; n++) { std::string id = n == 9 ? "S92FA" : "S92F" + num_(n - 1); FILE *f = fopen((save_dir() + id + ".sav").c_str(), "rb"); if (!f) continue; char b[168] = {}; size_t k = fread(b, 1, sizeof b, f); fclose(f); if (k < sizeof b || memcmp(b, "VCSS", 4)) continue; b[135] = b[167] = 0; std::string t = b + 8, w = b + 136; g_saves.push_back({id, t, w.size() > 15 ? w.substr(0, 5) + "  " + w.substr(11, 5) : w, w.size() > 15 ? w.substr(6, 4) + w.substr(3, 2) + w.substr(0, 2) + w.substr(11) : w}); }
}
static const SaveGame *newest() { const SaveGame *r = nullptr; for (auto &g : g_saves) if (!r || g.key >= r->key) r = &g; return r; }
u32 cable(); extern volatile int g_lobby;
void coop_ask(bool on); extern volatile int g_coop; extern int g_outfit;       // coop.cpp
static bool second_pad() { static bool on; static u32 t; if (!t || plat_ms() - t > 500) { Pad p = {}; plat_pad2(&p); on = p.connected; t = plat_ms() | 1; } return on; }
#include "match_ui.inc"
static void coop_words(float y) { int l[2] = {W_O_LOOKAFTER, second_pad() ? W_O_TIP : W_O_PAD}; for (int i = 0; i < 2; i++) { std::string t = tx(l[i]); ui_text(246 + i, t, 82, y + i * 34, std::min(.5f, 668 / std::max(1.f, ui_width(t, 1))), -1, i ? 0xffffd24a : 0xffc8c8c8); } }
static int story2_page() {      // -1 back, 1 the last game, 2 a new one, 3 one of the saves: for two
    const SaveGame *last = newest(); int k[4], n = 0; if (last) k[n++] = 0; k[n++] = 1; if (last) k[n++] = 2; k[n++] = 3; u32 p = keys(0); int &at = g_at; at = std::min(at, n - 1); if (p & PAD_UP) at = (at + n - 1) % n; if (p & PAD_DOWN) at = (at + 1) % n; int d = (p & PAD_RIGHT ? 1 : 0) - (p & PAD_LEFT ? 1 : 0); if (k[at] == 3 && (d || p & PAD_A)) g_outfit = (g_outfit + (d ? d : 1) + kSkinsN) % kSkinsN;
    art_draw(); panel(56, 34, 720, 100 + n * 48 + 84, tx(W_O_STORY2)); for (int i = 0; i < n; i++) row(202 + i * 2, 64, 96 + i * 48, 704, i == at, tx(k[i] == 0 ? W_H_CONT : k[i] == 1 ? W_H_NEW : k[i] == 2 ? W_H_LOAD : W_O_SKIN), k[i] == 0 ? last->name : k[i] == 3 ? num_(g_outfit + 1) : ""); coop_words(106 + n * 48); card(1, g_outfit % kSkinsN, 800, 34, 300, 560, false);
    if (p & PAD_B) return -1; if (p & (PAD_A | PAD_START) && k[at] < 3) return k[at] + 1; return 0;
}
static int main_page() {      // 1 goes on with the last game, 2 a new one, 3 the saves, 6 the settings, 7 the controller, 8 out, 10 the cheats
    static const int t[10] = {W_H_CONT, W_H_NEW, W_H_LOAD, W_M_MULTI, W_L_LINK, W_H_SET, W_H_CTRL, W_H_QUIT, W_O_STORY2, W_P_CHEATS}, ord[] = {0, 1, 2, 8, 3, 4, 9, 5, 6, 7}; const SaveGame *last = newest(); int k[10], n = 0; for (int i : ord) if ((i != 0 && i != 2) || last) k[n++] = i;
    u32 p = keys(0); int &at = g_at; at = std::min(at, n - 1); if (p & PAD_UP) at = (at + n - 1) % n; if (p & PAD_DOWN) at = (at + 1) % n; art_draw(); enum { RH = 46 }; float Y = 316 - n * RH / 2.f; ov_rect(0, 0, 1280, 720, 0x90000000, 0x60000000); ov_pic(0x10003, 712, 82, 512, 512); panel(56, Y - 8, 520, 16 + n * RH, "");
    for (int i = 0; i < n; i++) row(202 + i * 2, 62, Y + i * RH, 508, i == at, tx(t[k[i]])); { int q = k[at]; std::string s = q == 0 ? last->name : q == 1 ? tv(V_STORY_D) : q == 8 ? tx(W_O_STORY2_D) : q == 3 ? tx(W_M_MULTI_D) : q == 4 ? cable() ? tv(V_LINK_D) : tx(W_L_CABLE) : q == 2 ? xwords(X_LOAD) : q == 5 ? xwords(X_SETS) : q == 6 ? xwords(X_CTRL) : q == 9 ? xwords(X_CHEAT) : xwords(X_QUIT), a = q == 0 ? std::string(xwords(X_LAST)) + "   " + last->when : ""; float z = std::min(.52f, 600 / std::max(1.f, ui_width(s, 1))), w = std::max(ui_width(s, z), a.empty() ? 0 : ui_width(a, .4f)) + 36, h = a.empty() ? 42 : 66, y = Y + at * RH + 23 - h / 2; gfx_shape(0, 590, y, w, h, 0xe0000000); gfx_shape(0, 590, y, 4, h, 0xffb0285c); if (!a.empty()) ui_text(0, a, 608, y + 4, .4f, -1, 0xffffd24a); ui_text(222, s, 608, y + (a.empty() ? 7 : 28), z, -1, 0xffffffff); }
    if (k[at] == 4 && !cable()) p &= ~(PAD_A | PAD_START);
    return p & (PAD_A | PAD_START) ? k[at] + 1 : 0;
}
static int coop_page() {      // the same from the story's own pause
    static int at; u32 n = keys(0); int d = (n & PAD_RIGHT ? 1 : 0) - (n & PAD_LEFT ? 1 : 0); if (n & (PAD_UP | PAD_DOWN)) at = !at; if (at && (d || n & PAD_A)) g_outfit = (g_outfit + (d ? d : 1) + kSkinsN) % kSkinsN; int r = 0; bool on = g_coop == 1 || g_coop == 2; if (!at && n & PAD_A && (on || second_pad())) coop_ask(!on), r = 1;
    veil(); panel(56, 110, 720, 270, tx(W_P_COOP)); row(240, 64, 172, 704, !at, tx(on ? W_O_STOP : W_O_START)); row(242, 64, 220, 704, at, tx(W_O_SKIN), num_(g_outfit + 1)); coop_words(286); card(1, g_outfit % kSkinsN, 800, 60, 300, 560, false); foot(tx(W_P_KEYS)); if (r || n & (PAD_B | PAD_START)) config(true); return n & (PAD_B | PAD_START) ? -1 : r;
}
static int saves_page(std::string *pick) {
    int n = g_saves.size(); u32 p = keys(0); int &at = g_at; if (n) { at = std::min(at, n - 1); if (p & PAD_UP) at = (at + n - 1) % n; if (p & PAD_DOWN) at = (at + 1) % n; } art_draw(); panel(56, 34, 1168, 90 + std::max(1, n) * 48, tx(W_H_LOAD)); if (!n) ui_text(223, tx(W_H_NONE), 80, 96, .6f, -1, 0xffc8c8c8);
    for (int i = 0; i < n; i++) { std::string a = (g_saves[i].id == "S92FA" ? tx(W_H_AUTO) + std::string(": ") : num_(g_saves[i].id[4] - '0' + 1) + ".  ") + g_saves[i].name; float z = std::min(.56f, 900 / std::max(1.f, ui_width(a, 1))); if (i == at) gfx_shape(0, 64, 88 + i * 48, 1152, 44, 0xd8b0285c); ui_text(202, a, 82, 95 + i * 48, z, -1, i == at ? 0xffffffff : 0xffb8b8b8); ui_text(203, g_saves[i].when, 1200, 95 + i * 48, .5f, 1, 0xffa8a8a8); }
    if (p & PAD_B) return -1; if (n && p & (PAD_A | PAD_START)) { *pick = g_saves[at].id; return 1; } return 0;
}
extern bool g_route; static const char *const kWay[LANGS] = {"Rota no mapa", "Route on the map", "Ruta en el mapa", "Itinéraire sur la carte", "Route auf der Karte", "Percorso sulla mappa", "マップのルート", "Маршрут на карте", "Ruta sa mapa", "Trasa na mapie"};      // the line on the map
static int sets_page(bool menu) {
    enum { LANG_, TEX, LAMP, DROP, FPS, FOV, BRI, SFX, MUS, SUB, VIB, INV, SEN, WAY, ASAVE, N }; std::string t[N] = {tx(W_S_LANG), tv(V_HD), tv(V_LIGHTS), tv(V_DROPS), tx(W_S_FPS), tv(V_FOV), tx(W_S_BRI), tx(W_S_SFX), tx(W_S_MUS), tx(W_S_SUB), tx(W_S_VIB), tx(W_S_INV), tx(W_S_SEN), kWay[g_lang], tx(W_H_AUTO)};
    int o = menu ? 0 : 1, M = N - o; static int at; if (at < o) at = o; Pad q; u32 p = keys(0, &q); int d = (p & PAD_RIGHT ? 1 : 0) - (p & PAD_LEFT ? 1 : 0); int e = d; repeat(q, &e); if (at == FOV || at == BRI || at == SFX || at == MUS || at == SEN) d = e; if (p & PAD_UP) at = (at - o + M - 1) % M + o; if (p & PAD_DOWN) at = (at - o + 1) % M + o; bool flip = d || p & PAD_A; auto lim = [](int v, int a, int b) { return std::max(a, std::min(b, v)); };
    if (flip) switch (at) { case LANG_: if (menu) g_lang = (g_lang + (d ? d : 1) + LANGS) % LANGS; break; case TEX: g_hd_on = !g_hd_on; break; case LAMP: g_lamps = !g_lamps; break; case DROP: g_drops_on = !g_drops_on; break; case FPS: g_sixty = !g_sixty; break; case SUB: g_subs = !g_subs; break; case VIB: g_vib_on = !g_vib_on; if (g_vib_on) plat_rumble(.6f, .4f), plat_sleep(180), plat_rumble(0, 0); break; case INV: g_invert = !g_invert; break; case ASAVE: g_autosave = !g_autosave; break; case WAY: g_route = !g_route; break; }
    if (d) switch (at) { case FOV: g_fov = lim(lrintf(g_fov * 20) + d, 16, 26) / 20.f; break; case BRI: g_bright = lim(g_bright + d * 16, 64, 480); break; case SFX: g_sfx = lim(g_sfx + d * 6, 0, 127); break; case MUS: g_music = lim(g_music + d * 6, 0, 127); break; case SEN: g_sens = lim(lrintf(g_sens * 20) + d, 0, 20) / 20.f; break; } if (flip) g_sets_new = true;
    if (menu) art_draw(); else veil(); panel(56, 20, 800, 78 + M * 41, tx(W_H_SET)); auto pc = [](float v) { return num_(lrintf(v * 100)) + "%"; };
    for (int i = o; i < N; i++) { std::string v; bool on = false, sw = false; switch (i) { case LANG_: v = kLang[g_lang]; break; case TEX: on = g_hd_on, sw = true; break; case LAMP: on = g_lamps, sw = true; break; case DROP: on = g_drops_on, sw = true; break; case FPS: v = g_sixty ? "60" : "30"; break; case FOV: v = pc(g_fov); break; case BRI: v = pc((g_bright - 64) / 416.f); break; case SFX: v = pc(g_sfx / 127.f); break; case MUS: v = pc(g_music / 127.f); break; case SUB: on = g_subs, sw = true; break; case VIB: on = g_vib_on, sw = true; break; case INV: on = g_invert, sw = true; break; case ASAVE: on = g_autosave, sw = true; break; case WAY: on = g_route, sw = true; break; case SEN: v = pc(g_sens); break; } if (sw) v = tx(on ? W_M_ON : W_M_OFF); row(240, 64, 84 + (i - o) * 41, 784, i == at, t[i], v, 39); }
    if (p & (PAD_B | (menu ? 0 : PAD_START))) { config(true); return -1; } return 0;
}
static int keys_page() {      // what every button does, and changing it
    static const struct { int k, w; } foot[] = {{K_RUN, W_K_RUN}, {K_JUMP, W_K_JUMP}, {K_ENTER, W_K_ENTER}, {K_FIRE, W_K_FIRE}, {K_AIM, W_K_AIM}, {K_ACT, W_K_ACT}, {K_NEXT, W_K_NEXT}, {K_PREV, W_K_PREV}, {K_BACK, W_K_BACK}, {K_CAM, W_K_CAM}}, car[] = {{C_GAS, W_K_GAS}, {C_BRAKE, W_K_BRAKE}, {C_HAND, W_K_HAND}, {C_SIDE, W_K_SIDE}, {C_LEFT, W_K_LEFT}, {C_RIGHT, W_K_RIGHT}, {C_BACK, W_K_BACK}, {C_SHOOT, W_K_DRIVE}, {C_FIRE, W_K_FIRE}, {C_ENTER, W_K_ENTER}, {C_HORN, W_K_HORN}, {C_MIS, W_K_MIS}, {C_CAM, W_K_CAM}};
    enum { F = sizeof foot / sizeof *foot, V = sizeof car / sizeof *car }; static int at, side; static bool wait_, free_; Pad p = {}; plat_pad(&p); u32 n = keys(0), raw = p.buttons | (p.lt > .6f ? PAD_LT : 0) | (p.rt > .6f ? PAD_RT : 0); int r = 0;      // at 0: the layout
    if (wait_) { if (!raw) free_ = true; else if (free_) { u32 one = raw & (0u - raw); if (one & (PAD_START | PAD_BACK)) wait_ = false; else { keys_set(side ? car[at - 1].k : foot[at - 1].k, one); wait_ = false; config(true); } } }
    else { int rows = side ? V : F; if (n & PAD_UP) at = (at + rows) % (rows + 1); if (n & PAD_DOWN) at = (at + 1) % (rows + 1); int d = (n & PAD_RIGHT ? 1 : 0) - (n & PAD_LEFT ? 1 : 0);
        if (d && !at) keys_scheme((g_scheme + d + (g_scheme == SCHEMES ? 0 : SCHEMES)) % SCHEMES), config(true); else if (d) side = !side, at = std::min(at, side ? (int)V : (int)F); if (n & PAD_X) keys_scheme(0), config(true); if (n & PAD_A && at) wait_ = true, free_ = false; if (n & (PAD_B | PAD_START | PAD_BACK)) r = -1; }
    if (g_page) veil(); else art_draw(); { std::string t = tx(W_K_SCHEMES); size_t q = 0; for (int k = 0; k < g_scheme; k++) q = t.find(',', q) + 1; size_t e = t.find(',', q); gfx_shape(0, 56, 22, 1168, 48, 0xd0000000); row(200, 56, 24, 1168, !at, tx(W_K_SCHEME), t.substr(q, e == std::string::npos ? e : e - q)); }
    for (int s = 0; s < 2; s++) { float x = s ? 650 : 56; int c = s ? V : F; gfx_shape(0, x, 78, 574, 574, 0xd0000000); gfx_shape(0, x, 78, 574, 4, 0xffb0285c); ui_text(220 + s, tx(s ? W_K_CAR : W_K_FOOT), x + 18, 84, .72f, -1, 0xffffffff);
        for (int i = 0; i < c; i++) { auto &q = s ? car[i] : foot[i]; float y = 126 + i * 40; bool on = s == side && at == i + 1; if (on) gfx_shape(0, x + 6, y, 562, 38, 0xd8b0285c); ui_text(224 + s * 30 + i * 2, on && wait_ ? tx(W_K_PRESS) : key_name(g_key[q.k]), x + 556, y + 5, .52f, 1, 0xffffd24a); std::string t = tx(q.w); ui_text(225 + s * 30 + i * 2, t, x + 18, y + 4, std::min(.55f, 340 / std::max(1.f, ui_width(t, 1))), -1, on ? 0xffffffff : 0xffe0e0e0); } }
    gfx_shape(0, 56, 664, 900, 36, 0xb0000000); hint(tx(W_K_HINT), 668); return r;
}
static int cheats_page(bool menu = false) {      // menu: before a game is on, only what can be left on
    static int at, car, who; static const int all_[] = {CH_GOD, CH_AMMO, CH_LAW, CH_TOUGH, CH_GRIP, CH_GREEN, CH_MAD, CH_RIOT, CH_BLACK, CH_ARMED, CH_CLOCK, CH_SPEED, CH_STARS, CH_HOUR, CH_SKY, CH_HEALTH, CH_MONEY, CH_GUN1, CH_GUN2, CH_GUN3, CH_CAR, CH_SKIN, CH_BOOM, CH_OFF}, few_[] = {CH_GOD, CH_AMMO, CH_LAW, CH_TOUGH, CH_GRIP, CH_GREEN, CH_MAD, CH_RIOT, CH_BLACK, CH_ARMED, CH_CLOCK, CH_SPEED, CH_OFF}; const int *order = menu ? few_ : all_, N = menu ? sizeof few_ / 4 : sizeof all_ / 4, SHOW = 12; at %= N;
    const char *w[CH_N] = {tx_(W_C_GOD), tx_(W_C_AMMO), tx_(W_C_LAW), tx_(W_C_TOUGH), tx_(W_C_GRIP), tx_(W_C_GREEN), tx_(W_C_MAD), tv(V_RIOT), tx_(W_C_BLACK), tx_(W_C_ARMED), tx_(W_C_CLOCK), tx_(W_C_SPEED), tx_(W_C_STARS), tx_(W_C_HOUR), tx_(W_C_SKY), tx_(W_C_HEALTH), tx_(W_C_MONEY), tx_(W_C_GUN1), tx_(W_C_GUN2), tv(V_GUN3), tx_(W_C_CAR), tx_(W_M_SKIN), tx_(W_C_BOOM), tx_(W_C_OFF)};
    Pad p; u32 n = keys(0, &p); int d = (n & PAD_RIGHT ? 1 : 0) - (n & PAD_LEFT ? 1 : 0); repeat(p, &d); if (n & PAD_UP) at = (at + N - 1) % N; if (n & PAD_DOWN) at = (at + 1) % N; int k = order[at]; static u32 said; static int saidk = -1; bool use = n & PAD_A;
    if (k < CH_ONOFF) { if (use || d) g_cheat[k] = !g_cheat[k]; } else if (k == CH_SPEED) { if (use || d) g_tempo = (g_tempo + (d ? d : 1) + 3) % 3; } else if (k == CH_STARS) { if (use || d) { int s = std::max(0, std::min(6, (int)g_stars + (d ? d : 1))); g_stars = s; cheat_ask(k, s); } } else if (k == CH_HOUR) { if (use || d) g_hour = ((int)g_hour + (d ? d : 1) + 24) % 24, cheat_ask(k, g_hour); } else if (k == CH_SKY) { if (use || d) g_skies = (g_skies + (d ? d : 1) + 6) % 6, cheat_ask(k, g_skies); } else if (k == CH_CAR) { if (d) car = (car + d + cheat_cars()) % cheat_cars(); if (use) cheat_ask(k, car), saidk = k, said = plat_ms(); } else if (k == CH_SKIN) { if (d) who = (who + d + kSkinsN) % kSkinsN; if (use) cheat_ask(k, who), saidk = k, said = plat_ms(); } else if (use) { if (menu) { for (bool &q : g_cheat) q = false; g_tempo = 1; } else cheat_ask(k); saidk = k; said = plat_ms(); }
    if (menu) art_draw(); else veil(); panel(300, 30, 680, 70 + SHOW * 46, tx(W_P_CHEATS)); int top = std::max(0, std::min((int)N - SHOW, at - SHOW / 2)); auto part = [](std::string s, int i) { size_t a = 0; while (i--) a = s.find(',', a) + 1; size_t e = s.find(',', a); return s.substr(a, e == std::string::npos ? e : e - a); };
    for (int i = 0; i < SHOW; i++) { int q = order[top + i]; std::string v; bool on = false; if (q < CH_ONOFF) on = g_cheat[q], v = tx(on ? W_M_ON : W_M_OFF); else if (q == CH_SPEED) v = g_tempo == 0 ? "0.5x" : g_tempo == 2 ? "1.6x" : "1x", on = g_tempo != 1; else if (q == CH_STARS) v = num_((int)g_stars); else if (q == CH_HOUR) v = num_((int)g_hour) + ":00"; else if (q == CH_SKY) v = part(tx(W_C_SKYS), g_skies), on = g_skies; else if (q == CH_CAR) v = cheat_car(car); else if (q == CH_SKIN) v = num_(who + 1); if (saidk == q && plat_ms() - said < 1200) v = tx(W_C_DONE); row(240 + i * 2, 308, 92 + i * 46, 664, top + i == at, w[q], v); if (on) gfx_shape(0, 300, 94 + i * 46, 6, 40, 0xff7de07d); }
    if (k == CH_SKIN) card(0, who, 996, 30, 260, 500, false); if (k == CH_CAR) { gfx_shape(0, 996, 30, 270, 160, 0xc8000000); int t = photo(g_garage, car); if (t) gfx_shape(t, 1003, 36, 256, 144, 0xffffffff); }
    gfx_shape(0, 972, 92, 6, SHOW * 46, 0x60ffffff); gfx_shape(0, 972, 92 + SHOW * 46.f * top / N, 6, SHOW * 46.f * SHOW / N, 0xffb0285c); foot(tx(W_C_KEYS)); return n & (PAD_B | PAD_START) ? -1 : 0;
}
static int stats_page() { Pad p; u32 n = keys(0, &p); Stat s = g_stat; static const int w[8] = {W_S_PROG, W_S_MISS, W_S_MONEY, W_S_DAYS, W_S_KILL, W_S_CARS, W_S_DEAD, W_S_JAIL}; veil(); panel(340, 110, 600, 76 + 8 * 46, tx(W_P_STATS)); for (int i = 0; i < 8; i++) { char b[32]; int v[8] = {0, s.missions, s.money, s.days, s.killed, s.cars, s.dead, s.jail}; if (!i) snprintf(b, sizeof b, "%.1f%%", s.prog); else snprintf(b, sizeof b, i == 2 ? "$%d" : "%d", v[i]); row(240 + i * 2, 348, 172 + i * 46, 584, false, tx(w[i]), b); } foot(tx(W_P_KEYS)); return n & (PAD_B | PAD_A | PAD_START) ? -1 : 0; }
static int sure_page() { static int at; Pad p; u32 n = keys(0, &p); if (n & (PAD_UP | PAD_DOWN)) at = !at; veil(); panel(380, 230, 520, 210, tx(W_P_MENU)); { std::string t = tx(W_P_SURE); ui_text(246, t, 402, 290, std::min(.5f, 476 / ui_width(t, 1)), -1, 0xffc8c8c8); } row(240, 388, 334, 504, !at, tx(W_P_NO)); row(242, 388, 384, 504, at, tx(W_P_YES)); foot(tx(W_P_KEYS)); if (n & PAD_A && at) { plat_restart(); } return n & (PAD_A | PAD_B | PAD_START) ? -1 : 0; }
void before_game() {
    disc_first(); int pg = 0; g_at = 0; keys(0); keys(1); { std::string f = save_dir() + "next.txt"; if (FILE *q = fopen(f.c_str(), "rb")) fclose(q), remove(f.c_str()), pg = 20; } find_saves(); g_want = 0; g_load_at = plat_ms(); bool out = false;
    while (!out) go([&] {
        int r = 0; switch (pg) {
        case 0: r = main_page(); keys_hint(); if (r == 1) g_want = 2, g_want_save = newest()->id; if (r == 2) g_want = 1; if (r == 4) pg = 20; if (r == 5) online_stop(), g_want = 3, g_lobby = 1; if (r == 3) pg = 4, g_at = 0; if (r == 6) pg = 5; if (r == 7) pg = 6; if (r == 8) plat_quit(); if (r == 10) pg = 8; if (r == 9) pg = 7, g_at = 0; break;
        case 7: r = story2_page(); keys_hint(); if (r < 0) pg = 0, g_at = 0; if (r > 0) config(true); if (r == 3) pg = 9, g_at = 0; else if (r > 0) coop_ask(true), g_want = r == 1 ? 2 : 1, g_want_save = r == 1 ? newest()->id : ""; break;
        case 10: r = match_page(false); if (r < 0) pg = 20; if (r > 0) match_ask(), g_want = 3; break;
        case 20: r = choose_page(); if (r < 0) pg = 0; if (r == 1) pg = 10; if (r == 2) pg = 21; break;
        case 21: r = net_page(); if (r < 0) pg = 20; if (r == 1) online_host(), pg = 22; if (r == 2) g_typed.clear(), g_wrong = 0, pg = 23; break;
        case 22: r = host_page(); if (r < 0) online_stop(), pg = 21; if (r == 1) g_want = 3, g_lobby = 1; if (r == 2) g_typed.clear(), g_wrong = 0, pg = 25; break;
        case 23: r = code_page(false); if (r < 0) pg = 21; if (r > 0 && online_join(g_typed)) pg = 24; break;
        case 24: r = join_page(); if (r < 0) online_stop(), pg = 23, g_typed.clear(); if (r > 0) g_want = 3, g_lobby = 1; break;
        case 25: r = code_page(false); if (r) pg = 22; if (r > 0) online_add(g_typed), g_added_at = plat_ms() | 1; break;
        case 8: r = cheats_page(true); if (r < 0) pg = 0; break;
        case 4: case 9: r = saves_page(&g_want_save); keys_hint(); if (r < 0) pg = pg == 9 ? 7 : 0, g_at = 0; if (r > 0) { if (pg == 9) coop_ask(true); g_want = 2; } break;
        case 5: r = sets_page(true); if (r < 0) pg = 0; break;
        case 6: r = keys_page(); if (r < 0) pg = 0; break; }
        if (g_want) { config(true); out = true; }
    });
}
// ---- over the game
static void story_page() {
    static int was, at; if (g_page != was) { if (!was) at = 0; was = g_page; keys(0); }
    int r = 0, pg = g_page; switch (pg) {
    case PG_STORY: { enum { N = 8 }; static const int w[N] = {W_P_RESUME, W_P_COOP, W_P_CHEATS, -1, W_H_SET, W_H_CTRL, W_P_STATS, W_P_MENU}, to[N] = {0, PG_COOP, PG_CHEATS, PG_MATCH, PG_SETS, PG_KEYS, PG_STATS, PG_SURE}; u32 n = keys(0); int k[N], N_ = 0; const bool mt = g_match; for (int i = 0; i < N; i++) { bool on = i == 3 ? mt || g_lobby : i == 1 || i == 6 ? !mt && !g_lobby : i == 2 ? !g_lobby && (!mt || g_rules.mode == MT_FREE) : true; if (on) k[N_++] = i; } at = std::min(at, N_ - 1); if (n & PAD_UP) at = (at + N_ - 1) % N_; if (n & PAD_DOWN) at = (at + 1) % N_; veil(0x90000000); gfx_shape(0, 0, 0, 470, 720, 0xc0000000); gfx_shape(0, 466, 0, 4, 720, 0xffb0285c); ui_text(220, tx(W_P_PAUSE), 60, 60, 1.35f, -1, 0xffffffff); for (int i = 0; i < N_; i++) row(240 + i * 2, 48, 180 + i * 56, 400, i == at, w[k[i]] < 0 ? std::string(kX[X_MENU][g_lang]) : tx(w[k[i]])); if (!g_lobby && !mt) { char b[64]; snprintf(b, sizeof b, "$%d      %.1f%%", g_stat.money, g_stat.prog); ui_text(222, b, 66, 126, .55f, -1, 0xffc8c8c8); } else if (mt) ui_text(222, mode_name(g_rules.mode), 66, 126, .55f, -1, 0xffffd24a); foot(tx(W_P_KEYS)); if (n & PAD_A) { g_page = to[k[at]]; if (g_page == PG_MATCH && g_lobby) { if (FILE *f = fopen((save_dir() + "next.txt").c_str(), "wb")) fclose(f); plat_restart(); } } if (n & (PAD_B | PAD_START | PAD_BACK)) g_page = 0; break; }
    case PG_MATCH: r = match_page(true); if (r > 0) match_ask(), g_page = 0; else if (r < 0 && !g_match) g_page = 0, r = 0; break;
    case PG_FRIEND: r = code_page(true); if (r > 0) online_add(g_typed), g_added_at = plat_ms() | 1; if (r) g_page = 0, r = 0; break;
    case PG_CHEATS: r = cheats_page(); break; case PG_STATS: r = stats_page(); break; case PG_KEYS: r = keys_page(); break; case PG_SETS: r = sets_page(false); break; case PG_SURE: r = sure_page(); break; case PG_COOP: r = coop_page(); if (r > 0) g_page = 0; break; }
    if (r < 0) g_page = PG_STORY; if (!g_page) was = 0;
}
void port_overlay() {      // on the graphics thread, the picture still open
    { static u32 t0; u32 w = g_word, t = plat_ms(); if (w && t - w < 8000) { if (!t0) t0 = t; u32 a = std::min(255u, (t - t0) * 255 / 300); veil(0xff000000); ui_text(296, tv(V_LOADING), 1166, 647, .62f, 1, a << 24 | 0xffffff); ring_draw(1189, 663, a << 24 | 0xffffff); } else t0 = 0; }
    if (g_saved_at) { u32 t = plat_ms() - g_saved_at; if (t > 3000) g_saved_at = 0; else { u32 a = t < 250 ? t * 180 / 250 : t > 2600 ? (3000 - t) * 180 / 400 : 180; ui_text(293, tx(W_A_SAVING), 1166, 649, .5f, 1, a << 24 | 0xffffff); ring_draw(1189, 663, a << 24 | 0xffffff); } }
    bar_draw(); link_draw(); match_draw(); if (g_page) story_page();
}
volatile bool g_loading; extern volatile bool g_mute;
void loading_show() { g_load_at = plat_ms(); while (g_loading) ov_frame(loading_draw); art_drop(); g_mute = false; }
bool gx_dumb();
void loading_tick() {      // on the main thread, now and then: a game that loads again gets the same picture
    if (g_loading || !loading_on()) return; g_load_at = plat_ms(); g_mute = true; for (u32 t = plat_ms(); !gx_dumb();) { if (!loading_on() || plat_ms() - t > 3000) { g_mute = false; return; } plat_sleep(4); }
    while (loading_on()) ov_frame(loading_draw); art_drop(); g_mute = false;
}
