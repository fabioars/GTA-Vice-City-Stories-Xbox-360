// The streets as the map shows them: how far each place lies from the edge of its street, and the way led along their middle. data/game/streets.bin (ui/streets.py): 2048 x 2048 places over 4000 m, four bits each, metres.
#pragma once
static std::vector<u8> g_st; enum { SW = 2048, TW = SW / 32 }; static const float SM = 4000.f / SW;
static void streets_read(const char *name) { FILE *f = fopen(name, "rb"); if (!f) return; setvbuf(f, nullptr, _IONBF, 0); g_st.resize(SW * SW / 2); if (fread(g_st.data(), 1, g_st.size(), f) != g_st.size()) g_st.clear(); fclose(f); }
static int inside(int x, int y) { if (x < 0 || y < 0 || x >= SW || y >= SW) return 0; u8 b = g_st[(y * SW + x) >> 1]; return x & 1 ? b >> 4 : b & 15; }
static int cx(float x) { return std::max(1, std::min(SW - 2, (int)((x + 2000) / SM))); } static int cy(float y) { return std::max(1, std::min(SW - 2, (int)((2000 - y) / SM))); }
static P2 mid(int x, int y) { return {(x + .5f) * SM - 2000, 2000 - (y + .5f) * SM}; }
struct Ground {      // only the pieces of the map that the way may touch
    struct Cell { float g; u8 by, may; }; std::vector<int> tile; std::vector<Cell> c; Ground() : tile(TW * TW, -1) {}
    Cell *at(int x, int y, bool make = false) { if (x < 1 || y < 1 || x >= SW - 1 || y >= SW - 1) return nullptr; int &t = tile[(y >> 5) * TW + (x >> 5)]; if (t < 0) { if (!make) return nullptr; t = c.size(); c.resize(t + 1024, {1e9f, 8, 0}); } return &c[t + (y & 31) * 32 + (x & 31)]; }
    void open(int x, int y, int r, u8 v) { for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r + 1) if (Cell *q = at(x + i, y + j, true)) q->may = std::max(q->may, v); }
};
// The cheapest way over the ground laid open, from a to b, in metres of good street; off the streets one metre counts as `off`. may: 1 open, 2 where the game's own drivers go
static float walk(Ground &G, P2 a, P2 b, float off, std::vector<P2> &out) {
    static const int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DY[8] = {0, 1, 1, 1, 0, -1, -1, -1}; float cost[16]; cost[0] = off; for (int i = 1; i < 16; i++) cost[i] = 1 + 4.f / (i * i) + (15 - i) * .02f; cost[1] = 4;
    int ax = cx(a.x), ay = cy(a.y), bx = cx(b.x), by = cy(b.y); out.clear(); Ground::Cell *s = G.at(ax, ay), *e = G.at(bx, by); if (!s || !e || !s->may || !e->may) return 1e9f; typedef std::pair<float, u32> Q; std::vector<Q> st; st.reserve(8192); std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q(std::greater<Q>(), std::move(st)); s->g = 0; q.push({0, (u32)(ay * SW + ax)}); float r = 1e9f;
    auto h = [&](int x, int y) { return sqrtf((float)((x - bx) * (x - bx) + (y - by) * (y - by))); };
    while (!q.empty()) { Q t = q.top(); q.pop(); int x = t.second % SW, y = t.second / SW; Ground::Cell *w = G.at(x, y); float g = w->g; if (t.first > g + h(x, y) + .01f) continue; if (x == bx && y == by) { r = g * SM; break; } for (int k = 0; k < 8; k++) { int X = x + DX[k], Y = y + DY[k]; Ground::Cell *n = G.at(X, Y); if (!n || !n->may) continue; float p = cost[inside(X, Y)]; if (n->may == 2 && p > 1.8f) p = 1.8f; p = g + p * (k & 1 ? 1.4142f : 1); if (p < n->g - .001f) n->g = p, n->by = k, q.push({p + h(X, Y), (u32)(Y * SW + X)}); } }
    if (r >= 1e9f) return r; for (int x = bx, y = by;;) { out.push_back(mid(x, y)); if (x == ax && y == ay) break; int k = G.at(x, y)->by; if (k > 7) break; x -= DX[k]; y -= DY[k]; } std::reverse(out.begin(), out.end()); return r;
}
static std::vector<P2> even(std::vector<P2> p) {      // the steps of the squares smoothed away, then only the points that matter
    int n = p.size(); if (n < 3) return p; for (int pass = 0; pass < 3; pass++) { std::vector<P2> q = p; for (int i = 1; i + 1 < n; i++) { int r = std::min(3, std::min(i, n - 1 - i)); float x = 0, y = 0; for (int k = -r; k <= r; k++) x += p[i + k].x, y += p[i + k].y; x /= 2 * r + 1; y /= 2 * r + 1; int was = inside(cx(p[i].x), cy(p[i].y)), now = inside(cx(x), cy(y)); if (now || !was) q[i] = {x, y}; } p.swap(q); }
    std::vector<P2> r{p[0]}; int a = 0; while (a + 1 < n) { int b = a + 1; for (int t = a + 2; t < n && t - a < 90; t++) { float dx = p[t].x - p[a].x, dy = p[t].y - p[a].y, l = sqrtf(dx * dx + dy * dy); bool ok = l > .1f; for (int k = a + 1; ok && k < t; k++) ok = fabsf((p[k].x - p[a].x) * dy - (p[k].y - p[a].y) * dx) / l < .9f; if (!ok) break; b = t; } r.push_back(p[b]); a = b; } return r;
}
static std::vector<P2> inroad(const std::vector<P2> &net, P2 a, P2 b, bool near_) {      // the net's way laid into the streets; near_: b is in reach, so straight over what the map shows as street if that is much shorter
    if (g_st.empty()) return net; std::vector<P2> r, s; float w = 1e9f; if (!net.empty()) { Ground G; std::vector<P2> p; p.push_back(a); p.insert(p.end(), net.begin(), net.end()); p.push_back(b);
        for (int pass = 0; pass < 2; pass++) for (size_t i = 0; i + 1 < p.size(); i++) { float dx = p[i + 1].x - p[i].x, dy = p[i + 1].y - p[i].y; int n = 1 + (int)(sqrtf(dx * dx + dy * dy) / (pass ? 1.5f : 12)); if (pass && (!i || i + 2 == p.size())) continue; for (int k = 0; k <= n; k++) { int x = cx(p[i].x + dx * k / n), y = cy(p[i].y + dy * k / n); if (pass) { if (!inside(x, y)) G.open(x, y, 0, 2); } else G.open(x, y, 12, 1); } }
        w = walk(G, a, b, 8, r); }
    if (near_) { Ground G; int x0 = cx(std::min(a.x, b.x) - 60), x1 = cx(std::max(a.x, b.x) + 60), y0 = cy(std::max(a.y, b.y) + 60), y1 = cy(std::min(a.y, b.y) - 60); for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (auto *q = G.at(x, y, true)) q->may = 1; float v = walk(G, a, b, 14, s); if (v < w * .7f) r.swap(s); }
    return r.empty() ? net : even(r);
}
