// The PSP's wireless between consoles, carried by System Link: the game's own multiplayer asks for groups, for a room where players gather
// ("matching"), for datagrams (PDP) and for streams (PTP). All of it travels in UDP packets through one socket.
#include "port.h"
#include "online.h"
#include <algorithm>
#include <tuple>
#include <array>
#include <deque>
#include <map>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#ifdef __XSDK__
#include <xsdk/net.h>
#endif
void air_put(int from, const u8 *p, u32 n); int air_get(int to, u8 *p, u32 room); extern bool g_twin;
#ifdef TWIN
enum { ME = 1 };
#else
enum { ME = 0 };
#endif
void irq5(u32 fn, u32 a, u32 b, u32 d = 0, u32 e = 0, u32 f = 0); std::string plat_name();
extern int g_heard;
namespace {
enum { PORT = 27085, PORTS = 6, MOST = 1300, VER = 1 };
typedef std::array<u8, 6> Mac; const Mac ALL = {255, 255, 255, 255, 255, 255}; typedef std::vector<u8> Bytes;
struct Peer { sockaddr_in a; std::string group, nick; Mac owner; u32 heard; bool far_ = false; u32 near_ = 0; };      // far: by way of the internet (online.cpp)
struct Dgram { Mac from; u16 port; Bytes b; };
struct Pdp { u16 port; u32 cap; std::deque<Dgram> q; u32 held = 0; };
struct Ptp { u16 sport = 0, dport = 0; Mac to{}; bool listen = false, open = false, shut = false, asked = false; u32 cap = 8192; std::deque<std::pair<Mac, u16>> calls; std::deque<u8> in; std::deque<u8> out; u32 una = 0, nxt = 0, rcv = 0, sent = 0, tries = 0; };
struct Member { int st = 0; u32 heard = 0; };      // 1 asked us, 2 we asked, 3 in
struct Match { int mode = 1, most = 4; u32 hello = 500, keep = 500, fn = 0; bool on = false; Bytes opt; std::map<Mac, Member> who; u32 sent = 0, beat = 0; };
pthread_mutex_t N = PTHREAD_MUTEX_INITIALIZER; int g_fd = -1; Mac g_mac; std::map<Mac, Peer> g_peers; std::map<int, Pdp> g_pdp; std::map<int, Ptp> g_ptp; std::map<int, Match> g_match; int g_ids = 0; std::map<int, std::pair<u32, u32>> g_hand;
std::string g_group; Mac g_owner; bool g_up; u32 g_scan, g_scanned, g_arg; std::map<std::string, std::pair<Mac, u32>> g_found; u32 g_told; volatile bool g_run;
struct Part { u32 at; int n; std::map<int, Bytes> p; }; std::map<std::pair<Mac, u32>, Part> g_parts;
u32 ms() { return (u32)(plat_ns() / 1000000); }
struct Out { Bytes b; Out(char k) { for (char c : {'V', 'C', 'S', '1', k}) b.push_back(c); for (u8 c : g_mac) b.push_back(c); s(g_group); } Out &u1(u32 v) { b.push_back(v); return *this; } Out &u2(u32 v) { return u1(v >> 8 & 255).u1(v & 255); } Out &u4(u32 v) { return u2(v >> 16).u2(v & 65535); } Out &s(const std::string &t) { u1(t.size()); b.insert(b.end(), t.begin(), t.end()); return *this; } Out &m(const Mac &v) { b.insert(b.end(), v.begin(), v.end()); return *this; } Out &d(const u8 *p, u32 n) { b.insert(b.end(), p, p + n); return *this; } };
struct In { const u8 *p, *e; bool bad = false; u32 u1() { if (p >= e) { bad = true; return 0; } return *p++; } u32 u2() { u32 a = u1(); return a << 8 | u1(); } u32 u4() { u32 a = u2(); return a << 16 | u2(); } std::string s() { u32 n = u1(); std::string t; while (n-- && !bad) t += (char)u1(); return t; } Mac m() { Mac v; for (u8 &c : v) c = u1(); return v; } Bytes rest() { return Bytes(p, e); } };
sockaddr_in to_(u32 ip, int port) { sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(ip); a.sin_port = htons((u16)port); return a; }
void put(const Out &o, const sockaddr_in &a) { if (!a.sin_port) { air_put(ME, o.b.data(), o.b.size()); return; } if (g_fd >= 0) sendto(g_fd, (const char *)o.b.data(), o.b.size(), 0, (const sockaddr *)&a, sizeof a); }
void put(const Out &o, const Mac &m) { auto i = g_peers.find(m); if (i == g_peers.end()) return; if (i->second.far_ && ms() - i->second.near_ > 2000) online_send(m.data(), o.b.data(), o.b.size()); else put(o, i->second.a); }
void shout(const Out &o) { if (online_mode()) online_send(ALL.data(), o.b.data(), o.b.size()); air_put(ME, o.b.data(), o.b.size()); if (!getenv("NOLAN")) for (int i = 0; i < 2; i++) put(o, to_(INADDR_BROADCAST, PORT + i));
#ifndef __XSDK__
    if (!getenv("NOLAN")) for (int i = 0; i < PORTS; i++) put(o, to_(INADDR_LOOPBACK, PORT + i));
#endif
}
bool ours(const Peer &p) { return g_up && p.group == g_group; }
u32 g_note; int g_nn; u32 note(const Mac &m, const Bytes &b, u32 &opt) {      // what a handler is given: an address, and what came with it. A ring in the port's memory
    u32 q = PORT_RAM + 0xe0000 + (g_nn++ & 15) * 1100; for (int i = 0; i < 6; i++) S8(q + i, m[i]); opt = q + 8; if (!b.empty()) to_guest(opt, b.data(), std::min<size_t>(b.size(), 1088)); return q; }
void tell(int id, const Match &x, int ev, const Mac &m, const Bytes &b = {}) { u32 o, q = note(m, b, o); if (ev > 1) LOG("match %d: event %d, %02x%02x", id, ev, m[4], m[5]); irq5(x.fn, id, ev, q, b.size(), b.empty() ? 0 : o); }
void ctl(int ev, u32 err = 0) { for (auto &h : g_hand) irq5(h.second.first, ev, err, h.second.second); LOG("wireless: event %d", ev); }
void ptp_pump(Ptp &p, u32 t) {      // go-back-n: what has been sent and not acknowledged goes again after a while
    if (!p.open) return; if (p.nxt != p.una && t - p.sent > online_wait()) { p.nxt = p.una; if (++p.tries > 200) { p.shut = true; return; } }
    while (p.nxt - p.una < p.out.size() && p.nxt - p.una < 16 * 1024) { u32 at = p.nxt - p.una, n = std::min<u32>(MOST, p.out.size() - at); Bytes b(p.out.begin() + at, p.out.begin() + at + n); put(Out('T').u2(p.dport).u2(p.sport).u4(p.nxt).u4(p.rcv).d(b.data(), n), p.to); p.nxt += n; p.sent = t; }
}
Ptp *ptp_of(const Mac &m, u16 mine, u16 theirs) { for (auto &e : g_ptp) if (!e.second.listen && e.second.sport == mine && e.second.dport == theirs && e.second.to == m) return &e.second; return nullptr; }
void pdp_in(const Mac &from, u16 sport, u16 dport, Bytes &&b) { for (auto &e : g_pdp) if (e.second.port == dport) { Pdp &q = e.second; if (q.held + b.size() > std::max(q.cap, 65536u)) return; q.held += b.size(); q.q.push_back({from, sport, std::move(b)}); return; } }
void take(const u8 *p, int n, const sockaddr_in &a, bool via = false) {
    if (!via) { const u8 *in; int len; int k = online_take(p, n, a, &in, &len); if (k == 2) take(in, len, a, true); if (k) return; }
    if (n < 12 || memcmp(p, "VCS1", 4)) return; In r{p + 5, p + n}; char k = p[4]; Mac m = r.m(); if (m == g_mac) return; std::string group = r.s(); u32 t = ms(); if (r.bad) return;
    auto i = g_peers.find(m); if (k == 'H') { if (r.u1() != VER) return; Peer q{a, group, r.s(), r.m(), t}; if (r.bad) return; bool fresh = i == g_peers.end(); if (!fresh) q.near_ = i->second.near_; if (via) { q.far_ = true; if (!fresh) q.a = i->second.a; } else q.near_ = t, q.far_ = !fresh && i->second.far_; g_peers[m] = q; if (fresh) LOG("a console: %s", q.nick.c_str()); if (!group.empty()) g_found[group] = {q.owner, t}; return; }
    if (k == 'Z') { if (i != g_peers.end()) i->second.group = ""; for (auto &e : g_match) { auto w = e.second.who.find(m); if (w != e.second.who.end()) { if (w->second.st == 3) tell(e.first, e.second, 10, m); e.second.who.erase(w); } } return; }
    if (i == g_peers.end() || !g_up || group != g_group) return; i->second.heard = t; if (via) i->second.far_ = true; else i->second.a = a, i->second.near_ = t;
    switch (k) {
    case 'D': { u16 d = r.u2(), s = r.u2(); pdp_in(m, s, d, r.rest()); break; }
    case 'F': { u32 id = r.u4(); int at = r.u1(), cnt = r.u1(); auto key = std::make_pair(m, id); Part &q = g_parts[key]; q.at = t; q.n = cnt; q.p[at] = r.rest(); if ((int)q.p.size() == cnt) { Bytes b; for (auto &e : q.p) b.insert(b.end(), e.second.begin(), e.second.end()); g_parts.erase(key); In z{b.data(), b.data() + b.size()}; u16 d = z.u2(), s = z.u2(); pdp_in(m, s, d, z.rest()); } break; }
    case 'S': { u16 d = r.u2(), s = r.u2(); if (Ptp *q = ptp_of(m, d, s)) { if (q->open) put(Out('A').u2(s).u2(d), m); break; } for (auto &e : g_ptp) if (e.second.listen && e.second.sport == d) { auto c = std::make_pair(m, s); if (std::find(e.second.calls.begin(), e.second.calls.end(), c) == e.second.calls.end()) e.second.calls.push_back(c); } break; }
    case 'A': { u16 d = r.u2(), s = r.u2(); if (Ptp *q = ptp_of(m, d, s)) q->open = true; break; }
    case 'T': { u16 d = r.u2(), s = r.u2(); u32 seq = r.u4(), ack = r.u4(); Ptp *q = ptp_of(m, d, s); if (!q) { put(Out('X').u2(s).u2(d), m); break; } q->open = true; u32 got = ack - q->una; if (got && got <= q->out.size()) { q->out.erase(q->out.begin(), q->out.begin() + got); q->una = ack; if ((s32)(q->nxt - q->una) < 0) q->nxt = q->una; q->sent = t; q->tries = 0; }
        Bytes b = r.rest(); if (!b.empty()) { if (seq == q->rcv && q->in.size() + b.size() <= 65536) q->in.insert(q->in.end(), b.begin(), b.end()), q->rcv += b.size(); put(Out('T').u2(s).u2(d).u4(q->nxt).u4(q->rcv), m); } break; }
    case 'X': { u16 d = r.u2(), s = r.u2(); if (Ptp *q = ptp_of(m, d, s)) if (q->open) q->shut = true; break; }
    case 'M': {      // the room
        int ev = r.u1(); int mode = r.u1(); Bytes b = r.rest(); for (auto &e : g_match) { Match &x = e.second; int id = e.first; if (!x.on) continue; auto w = x.who.find(m); int st = w == x.who.end() ? 0 : w->second.st; if (w != x.who.end()) w->second.heard = t;
            int in = 0; for (auto &q : x.who) in += q.second.st == 3;
            switch (ev) {
            case 1: if (st == 0 && ((x.mode == 2 && mode == 1) || (x.mode == 3 && mode == 3))) g_heard++, tell(id, x, 1, m, b); break;
            case 2: if (x.mode == 2 || st == 1) break; if (st == 3) { put(Out('M').u1(6).u1(x.mode).d(x.opt.data(), 0), m); break; } if (x.mode == 1 && in + 1 >= x.most) { put(Out('M').u1(4).u1(x.mode), m); break; } x.who[m] = {1, t}; tell(id, x, 2, m, b); break;
            case 3: if (st) { x.who.erase(m); tell(id, x, st == 3 ? 3 : 5, m, b); } break;
            case 4: if (st) { x.who.erase(m); tell(id, x, 4, m, b); } break;
            case 6: if (st == 2) { x.who[m] = {3, t}; tell(id, x, 6, m, b); tell(id, x, 7, m); } put(Out('M').u1(7).u1(x.mode), m); break;
            case 7: if (st == 4) { x.who[m] = {3, t}; tell(id, x, 7, m); } break;
            case 10: if (st) { x.who.erase(m); tell(id, x, 10, m, b); } break;
            } } break; }
    }
}
void step() {
    u32 t = ms(); online_step(t); if (t - g_told > 400) { g_told = t; shout(Out('H').u1(VER).s(plat_name()).m(g_owner)); }
    for (auto i = g_peers.begin(); i != g_peers.end();) if (t - i->second.heard > 8000) { Mac m = i->first; LOG("%s has gone", i->second.nick.c_str()); for (auto &e : g_match) if (e.second.who.count(m)) { int st = e.second.who[m].st; e.second.who.erase(m); tell(e.first, e.second, st == 3 ? 8 : 5, m); } for (auto &e : g_ptp) if (e.second.to == m && e.second.open) e.second.shut = true; i = g_peers.erase(i); } else ++i;
    for (auto i = g_found.begin(); i != g_found.end();) if (t - i->second.second > 3000) i = g_found.erase(i); else ++i; for (auto i = g_parts.begin(); i != g_parts.end();) if (t - i->second.at > 1000) i = g_parts.erase(i); else ++i;
    if (g_scan && t - g_scan > 900) { g_scan = 0; g_scanned = 1; ctl(3); }
    if (g_arg && t - g_arg > 250) { g_arg = 0; ctl(1); }
    for (auto &e : g_ptp) { Ptp &p = e.second; if (p.asked && !p.open && t - p.sent > std::max(100u, online_wait())) { p.sent = t; put(Out('S').u2(p.dport).u2(p.sport), p.to); } ptp_pump(p, t); }
    for (auto &e : g_match) { Match &x = e.second; if (!x.on) continue; if (x.mode != 2 && t - x.sent > std::min(300u, std::max(100u, x.hello))) { x.sent = t; Out o('M'); o.u1(1).u1(x.mode).d(x.opt.data(), x.opt.size()); for (auto &p : g_peers) if (ours(p.second)) put(o, p.first); } if (t - x.beat > 300) { x.beat = t; for (auto &w : x.who) if (w.second.st == 2) put(Out('M').u1(2).u1(x.mode).d(x.opt.data(), x.opt.size()), w.first); else if (w.second.st == 4) put(Out('M').u1(6).u1(x.mode).d(x.opt.data(), x.opt.size()), w.first); } }
}
void *loop(void *) {
    plat_thread_started("wireless", 0); static u8 b[2048];
    while (g_run) { fd_set f; FD_ZERO(&f); FD_SET(g_fd, &f); timeval w = {0, g_twin ? 1000 : 4000}; select(g_fd + 1, &f, nullptr, nullptr, &w); Lock l(N); for (int k = 0; k < 200; k++) { sockaddr_in a; socklen_t al = sizeof a; int n = (int)recvfrom(g_fd, (char *)b, sizeof b, 0, (sockaddr *)&a, &al); if (n <= 0) break; take(b, n, a); } { sockaddr_in a = {}; for (int k = 0; k < 200; k++) { int n = air_get(ME, b, sizeof b); if (!n) break; take(b, n, a); } } step(); }
    return nullptr;
}
bool start() {
    Lock l(N); if (g_run) return true; u64 z = plat_ns() * (ME + 3) ^ (u64)(uintptr_t)&g_fd ^ (u64)getpid() << 20; for (int i = 0; i < 6; i++) z = z * 6364136223846793005ull + 1442695040888963407ull, g_mac[i] = z >> 33; g_mac[0] = 2;
    int fd = socket(AF_INET, SOCK_DGRAM, 0); if (fd < 0) { LOG("no socket: %d", errno); return false; } int one = 1, big = 200000; setsockopt(fd, SOL_SOCKET, SO_BROADCAST, (const char *)&one, sizeof one); setsockopt(fd, SOL_SOCKET, SO_RCVBUF, (const char *)&big, sizeof big);
    bool ok = false; for (int i = ME; i < PORTS && !ok; i++) { sockaddr_in a = to_(INADDR_ANY, PORT + i); ok = !bind(fd, (sockaddr *)&a, sizeof a); if (ok) LOG("wireless: port %d", PORT + i); } if (!ok) { LOG("no port: %d", errno); close(fd); return false; }
    fcntl(fd, F_SETFL, O_NONBLOCK); g_fd = fd; g_run = true; pthread_t h; pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 256 << 10); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); return !pthread_create(&h, &at, loop, nullptr);
}
Mac mac_at(u32 q) { Mac m; for (int i = 0; i < 6; i++) m[i] = L8(q + i); return m; } void mac_to(u32 q, const Mac &m) { for (int i = 0; i < 6; i++) S8(q + i, m[i]); }
Bytes bytes(u32 q, u32 n) { Bytes b(n); if (n) from_guest(b.data(), q, n); return b; }
std::string group_at(u32 q) { std::string s; for (int i = 0; i < 8 && q; i++) if (u8 k = L8(q + i)) s += (char)k; else break; return s; }
u32 wait(u32 us, bool now, const std::function<int()> &f, u32 late) { u64 end = us ? now_us() + us : ~0ull; for (;;) { { Lock l(N); int r = f(); if (r <= 0) return r; } if (now) return 0x80410709; if (now_us() >= end) return late; sleep_until(now_us() + 2000); } }      // f: 0 done, 1 not yet, or an error
void leave() { if (!g_up) return; shout(Out('Z')); g_up = false; g_group = ""; g_found.clear(); g_arg = 0; for (auto &p : g_ptp) if (p.second.open) p.second.shut = true; }
}
int wire() { return g_fd; } void wire_send(const void *p, u32 n, const sockaddr_in &a) {
#ifndef __XSDK__
    { static int lag = getenv("LAG") ? atoi(getenv("LAG")) : 0, loss = getenv("LOSS") ? atoi(getenv("LOSS")) : 0; if (loss && rand() % 100 < loss) return; if (lag) { static struct Q { std::deque<std::tuple<u64, Bytes, sockaddr_in>> q; pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; } *w = [] { Q *q = new Q; pthread_t t; pthread_create(&t, nullptr, [](void *v) -> void * { Q *q = (Q *)v; for (;;) { usleep(1000); Lock l(q->m); while (!q->q.empty() && std::get<0>(q->q.front()) <= plat_ns()) { auto &e = q->q.front(); sendto(g_fd, (char *)std::get<1>(e).data(), std::get<1>(e).size(), 0, (sockaddr *)&std::get<2>(e), sizeof(sockaddr_in)); q->q.pop_front(); } } }, q); return q; }(); Lock l(w->m); w->q.push_back({plat_ns() + lag * 1000000ull, Bytes((u8 *)p, (u8 *)p + n), a}); return; } }
#endif
    if (g_fd >= 0) sendto(g_fd, (const char *)p, n, 0, (const sockaddr *)&a, sizeof a); } const u8 *wire_mac() { return g_mac.data(); } void wire_lock(bool on) { if (on) pthread_mutex_lock(&N); else pthread_mutex_unlock(&N); } bool wire_start() { return start(); } static int g_portn; int wire_port() { sockaddr_in a = {}; socklen_t l = sizeof a; if (!g_portn && g_fd >= 0 && !getsockname(g_fd, (sockaddr *)&a, &l)) g_portn = ntohs(a.sin_port); return g_portn ? g_portn : PORT; }
