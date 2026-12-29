// The PSP's own windows: saving, loading and messages. Drawn here, over the game's picture, for the Xbox controller.
#include "over.h"
#include <algorithm>
#include <dirent.h>
#include <math.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "port.h"
static const char *T(int i) { return tv(i); }
// ---- the files: one for each saved game, with what the list shows in front
struct Head { char magic[4]; u8 size[4]; char title[128], when[32]; }; static void put32(u8 *p, u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; } static u32 get32(const u8 *p) { return p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static std::string path(const std::string &n) { return n == "LOBBY" ? g_root + "game/lobby.sav" : save_dir() + n + ".sav"; }
static bool head(const std::string &n, Head *h) { FILE *f = fopen(path(n).c_str(), "rb"); if (!f) return false; bool ok = fread(h, 1, sizeof *h, f) == sizeof *h && !memcmp(h->magic, "VCSS", 4); fclose(f); h->title[127] = h->when[31] = 0; return ok; }
static u32 at(u32 g) { return g < 0x10000000 ? g | 0x40000000 : g; }      // the game also names the picture memory by its bare address
static bool put(const std::string &n, const u8 *b, u32 size, const std::string &title) {
    mkdir(save_dir().substr(0, save_dir().size() - 1).c_str(), 0777); Head h = {}; memcpy(h.magic, "VCSS", 4); put32(h.size, size); snprintf(h.title, sizeof h.title, "%s", title.c_str()); time_t t = time(nullptr); struct tm m = {}; localtime_r(&t, &m); strftime(h.when, sizeof h.when, "%d/%m/%Y %H:%M", &m);
    std::string p = path(n), q = p + "~"; FILE *f = fopen(q.c_str(), "wb"); if (!f) { LOG("cannot write %s", q.c_str()); return false; } bool ok = fwrite(&h, 1, sizeof h, f) == sizeof h && fwrite(b, 1, size, f) == size; if (fclose(f)) ok = false; if (!ok) { unlink(q.c_str()); return false; }
    unlink(p.c_str()); ok = !rename(q.c_str(), p.c_str()); LOG("saved %s, %u bytes: %s", n.c_str(), size, ok ? "ok" : "failed"); return ok;
}
static bool write_(const std::string &n, u32 g, u32 size, const std::string &title) { std::vector<u8> b(size); from_guest(b.data(), at(g), size); return put(n, b.data(), size, title); }
// on a thread of its own, so that the picture does not wait for the disk
struct Later { std::string n, t; std::vector<u8> b; }; static bool put(const std::string &n, const u8 *b, u32 size, const std::string &title); static void *later_(void *q) { Later *l = (Later *)q; plat_thread_started("disc", 0); put(l->n, l->b.data(), l->b.size(), l->t); delete l; return nullptr; }
void save_later(const std::string &n, u32 g, u32 size, const std::string &title) { Later *l = new Later{n, title, std::vector<u8>(size)}; from_guest(l->b.data(), at(g), size); for (char &ch : l->t) if (ch == '\n' || ch == '\r') ch = ' '; pthread_t h; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 128 << 10); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); if (pthread_create(&h, &a, later_, l)) later_(l); }
static int read_(const std::string &n, u32 g, u32 room, u32 *got) { Head h; FILE *f = fopen(path(n).c_str(), "rb"); if (!f) return 1; int r = 2; if (fread(&h, 1, sizeof h, f) == sizeof h && !memcmp(h.magic, "VCSS", 4)) { u32 s = get32(h.size); if (s <= room) { std::vector<u8> b(s); if (fread(b.data(), 1, s, f) == s) to_guest(at(g), b.data(), s), *got = s, r = 0; } } fclose(f); LOG("loaded %s: %s", n.c_str(), r ? "failed" : "ok"); return r; }
// ---- the window
struct Row { std::string name, a, b; bool used; };
enum { LIST = 1, ASK, SAY }; static struct Win { int what, kind, sel, top, yes, wait; std::vector<Row> rows; std::string text; bool ask, no, done; float in; } W; static pthread_mutex_t M = PTHREAD_MUTEX_INITIALIZER;
static u32 blend(u32 c, float a) { return (c & 0xffffff) | (u32)((c >> 24) * a) << 24; }
static void lines(const std::string &s, float y, float px, float a) { size_t i = 0; while (i <= s.size()) { size_t e = s.find('\n', i); if (e == std::string::npos) e = s.size(); ov_text(640, y, px, blend(0xfff0e8f4, a), s.substr(i, e - i), 1); y += px * 1.15f; i = e + 1; } }
static void foot(float x, float y, int b, const char *s, float a) { ov_button(b, x, y, 34); ov_text(x + 44, y - 3, 34, blend(0xffd8c8e0, a), s); }
static void draw() {
    Lock l(M); if (!W.what) return; W.in = std::min(1.f, W.in + .12f); float a = W.in; const u32 pink = 0xffed82b4, cyan = 0xff28d2d6, white = 0xffffffff;
    ov_rect(0, 0, 1280, 720, blend(0xf4180322, a), blend(0xf40a0110, a)); ov_rect(0, 612, 1280, 108, blend(0xff060108, a));
    if (W.kind <= 2) ov_text(88, 40, 76, blend(pink, a), T(W.kind), 0, .12f);
    if (W.what == LIST) for (int i = 0; i < 6 && W.top + i < (int)W.rows.size(); i++) {
        int k = W.top + i; const Row &r = W.rows[k]; float y = 146 + i * 76.f; bool s = k == W.sel; ov_rect(80, y, 1120, 68, blend(s ? 0xd0a03070 : 0x60402050, a), blend(s ? 0xd0702050 : 0x60301840, a)); if (s) ov_rect(80, y, 6, 68, blend(white, a));
        ov_text(108, y + 11, 44, blend(s ? white : cyan, a), r.a); ov_text(1176, y + 14, 36, blend(s ? white : 0xffb8a8c0, a), r.b, 2); }
    else { lines(W.text, 230, 44, a); if (W.what == ASK) for (int i = 0; i < 2; i++) { bool s = W.yes == !i; float x = 440 + i * 210.f; ov_rect(x, 420, 190, 64, blend(s ? 0xd0a03070 : 0x60402050, a)); ov_text(x + 95, 428, 44, blend(s ? white : cyan, a), T(8 + i), 1); } }
    if (W.what == LIST && W.rows.size() > 6) { float h = 448.f / W.rows.size(); ov_rect(1212, 146, 6, 448, blend(0x60ffffff, a)); ov_rect(1212, 146 + W.top * h, 6, 6 * h, blend(pink, a)); }
    if (W.what == SAY) foot(560, 640, BT_A, T(14), a); else { foot(860, 640, BT_A, T(4), a); foot(1050, 640, BT_B, T(5), a); }
}
static u32 g_was, g_rep; static u32 pressed() {      // with the stick as well, and again while held
    extern Pad g_raw; Pad p = {}; plat_pad(&p); u32 b = p.buttons | (p.ly > .6f ? PAD_UP : p.ly < -.6f ? PAD_DOWN : 0) | (p.lx > .6f ? PAD_RIGHT : p.lx < -.6f ? PAD_LEFT : 0), n = b & ~g_was; if (b != g_was) g_rep = 0; else if (b & (PAD_UP | PAD_DOWN) && ++g_rep > 24 && g_rep % 6 == 0) n |= b & (PAD_UP | PAD_DOWN); g_was = b; return n;
}
static void open_(int what, int kind) { Lock l(M); W.what = what; W.kind = kind; W.in = 0; W.done = false; g_was = ~0u; g_overlay = draw; } static void shut() { Lock l(M); W.what = 0; g_overlay = port_overlay; }
// ---- saving
static int g_save, g_msg; static u32 P, Q, g_result; static int g_step; static std::string g_name;
static int kind() { u32 m = L32(P + 0x30); return m == 1 || m == 3 || m == 5 ? 1 : m == 6 || m == 7 || m == 9 || m == 10 ? 2 : 0; }
static void end_(u32 r) { S32(P + 0x1c, r); g_result = r; g_save = 3; shut(); LOG("saving window ends: %08x %s", r, g_name.c_str()); }
static void say(int t, u32 r) { { Lock l(M); W.text = T(t); W.what = SAY; W.in = 1; W.wait = 0; } g_step = 3; g_result = r; }
static bool one(u32 r) { u32 room = L32(P + 0x78), size = L32(P + 0x7c); int k = kind(); (void)r;
    if (k == 1) { std::string t = gstr(P + 0x180); for (char &ch : t) if (ch == '\n' || ch == '\r') ch = ' '; if (t.empty()) t = gstr(P + 0x80); return write_(g_name, L32(P + 0x74), size && size <= room ? size : room, t); }
    if (k == 2) return !unlink(path(g_name).c_str());
    u32 got = 0; int e = read_(g_name, L32(P + 0x74), room, &got); if (e) return false; S32(P + 0x7c, got); Head h; if (head(g_name, &h)) to_guest(P + 0x180, h.title, 128); return true; }
