// The way to where the player is going, along the streets, on the radar and on the large map. The game's own net of roads (the one its drivers follow) is searched beside the game,
// for each of the two players; the line begins where he is and takes the colour of what it leads to.
#include "port.h"
#include "../gen/protos.h"
#include "route.h"
#include <math.h>
#include <algorithm>
#include <queue>
enum { GP = 0x48bb1d60, PATHS = GP - 16928, RADAR = GP + 5852 };
bool g_route = true; Aim g_aim[2];
#ifdef TWIN
void route_frame(Ctx *, u32) {}
extern "C" void f_48810a58(Ctx *c, u32 sp, u32 r4, u32 r7, u32 r8, u32 r9, u32 r10, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) { o_48810a58(c, sp, r4, r7, r8, r9, r10, r11, f12, f13, f14, f15, f16, f17, f18, f19); }
#else
extern int g_turn; extern volatile int g_coop, g_match, g_view; extern bool g_playing; u32 coop_ped(int k);
struct P2 { float x, y; };
#include "streets.h"
struct Goal { bool on = false; float x = 0, y = 0, z = 0; u32 col = 0; int kind = 0; };
static pthread_mutex_t M = PTHREAD_MUTEX_INITIALIZER;
static struct Net { std::vector<float> x, y, z; std::vector<int> first; std::vector<u16> to; std::vector<u8> car; std::vector<int> part; int most = -1; u32 of = 0; } N_;
static struct Way { Goal want, had; float me[3] = {}; bool ask = false; std::vector<P2> p; u32 at = 0; } g_way[2];
static u32 ms() { return (u32)(now_us() / 1000); }
static void net_read() {      // the roads, once for each time the game has laid them out
    u32 P = L32(PATHS), n = P ? L32(P + 12) : 0, a = P ? L32(P) : 0, l = P ? L32(P + 30040) : 0; if (!a || !l || n < 100 || n > 20000 || (N_.of == a && N_.x.size() == n)) return; Net q; q.of = a; q.car.assign(n, 0); for (u32 i = 0; i < 2500; i++) { u32 e = P + i * 12, l_ = L32(e + 40), m = L8(e + 48); for (u32 j = 0; l_ && j < m; j++) { u32 t = L16(l_ + j * 2); if (t < n && !(L16(a + t * 10 + 8) & 0x100)) q.car[t] = 1; } } q.x.resize(n); q.y.resize(n); q.z.resize(n); q.first.resize(n + 1);
    for (u32 i = 0; i < n; i++) { u32 e = a + i * 10; q.x[i] = (s16)L16(e) / 8.f; q.y[i] = (s16)L16(e + 2) / 8.f; q.z[i] = (s8)L8(e + 4); q.first[i] = q.to.size(); u32 k = L16(e + 8) & 15, b = L16(e + 6); for (u32 j = 0; j < k; j++) { u32 t = L16(l + (b + j) * 2) & 0x3fff; if (t < n) q.to.push_back(t); } } q.first[n] = q.to.size(); { std::vector<std::vector<u16>> v(n); for (u32 i = 0; i < n; i++) for (int k = q.first[i]; k < q.first[i + 1]; k++) { u16 t = q.to[k]; auto in = [&](std::vector<u16> &w, u16 x) { if (std::find(w.begin(), w.end(), x) == w.end()) w.push_back(x); }; in(v[i], t); in(v[t], i); } q.to.clear(); for (u32 i = 0; i < n; i++) q.first[i] = q.to.size(), q.to.insert(q.to.end(), v[i].begin(), v[i].end()); q.first[n] = q.to.size(); }
    { q.part.assign(n, -1); int parts = 0, big = 0; for (u32 i = 0; i < n; i++) { if (!q.car[i] || q.part[i] >= 0) continue; std::vector<int> st{(int)i}; q.part[i] = parts; int c = 0; while (!st.empty()) { int a_ = st.back(); st.pop_back(); c++; for (int k = q.first[a_]; k < q.first[a_ + 1]; k++) { int t = q.to[k]; if (q.car[t] && q.part[t] < 0) q.part[t] = parts, st.push_back(t); } } if (c > big) big = c, q.most = parts; parts++; } }      // the paths of a golf course and the like hang together with nothing else
    { Lock k(M); N_ = std::move(q); } 
#ifndef __XSDK__
    if (const char *f_ = getenv("NETOUT")) { FILE *f = fopen(f_, "wb"); for (u32 i = 0; i < n; i++) { fprintf(f, "%d %.1f %.1f %.0f %x %x", N_.car[i], N_.x[i], N_.y[i], N_.z[i], L16(a + i * 10 + 8), L8(a + i * 10 + 5)); for (int k = N_.first[i]; k < N_.first[i + 1]; k++) fprintf(f, " %d", N_.to[k]); fputc(10, f); } fclose(f); }
#endif
    LOG("%u places on the roads, %u ways between them", n, (u32)N_.to.size());
}
static float len(float x, float y) { return sqrtf(x * x + y * y); }
struct Spot { int i, j; float t, d, l; P2 p; };      // a place on the way between two points of the net, t of the way along
static std::vector<Spot> by_(const Net &n, float x, float y, float z, float more, int only) {      // the streets beside a place, the nearest and those hardly farther
    std::vector<Spot> r; float best = only < 0 ? 160 : 400; for (int i = 0; i < (int)n.x.size(); i++) { if (!n.car[i] || (only >= 0 && n.part[i] != only) || fabsf(n.x[i] - x) > 520 || fabsf(n.y[i] - y) > 520) continue; for (int k = n.first[i]; k < n.first[i + 1]; k++) { int j = n.to[k]; if (!n.car[j]) continue; float dx = n.x[j] - n.x[i], dy = n.y[j] - n.y[i], l = len(dx, dy); if (l < .1f) continue; float t = std::max(0.f, std::min(1.f, ((x - n.x[i]) * dx + (y - n.y[i]) * dy) / (l * l))), px = n.x[i] + dx * t, py = n.y[i] + dy * t, d = len(px - x, py - y) + 2.5f * std::max(0.f, fabsf(n.z[i] + (n.z[j] - n.z[i]) * t - z) - 4); if (d < best + more) { r.push_back({i, j, t, d, l, {px, py}}); best = std::min(best, d); } } }
    r.erase(std::remove_if(r.begin(), r.end(), [&](const Spot &q) { return q.d > best + more; }), r.end()); return r;
}
// The shortest way there. It may begin at any point of a street and end at any, whatever way the traffic runs: no going back to a corner first, no turning round at the end.
static std::vector<P2> search(const Net &n, const float *a, const Goal &g, int only = -1) {
    std::vector<P2> r; auto S = by_(n, a[0], a[1], a[2], 10, only), E = by_(n, g.x, g.y, g.z, 14, only); if (S.empty() || E.empty()) return only < 0 ? search(n, a, g, n.most) : r; size_t m = n.x.size(); std::vector<float> d(m, 1e9f); std::vector<int> by(m, -1); std::vector<bool> done(m); typedef std::pair<float, int> Q; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q; float best = 1e9f; int from = -1, to = -1, last = -1; enum { OFF = 2 };      // a metre off the street counts as two upon it
    for (size_t i = 0; i < S.size(); i++) for (size_t k = 0; k < E.size(); k++) { const Spot &u = S[i], &v = E[k]; bool same = u.i == v.i && u.j == v.j, turned = u.i == v.j && u.j == v.i; if (!same && !turned) continue; float w = (u.d + v.d) * OFF + len(u.p.x - v.p.x, u.p.y - v.p.y); if (w < best) best = w, from = i, to = k; }
    auto h = [&](int i) { return std::max(0.f, len(n.x[i] - g.x, n.y[i] - g.y) - 175); }; std::vector<int> start(m, -1); auto put = [&](int i, float w, int s) { if (w < d[i]) d[i] = w, start[i] = s, by[i] = -1, q.push({w + h(i), i}); }; for (size_t i = 0; i < S.size(); i++) put(S[i].i, S[i].d * OFF + S[i].l * S[i].t, i), put(S[i].j, S[i].d * OFF + S[i].l * (1 - S[i].t), i);
    std::vector<std::vector<std::pair<int, float>>> ends; std::vector<int> endof(m, -1); auto fin = [&](int i, float w, int k) { if (endof[i] < 0) endof[i] = ends.size(), ends.emplace_back(); ends[endof[i]].push_back({k, w}); }; for (size_t k = 0; k < E.size(); k++) fin(E[k].i, E[k].d * OFF + E[k].l * E[k].t, k), fin(E[k].j, E[k].d * OFF + E[k].l * (1 - E[k].t), k);
    while (!q.empty()) { auto [f, i] = q.top(); q.pop(); if (f >= best) break; if (done[i]) continue; done[i] = true; if (endof[i] >= 0) for (auto &e : ends[endof[i]]) if (d[i] + e.second < best) best = d[i] + e.second, last = i, to = e.first; for (int k = n.first[i]; k < n.first[i + 1]; k++) { int j = n.to[k]; if (!n.car[j]) continue; float w = d[i] + len(n.x[i] - n.x[j], n.y[i] - n.y[j]); if (w < d[j]) d[j] = w, by[j] = i, start[j] = start[i], q.push({w + h(j), j}); } }
    if (best >= 1e9f) return only < 0 ? search(n, a, g, n.most) : r; if (last >= 0) { from = start[last]; for (int i = last; i >= 0; i = by[i]) r.push_back({n.x[i], n.y[i]}); std::reverse(r.begin(), r.end()); } r.insert(r.begin(), S[from].p); r.push_back(E[to].p); return r;
}
static void *seeker(void *) {
    plat_thread_started("pictures", 0); streets_read((g_root + "game/streets.bin").c_str()); LOG("streets: %u", (u32)g_st.size()); for (;;) { bool did = false; for (int k = 0; k < 2; k++) { Goal g; float a[3]; static Net n; { Lock l(M); Way &w = g_way[k]; if (!w.ask) continue; w.ask = false; g = w.want; memcpy(a, w.me, 12); if (n.of != N_.of || n.x.size() != N_.x.size()) n = N_; } did = true; auto p = n.x.empty() ? std::vector<P2>() : search(n, a, g); if (!p.empty()) p = inroad(p, {a[0], a[1]}, {g.x, g.y}, len(a[0] - g.x, a[1] - g.y) < 160 && fabsf(a[2] - g.z) < 7); Lock l(M); Way &w = g_way[k]; w.p.swap(p); w.had = g; w.at = ms(); } if (!did) plat_sleep(15); } return nullptr;
}
// ---- where he is going: the mark he has put on the map before all, then what the story wants of him
static u32 colour(Ctx *c, u32 sp, u32 k, bool bright) { return 0xff000000 | ask_(f_4880f3b4, c, sp, k, (u32)bright) >> 8; }
static bool thing(Ctx *c, u32 sp, u32 type, u32 h, float *v) { u32 e = type == 1 ? ask_(f_48b65cc4, c, sp, L32(GP - 15972), h) : type == 2 ? ask_(f_48b65c68, c, sp, L32(GP - 15976), h) : ask_(f_48b65d28, c, sp, L32(GP - 15960), h); if (!e) return false; u32 car = type == 2 ? L32(e + 1152) : 0; if (car) e = car; for (int i = 0; i < 3; i++) v[i] = LF(e + 48 + i * 4); return true; }
static bool g_arrive;      // set while the map is open: a mark just put down stays
static Goal goal(Ctx *c, u32 sp, const float *me) {
    Goal best; float bd = 1e9f; u32 R = L32(RADAR); if (!R) return best; for (int i = 0; i < 75; i++) { u32 b = R + i * 48; u32 f = L8(b + 656), type = L32(b + 628), spr = L8(b + 665); if (!(f & 4) || !type) continue; Goal g; g.on = true; float v[3]; if (type <= 3) { if (!thing(c, sp - 256, type, L32(b + 632), v)) continue; } else for (int j = 0; j < 3; j++) v[j] = LF(b + 640 + j * 4); g.x = v[0]; g.y = v[1]; g.z = v[2]; g.col = colour(c, sp - 1024, L32(b + 624), f & 2); g.kind = spr == MARK ? 1 : type <= 3 ? 3 : 2;
        if (spr && spr != MARK) continue; if (!(f >> 5 & 2) && spr != MARK) continue; float d = spr == MARK ? -1 : len(v[0] - me[0], v[1] - me[1]); if (spr == MARK && g_playing && !g_arrive && len(v[0] - me[0], v[1] - me[1]) < 18) { ask_(f_4880dc1c, c, sp - 1024, R, (u32)L16(b + 666) << 16 | i); continue; } if (spr == MARK) g.col = 0xffe82828; if (d < bd) bd = d, best = g; }
    return best;
}
static void on_(Ctx *c, u32 sp);
void route_frame(Ctx *c, u32 sp) { if (g_playing) on_(c, sp); }      // on the game's thread, each time it looks at the pad
static void on_(Ctx *c, u32 sp) {
    static bool begun; if (!g_route || !L32(RADAR)) return; if (!begun) { begun = true; pthread_t t; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 256 << 10); pthread_create(&t, &a, seeker, nullptr); } static u32 last; u32 t = ms(); if (t - last < 250) return; last = t; net_read();
    for (int k = 0; k < (g_coop == 2 ? 2 : 1); k++) { u32 p = coop_ped(k); if (!p) continue; u32 v = L32(p + 1152), e = v ? v : p; float me[3] = {LF(e + 48), LF(e + 52), LF(e + 56)}; Goal g = L32(GP - 1044) ? Goal()  : g_match == 2 && plat_ms() - g_aim[k].at < 600 && g_aim[k].at ? Goal{true, g_aim[k].x, g_aim[k].y, g_aim[k].z, g_aim[k].col, g_aim[k].kind} : goal(c, sp, me); if (g.on && len(g.x - me[0], g.y - me[1]) < 12) g.on = false;
        Lock l(M); Way &w = g_way[k]; w.want = g; memcpy(w.me, me, 12); if (!g.on) { w.p.clear(); continue; } bool far_ = true; for (auto &q : w.p) if (len(q.x - me[0], q.y - me[1]) < 45) { far_ = false; break; } if (w.p.empty() || len(g.x - w.had.x, g.y - w.had.y) > 12 || g.col != w.had.col || (far_ && t - w.at > 700) || t - w.at > 2500) w.ask = true; }