int g_heard; int net_room() { Lock l(N); int r = 0; for (auto &e : g_match) if (e.second.on) r = std::max(r, e.second.mode == 2 ? 1 : 2); return r; } bool net_in() { Lock l(N); for (auto &e : g_match) for (auto &w : e.second.who) if (w.second.st == 3) return true; return false; } bool net_up() { return g_up; } bool net_alone() { Lock l(N); if (!g_up) return false; for (auto &p : g_peers) if (ours(p.second)) return false; return true; }
u32 cable() {
    if (g_twin) return 1;
#ifdef __XSDK__
    static u32 last, l = 1; if (u32 t = ms(); !last || t - last > 1000) { last = t; l = 0; if (xsdk_net_link(&l)) l = 0; } return l & XSDK_NET_LINK_ACTIVE ? 1 : 0;
#else
    return !getenv("NOCABLE");
#endif
}
HLE(sceWlanGetSwitchState) { return cable(); }
OK(sceUtilityLoadNetModule) OK(sceUtilityUnloadNetModule)
HLE(sceNetInit) { return start() ? 0 : 0x80410001; } OK(sceNetTerm)
HLE(sceNetGetLocalEtherAddr) { start(); mac_to(a0, g_mac); return 0; }
HLE(sceNetEtherNtostr) { Mac m = mac_at(a0); char b[24]; snprintf(b, sizeof b, "%02x:%02x:%02x:%02x:%02x:%02x", m[0], m[1], m[2], m[3], m[4], m[5]); to_guest(a1, b, 18); return 0; }
OK(sceNetAdhocInit) HLE(sceNetAdhocTerm) { Lock l(N); g_pdp.clear(); g_ptp.clear(); return 0; }
// ---- groups
OK(sceNetAdhocctlInit) HLE(sceNetAdhocctlTerm) { Lock l(N); leave(); g_hand.clear(); return 0; }
HLE(sceNetAdhocctlAddHandler) { Lock l(N); int i = 0; while (g_hand.count(i)) i++; g_hand[i] = {a0, a1}; return i; }
static u32 join_(const std::string &g, bool make) { start(); Lock l(N); if (g_up) leave(); auto i = g_found.find(g); g_group = g; g_owner = make || i == g_found.end() ? g_mac : i->second.first; g_up = true; g_arg = ms() | 1; g_told = 0; LOG("group '%s'%s", g.c_str(), g_owner == g_mac ? ", ours" : ""); return 0; }
HLE(sceNetAdhocctlCreate) { return join_(group_at(a0), true); } HLE(sceNetAdhocctlConnect) { return join_(group_at(a0), false); } HLE(sceNetAdhocctlJoin) { return join_(group_at(a0 + 8), false); }
HLE(sceNetAdhocctlDisconnect) { Lock l(N); bool was = g_up; leave(); if (was) ctl(2); return 0; }
HLE(sceNetAdhocctlScan) { start(); Lock l(N); g_scan = ms() | 1; g_told = 0; return 0; }
HLE(sceNetAdhocctlGetScanInfo) { Lock l(N); u32 n = g_found.size(), z = 28; if (!a1) { S32(a0, n * z); return 0; } u32 most = L32(a0) / z, i = 0; for (auto &e : g_found) { if (i >= most) break; u32 q = a1 + i * z; S32(q, 0); if (i) S32(q - z, q); S32(q + 4, 1); for (int k = 0; k < 8; k++) S8(q + 8 + k, k < (int)e.first.size() ? e.first[k] : 0); mac_to(q + 16, e.second.first); S8(q + 22, 0); S8(q + 23, 0); S32(q + 24, 0); i++; } S32(a0, i * z); return 0; }
HLE(sceNetAdhocctlGetNameByAddr) { Lock l(N); Mac m = mac_at(a0); std::string s; if (m == g_mac) s = plat_name(); else { auto i = g_peers.find(m); if (i == g_peers.end()) return 0x80410B0Au; s = i->second.nick; } gzero(a1, 128); to_guest(a1, s.c_str(), s.size() + 1); return 0; }
// ---- the room
OK(sceNetAdhocMatchingInit) HLE(sceNetAdhocMatchingTerm) { Lock l(N); g_match.clear(); return 0; }
HLE(sceNetAdhocMatchingCreate) { Lock l(N); int id = ++g_ids; Match &x = g_match[id]; x.mode = a0; x.most = a1; x.hello = t0 / 1000; x.keep = t1 / 1000; x.fn = L32(sp); LOG("room %d: mode %d, %d at most, hello every %u us, handler %08x", id, a0, a1, t0, x.fn); return id; }
static Match *room(u32 id) { auto i = g_match.find(id); return i == g_match.end() ? nullptr : &i->second; }
HLE(sceNetAdhocMatchingStart) { Lock l(N); Match *x = room(a0); if (!x) return 0x80410807; x->opt = bytes(t2, t1); x->on = true; return 0; }
HLE(sceNetAdhocMatchingStop) { Lock l(N); Match *x = room(a0); if (!x) return 0x80410807; for (auto &w : x->who) put(Out('M').u1(x->mode == 2 ? 3 : 10).u1(x->mode), w.first); x->who.clear(); x->on = false; return 0; }
HLE(sceNetAdhocMatchingDelete) { Lock l(N); g_match.erase(a0); return 0; }
HLE(sceNetAdhocMatchingSetHelloOpt) { Lock l(N); Match *x = room(a0); if (!x) return 0x80410807; x->opt = bytes(a2, a1); return 0; }
HLE(sceNetAdhocMatchingSelectTarget) { Lock l(N); Match *x = room(a0); if (!x) return 0x80410807; Mac m = mac_at(a1); Bytes b = bytes(a3, a2); Member &w = x->who[m]; u32 t = ms(); LOG("room: %02x%02x picked, was %d", m[4], m[5], w.st);
    if (w.st == 1) { w = {4, t}; put(Out('M').u1(6).u1(x->mode).d(b.data(), b.size()), m); } else if (w.st == 0) { w = {2, t}; x->opt = b; put(Out('M').u1(2).u1(x->mode).d(b.data(), b.size()), m); } return 0; }