static void act() { bool ok = one(0); if (!ok) { say(kind() == 1 ? 12 : 13, kind() == 1 ? 0x80110385 : 0x80110306); return; } u32 s = g_name.size(); to_guest(P + 0x4c, g_name.c_str(), s + 1); if (kind() == 1) say(11, 0); else if (kind() == 2) say(16, 0); else end_(0); }
static void begin_() {
    u32 m = L32(P + 0x30); g_name = gstr(P + 0x4c); std::string list; Lock *no = nullptr; (void)no; LOG("saving window: mode %u, %s, %u bytes", m, g_name.c_str(), L32(P + 0x78));
    if (m == 8) { u32 f = L32(P + 0x5d0), d = L32(P + 0x5d4), u = L32(P + 0x5d8), need = (L32(P + 0x78) + 0x7fff) / 0x8000 * 32 + 64; auto text = [](u32 g, const char *s) { to_guest(g, s, strlen(s) + 1); }; char b[16];
        if (f) S32(f, 0x8000), S32(f + 4, 0x4000), S32(f + 8, 512 << 10), text(f + 12, "512 MB"); Head h; bool have = head(g_name, &h); if (d && have) { S32(d + 36, need / 32); S32(d + 40, need); snprintf(b, 8, "%u KB", need); text(d + 44, b); S32(d + 52, need); text(d + 56, b); } if (u) { snprintf(b, 8, "%u KB", need); S32(u, need / 32); S32(u + 4, need); text(u + 8, b); S32(u + 16, need); text(u + 20, b); } end_(d && !have ? 0x801103C7 : 0); return; }
    if (m > 10) { end_(0x80110301); return; }
    extern std::string g_pick; if (!g_pick.empty()) { g_name = g_pick; g_pick.clear(); if (kind() == 0) { bool ok = one(0); if (ok) to_guest(P + 0x4c, g_name.c_str(), g_name.size() + 1); end_(ok ? 0 : 0x80110306); return; } }
    if (m == 4 || m == 5 || m == 6) {
        { Lock l(M); W.rows.clear(); W.sel = W.top = 0; std::string last; u32 g = L32(P + 0x60); for (int i = 0; i < 64 && g && L8(g + i * 20); i++) { std::string n = gstr(g + i * 20); Head h; bool have = head(n, &h); if (!have && kind() != 1) continue; char b[40]; snprintf(b, sizeof b, "%s %d", T(15), i + 1); Row r = {n, std::string(b) + "   " + (have ? h.title : T(3)), have ? h.when : "", have}; W.rows.push_back(r); if (have) { std::string w = h.when; std::string key = w.size() > 15 ? w.substr(6, 4) + w.substr(3, 2) + w.substr(0, 2) + w.substr(11) : w; if (key >= last) last = key, W.sel = (int)W.rows.size() - 1; } } W.top = std::max(0, W.sel - 5); }
        g_step = 1; if (W.rows.empty()) { open_(SAY, kind()); say(10, kind() == 2 ? 0x80110347 : 0x80110307); return; } open_(LIST, kind()); return; }
    if (g_name.empty()) { end_(kind() == 1 ? 0x80110388 : 0x80110308); return; }
    if (kind() != 1 && access(path(g_name).c_str(), 0)) { end_(kind() == 2 ? 0x80110347 : 0x80110307); return; }
    end_(one(0) ? 0 : kind() == 1 ? 0x80110385 : 0x80110306);
}
static void step() {
    u32 b = pressed();
    if (g_step == 1) { int n = W.rows.size(); bool back = false, ok = false; { Lock l(M); if (b & PAD_UP) W.sel = (W.sel + n - 1) % n; if (b & PAD_DOWN) W.sel = (W.sel + 1) % n; W.top = std::max(std::min(W.top, W.sel), W.sel - 5); if (b & PAD_B) back = true; else if (b & (PAD_A | PAD_START)) { ok = true; g_name = W.rows[W.sel].name; if (kind() && W.rows[W.sel].used) { W.text = T(kind() == 1 ? 6 : 7); W.what = ASK; W.yes = kind() == 1; W.in = 1; ok = false; g_step = 2; } } } if (back) { end_(1); return; } if (ok) act(); }
    else if (g_step == 2) { bool go = false; { Lock l(M); if (b & (PAD_LEFT | PAD_RIGHT)) W.yes = !W.yes; if (b & PAD_B || (b & PAD_A && !W.yes)) W.what = LIST, g_step = 1; else if (b & PAD_A) go = true; } if (go) act(); }
    else if (g_step == 3) { W.wait++; if (b & (PAD_A | PAD_B | PAD_START) || (!g_result && W.wait > 90)) end_(g_result); }
}
HLE(sceUtilitySavedataInitStart) { P = a0; g_save = 1; return 0; }
HLE(sceUtilitySavedataGetStatus) { int s = g_save; if (g_save == 1) g_save = 2, begin_(); else if (g_save == 4) g_save = 0; return s; } HLE(sceUtilitySavedataUpdate) { if (g_save == 2) step(); return 0; } HLE(sceUtilitySavedataShutdownStart) { S32(P + 0x1c, g_result); g_save = 4; return 0; }
// ---- messages
HLE(sceUtilityMsgDialogInitStart) { Q = a0; g_msg = 1; std::string t = gstr(a0 + 0x3c); LOG("message: %s", t.c_str()); { Lock l(M); W.text.clear(); u32 n = 0; for (char ch : t) { if (ch == ' ' && n > 48) W.text += '\n', n = 0; else W.text += ch, n = ch == '\n' ? 0 : n + 1; } W.ask = L32(a0 + 0x23c) & 0x10; W.yes = !(L32(a0 + 0x23c) & 0x100); } open_(W.ask ? ASK : SAY, 9); return 0; }
HLE(sceUtilityMsgDialogGetStatus) { int s = g_msg; if (g_msg == 1) g_msg = 2; else if (g_msg == 4) g_msg = 0; return s; }
HLE(sceUtilityMsgDialogUpdate) { if (g_msg == 2) { u32 b = pressed(); int r = 0; if (W.ask) { if (b & (PAD_LEFT | PAD_RIGHT)) W.yes = !W.yes; if (b & PAD_B) r = 3; else if (b & PAD_A) r = W.yes ? 1 : 2; } else if (b & (PAD_A | PAD_B)) r = 1; if (r) { S32(Q + 0x240, r); S32(Q + 0x1c, 0); g_msg = 3; shut(); } } return 0; } HLE(sceUtilityMsgDialogShutdownStart) { g_msg = 4; return 0; }
HLE(sceUtilityMsgDialogAbort) { g_msg = 3; shut(); return 0; }