#ifndef __XSDK__
    if (getenv("FAKE")) { static bool did; u32 P = L32(GP - 15972); if (!did && now_us() / 1000000 > 24) { did = true; int k = atoi(getenv("FAKE")); u32 v[4]; u32 at = sp - 128; SF(at, -479); SF(at + 4, -275); SF(at + 8, 10); u32 h = k == 4 ? ask_(f_4880e03c, c, sp - 1024, L32(RADAR), 4u, at, 5u, 3u) : 0; LOG("way: fake %x", h); for (u32 i = 0, m = L32(P + 8), left = 1; k == 1 && i < m && left; i++) { u32 f = L8(L32(P + 4) + i); if (!(f & 0x80)) h = ask_(f_4880df30, c, sp - 1024, L32(RADAR), 1u, i << 8 | f, 4u, 3u), left = 0, LOG("way: fake car %d", i); } (void)v; } }
    if (getenv("BLIPS")) { static int n; if (++n % 8 == 0) { u32 R = L32(RADAR); for (int i = 0; i < 75; i++) { u32 b = R + i * 48; if (L8(b + 656) & 4) LOG("blip %d: type %d colour %x sprite %d flags %x at %.0f %.0f", i, L32(b + 628), L32(b + 624), L8(b + 665), L8(b + 656), LF(b + 640), LF(b + 644)); } LOG("way: %d places, goal %d %.0f %.0f", (int)g_way[0].p.size(), g_way[0].want.on, g_way[0].want.x, g_way[0].want.y); } }