HLE(sceNetAdhocMatchingCancelTarget) { Lock l(N); Match *x = room(a0); if (!x) return 0x80410807; Mac m = mac_at(a1); auto w = x->who.find(m); if (w == x->who.end()) return 0; int st = w->second.st; x->who.erase(w); put(Out('M').u1(st == 1 ? 4 : x->mode == 1 ? 10 : 3).u1(x->mode), m); return 0; }
// ---- datagrams
HLE(sceNetAdhocPdpCreate) { Lock l(N); int id = ++g_ids; g_pdp[id] = {(u16)a1, a2, {}, 0}; LOG("pdp %d: port %d, %u bytes", id, a1, a2); return id; } HLE(sceNetAdhocPdpDelete) { Lock l(N); g_pdp.erase(a0); return 0; }
HLE(sceNetAdhocPdpSend) { Lock l(N); auto i = g_pdp.find(a0); if (i == g_pdp.end()) return 0x80410706; Mac m = mac_at(a1); Bytes b = bytes(a3, t0); u16 s = i->second.port; auto one = [&](const Mac &to) { if (b.size() <= MOST) { put(Out('D').u2(a2).u2(s).d(b.data(), b.size()), to); return; } static u32 id; id++; Bytes w = {(u8)(a2 >> 8), (u8)a2, (u8)(s >> 8), (u8)s}; w.insert(w.end(), b.begin(), b.end()); int n = (w.size() + MOST - 1) / MOST; for (int k = 0; k < n; k++) put(Out('F').u4(id).u1(k).u1(n).d(w.data() + k * MOST, std::min<size_t>(MOST, w.size() - k * MOST)), to); };
    if (m == ALL) { for (auto &p : g_peers) if (ours(p.second)) one(p.first); } else one(m); return 0; }