#endif
}
// ---- as it is drawn: between the map and the signs upon it, in the game's own list for the chip. The points are put where the game itself would put a sign
static std::vector<P2> ahead(const Way &w, float x, float y) {      // what lies behind him is done with
    std::vector<P2> r; if (w.p.empty()) return r; size_t b = 0; float bd = 1e9f; P2 at = {x, y}; for (size_t i = 0; i + 1 < w.p.size(); i++) { float ax = w.p[i].x, ay = w.p[i].y, dx = w.p[i + 1].x - ax, dy = w.p[i + 1].y - ay, l = dx * dx + dy * dy, t = l > 0 ? std::max(0.f, std::min(1.f, ((x - ax) * dx + (y - ay) * dy) / l)) : 0, qx = ax + dx * t, qy = ay + dy * t, d = len(qx - x, qy - y); if (d < bd) bd = d, b = i + 1, at = {qx, qy}; }
    if (bd > 3) r.push_back({x, y}); r.push_back(at); for (size_t i = b; i < w.p.size(); i++) r.push_back(w.p[i]); if (w.want.on) r.push_back({w.want.x, w.want.y}); return r;
}
static std::vector<P2> thin(const std::vector<P2> &p, float e) {      // without the points that lie on the line between their neighbours
    std::vector<P2> r; for (size_t i = 0; i < p.size(); i++) { if (!r.empty() && i + 1 < p.size()) { P2 a = r.back(), b = p[i + 1], q = p[i]; if (len(q.x - a.x, q.y - a.y) < e) continue; float dx = b.x - a.x, dy = b.y - a.y, l = len(dx, dy); if (l > 0 && fabsf((q.x - a.x) * dy - (q.y - a.y) * dx) / l < e * .3f && (q.x - a.x) * dx + (q.y - a.y) * dy > 0) continue; } r.push_back(p[i]); } return r;
}
static std::vector<P2> soft(const std::vector<P2> &p, float e) {      // corners cut a little
    std::vector<P2> r; for (size_t i = 0; i < p.size(); i++) { if (!i || i + 1 == p.size()) { r.push_back(p[i]); continue; } for (int k = 0; k < 2; k++) { P2 o = p[k ? i + 1 : i - 1]; float dx = o.x - p[i].x, dy = o.y - p[i].y, l = len(dx, dy), t = l > 0 ? std::min(.4f, e / l) : 0; r.push_back({p[i].x + dx * t, p[i].y + dy * t}); } } return r;
}
enum { INK = PORT_RAM + 0x100000, SHEET = 0x10000, LISTS = 0x48bc0000 + 29552 };      // the game's list for the chip is written at L32(LISTS)
static u32 g_ink, g_inkend; static void ink() { static int k; k = (k + 1) & 3; g_ink = INK + k * SHEET; g_inkend = g_ink + SHEET; }
static void cmd(u32 v) { u32 a = L32(LISTS); S32(a, v); S32(LISTS, a + 4); }
static void band(const std::vector<P2> &p, float a, float b, u32 ca, u32 cb) {      // a strip beside the line, from a to b
    size_t n = p.size(); if (n < 2 || g_ink + n * 32 > g_inkend) return; u32 at = g_ink; for (size_t i = 0; i < n; i++) { P2 q = p[i], u = p[i ? i - 1 : 0], v = p[i + 1 < n ? i + 1 : i]; float ax = q.x - u.x, ay = q.y - u.y, bx = v.x - q.x, by = v.y - q.y, l = len(ax, ay), m = len(bx, by); if (l > 0) ax /= l, ay /= l; if (m > 0) bx /= m, by /= m; if (!i) ax = bx, ay = by; if (i + 1 == n) bx = ax, by = ay; float nx = -(ay + by), ny = ax + bx, k = len(nx, ny); if (k > 0) nx /= k, ny /= k; float w = std::max(.5f, nx * -ay + ny * ax); nx /= w; ny /= w;
        for (int j = 0; j < 2; j++) { float d = j ? b : a; S32(g_ink, j ? cb : ca); SF(g_ink + 4, q.x + nx * d); SF(g_ink + 8, q.y + ny * d); SF(g_ink + 12, 0); g_ink += 16; } }
    cmd(0x12800000 | 7 << 2 | 3 << 7); cmd(0x10000000 | (at >> 8 & 0xf0000)); cmd(0x01000000 | (at & 0xffffff)); cmd(0x04000000 | 4 << 16 | (u32)(n * 2));
}
static u32 ink_of(u32 c, u32 a) { return a << 24 | (c & 255) << 16 | (c & 0xff00) | (c >> 16 & 255); }
static void stroke(const std::vector<P2> &p, float w, u32 col) { const float o = .55f, f = .45f; u32 d = 0x10040a, k = ink_of(d, 235), k0 = ink_of(d, 0), c = ink_of(col, 255); band(p, -w - o - f, -w - o, k0, k); band(p, -w - o, w + o, k, k); band(p, w + o, w + o + f, k, k0); band(p, -w - f / 2, -w + f / 2, ink_of(col, 0), c); band(p, -w + f / 2, w - f / 2, c, c); band(p, w - f / 2, w + f / 2, c, ink_of(col, 0)); }
static bool g_say; static void line(std::vector<P2> p, float w, const Goal &g, bool round) { if (g_say) { std::string t; char z[40]; for (size_t i = 0; i < p.size() && i < 9; i++) snprintf(z, 40, " %.1f,%.1f", p[i].x, p[i].y), t += z; LOG("way: run %s", t.c_str()); }      // in units of the game's screen; round: within the circle of the radar, which the caller has made one of 1
    if (g.kind != 3) { stroke(p, w, g.col); return; } float at = -fmodf(ms() * .006f, 7), on = 4.2f, all = 7; std::vector<P2> r; at = -at; float left = at < on ? on - at : 0, gap = at < on ? 0 : all - at; if (left > 0 && !p.empty()) r.push_back(p[0]);      // after someone who moves: strokes that run towards him
    for (size_t i = 0; i + 1 < p.size(); i++) { P2 a = p[i], b = p[i + 1]; float l = len(b.x - a.x, b.y - a.y), t = 0; while (t < l) { if (left > 0) { float s = std::min(left, l - t); t += s; left -= s; r.push_back({a.x + (b.x - a.x) * t / l, a.y + (b.y - a.y) * t / l}); if (left <= 1e-4f) { stroke(r, w, g.col); r.clear(); left = 0; gap = all - on; } } else { float s = std::min(gap, l - t); t += s; gap -= s; if (gap <= 1e-4f) { gap = 0; left = on; r.push_back({a.x + (b.x - a.x) * t / l, a.y + (b.y - a.y) * t / l}); } } } } if (r.size() > 1) stroke(r, w, g.col);
}
extern "C" void f_48810a58(Ctx *c, u32 sp, u32 r4, u32 r7, u32 r8, u32 r9, u32 r10, u32 r11, float f12, float f13, float f14, float f15, float f16, float f17, float f18, float f19) {
    bool map = L8(r4 + 6851); if (map) g_arrive = true, on_(c, sp - 4096), g_arrive = false; int k = map ? 0 : g_turn; Goal g; std::vector<P2> p; if (g_route) { Lock l(M); g = g_way[k].want; if (g.on) p = map ? ahead(g_way[0], g_way[0].me[0], g_way[0].me[1]) : ahead(g_way[k], g_way[k].me[0], g_way[k].me[1]); }
    g_say = false; if (p.size() > 1) { ink(); u32 a = sp - 96, b = sp - 80, s = sp - 64, low = sp - 1024; float wide = L32(GP - 8744) / 480.f, tall = L32(GP - 8740) / 272.f; auto spot = [&](float x, float y) { SF(b, x); SF(b + 4, y); ask_(f_4880eb64, c, low, r4, s, b); return P2{LF(s) * wide, LF(s + 4) * tall}; };
        P2 o = spot(0, 0), ex = spot(1, 0), ey = spot(0, 1); auto put = [&](P2 q) { return P2{o.x + (ex.x - o.x) * q.x + (ey.x - o.x) * q.y, o.y + (ex.y - o.y) * q.x + (ey.y - o.y) * q.y}; }; std::vector<P2> u; for (auto &q : p) { SF(a, q.x); SF(a + 4, q.y); f_4880edb0(c, low, r4, b, a, 1.f); u.push_back({LF(b), LF(b + 4)}); }
#ifndef __XSDK__
        if (getenv("BLIPS")) { static int n; if (++n % 60 == 0) { g_say = true; std::string t; char z[40]; for (size_t i = 0; i < u.size() && i < 7; i++) snprintf(z, 40, " %.2f,%.2f", u[i].x, u[i].y), t += z; LOG("way: drawn %d, o %.1f %.1f x %.1f y %.1f at %.0f %.0f:%s", (int)map, o.x, o.y, ex.x, ey.y, p[0].x, p[0].y, t.c_str()); } }
#endif
        static const u8 kState[6][2] = {{6, 0}, {4, 0}, {10, 1}, {8, 5}, {9, 6}, {11, 0}}; for (auto &q : kState) ask_(f_48861668, c, low, (u32)q[0], (u32)q[1]);
        if (map) { std::vector<P2> r; for (auto &q : u) r.push_back(put(q)); line(soft(thin(r, 1.2f), 1.5f), 1.7f, g, false); }
        else { u = soft(thin(u, .03f), .05f); std::vector<P2> r; const float R = .96f; auto end = [&] { if (r.size() > 1) line(r, 1.9f, g, true); r.clear(); };      // only what lies within the circle
            for (size_t i = 0; i + 1 < u.size(); i++) { P2 q = u[i], e = u[i + 1]; float dx = e.x - q.x, dy = e.y - q.y, A = dx * dx + dy * dy, B = q.x * dx + q.y * dy, C = q.x * q.x + q.y * q.y - R * R, D = B * B - A * C; if (A < 1e-9f) continue; if (D <= 0) { end(); continue; } D = sqrtf(D); float t0 = std::max(0.f, (-B - D) / A), t1 = std::min(1.f, (-B + D) / A); if (t0 >= t1) { end(); continue; } if (t0 > 0) end(); if (r.empty()) r.push_back(put({q.x + dx * t0, q.y + dy * t0})); r.push_back(put({q.x + dx * t1, q.y + dy * t1})); if (t1 < 1) end(); } end(); }
    }
    o_48810a58(c, sp, r4, r7, r8, r9, r10, r11, f12, f13, f14, f15, f16, f17, f18, f19);
}
#ifndef __XSDK__
#include "cine.inc"
#endif
#endif