HLE(sceNetAdhocPdpRecv) { return wait(t1, t2, [&]() -> int { auto i = g_pdp.find(a0); if (i == g_pdp.end()) return 0x80410706; Pdp &q = i->second; if (q.q.empty()) return 1; Dgram &d = q.q.front(); u32 room = L32(t0); if (d.b.size() > room) { S32(t0, d.b.size()); return 0x80400706; } if (a1) mac_to(a1, d.from); if (a2) S16(a2, d.port); to_guest(a3, d.b.data(), d.b.size()); S32(t0, d.b.size()); q.held -= d.b.size(); q.q.pop_front(); return 0; }, 0x80410715); }
// ---- streams
HLE(sceNetAdhocPtpOpen) { Lock l(N); int id = ++g_ids; Ptp &p = g_ptp[id]; p.sport = a1; p.to = mac_at(a2); p.dport = a3; p.cap = t0; LOG("ptp %d: %d to %02x%02x %d", id, a1, p.to[4], p.to[5], a3); return id; }
HLE(sceNetAdhocPtpConnect) { { Lock l(N); auto i = g_ptp.find(a0); if (i == g_ptp.end()) return 0x80410706; if (!i->second.asked) i->second.asked = true, i->second.sent = 0; } return wait(a1, a2, [&]() -> int { auto i = g_ptp.find(a0); if (i == g_ptp.end()) return 0x80410706; return i->second.shut ? 0x8041070B : i->second.open ? 0 : 1; }, 0x80410715); }
HLE(sceNetAdhocPtpListen) { Lock l(N); int id = ++g_ids; Ptp &p = g_ptp[id]; p.sport = a1; p.cap = a2; p.listen = true; LOG("ptp %d listens at %d", id, a1); return id; }
HLE(sceNetAdhocPtpAccept) { int id = 0; u32 r = wait(a3, t0, [&]() -> int { auto i = g_ptp.find(a0); if (i == g_ptp.end()) return 0x80410706; auto &q = i->second.calls; if (q.empty()) return 1; auto k = q.front(); q.pop_front(); u16 mine = i->second.sport; u32 cap = i->second.cap; id = ++g_ids; Ptp &p = g_ptp[id]; p.sport = mine; p.dport = k.second; p.to = k.first; p.cap = cap; p.open = true; put(Out('A').u2(k.second).u2(mine), k.first); if (a1) mac_to(a1, k.first); if (a2) S16(a2, k.second); LOG("ptp %d: %02x%02x let in", id, k.first[4], k.first[5]); return 0; }, 0x80410715); return r ? r : id; }
HLE(sceNetAdhocPtpSend) { return wait(a3, t0, [&]() -> int { auto i = g_ptp.find(a0); if (i == g_ptp.end()) return 0x80410706; Ptp &p = i->second; if (p.shut) return 0x8041070C; u32 room = std::max(p.cap, 8192u); if (p.out.size() >= room) return 1; u32 n = std::min<u32>(L32(a2), room - p.out.size()); Bytes b = bytes(a1, n); p.out.insert(p.out.end(), b.begin(), b.end()); S32(a2, n); ptp_pump(p, ms()); return 0; }, 0x80410715); }
HLE(sceNetAdhocPtpRecv) { return wait(a3, t0, [&]() -> int { auto i = g_ptp.find(a0); if (i == g_ptp.end()) return 0x80410706; Ptp &p = i->second; if (p.in.empty()) return p.shut ? 0x8041070C : 1; u32 n = std::min<u32>(L32(a2), p.in.size()); Bytes b(p.in.begin(), p.in.begin() + n); p.in.erase(p.in.begin(), p.in.begin() + n); to_guest(a1, b.data(), n); S32(a2, n); return 0; }, 0x80410715); }
HLE(sceNetAdhocPtpFlush) { return wait(a1, a2, [&]() -> int { auto i = g_ptp.find(a0); if (i == g_ptp.end()) return 0x80410706; return i->second.out.empty() || i->second.shut ? 0 : 1; }, 0x80410715); }
HLE(sceNetAdhocPtpClose) { Lock l(N); auto i = g_ptp.find(a0); if (i == g_ptp.end()) return 0; if (!i->second.listen) put(Out('X').u2(i->second.dport).u2(i->second.sport), i->second.to); g_ptp.erase(i); return 0; }
