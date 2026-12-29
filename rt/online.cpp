// System Link over the internet, with no server between. The console that opens a room is the middle of it: the others send to it, and it passes on what is for someone else.
// How it is seen from outside it learns from public STUN servers; the router is asked (UPnP, NAT-PMP) to let people in. The code is that address, with a number the packets must carry.
#include "port.h"
#include "online.h"
#include <algorithm>
#include <map>
#include <array>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#ifdef __XSDK__
#include <xsdk/net.h>
#endif
#ifdef TWIN
int online_mode() { return 0; } void online_send(const u8 *, const u8 *, u32) {} int online_take(const u8 *, int, const sockaddr_in &, const u8 **, int *) { return 0; } void online_step(u32) {} u32 online_wait() { return 50; }
#else
namespace {
typedef std::array<u8, 6> Mac; struct Far { sockaddr_in a; u32 heard; }; struct Call { sockaddr_in a; u32 until; };
int g_st, g_open; bool g_host, g_hubset; u16 g_key; u32 g_ip, g_ext, g_since, g_rtt, g_beat, g_ask, g_heardhub, g_gen; sockaddr_in g_hub; std::map<Mac, Far> g_far; std::vector<Call> g_call; std::vector<sockaddr_in> g_stun; std::map<u32, u16> g_seen; u8 g_id[12];
struct Hold { Hold() { wire_lock(true); } ~Hold() { wire_lock(false); } };
u32 ms() { return (u32)(plat_ns() / 1000000); } u32 rnd() { static u64 z; z = (z ^ plat_ns()) * 6364136223846793005ull + 1442695040888963407ull; return z >> 32; }
sockaddr_in at(u32 ip, int port) { sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(ip); a.sin_port = htons((u16)port); return a; }
bool same(const sockaddr_in &a, const sockaddr_in &b) { return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port; }
// ---- the code: 48 bits of address, 8 of the room's number, 4 to tell a slip of the thumb; twelve letters without those that look alike
const char kAl[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ"; const u64 MIX = 0x9d3c6a5f1b27ull;
u32 sum(u64 v) { u32 s = 7; for (int i = 0; i < 14; i++) s = (s * 5 + (v >> i * 4 & 15)) & 15; return s; }
std::string code_of(u32 ip, u16 port, u8 key) { u64 v = (((u64)ip << 16 | port) ^ MIX ^ (u64)key * 0x010204081021ull) & 0xffffffffffffull; v = v << 8 | key; v = v << 4 | sum(v); std::string s; for (int i = 11; i >= 0; i--) s += kAl[v >> i * 5 & 31]; return s; }
bool code_to(const std::string &c, u32 *ip, u16 *port, u8 *key) { u64 v = 0; int n = 0; for (char ch : c) { const char *p = ch ? strchr(kAl, ch) : nullptr; if (!p) continue; v = v << 5 | (u32)(p - kAl); n++; } if (n != 12) return false; u32 s = v & 15; v >>= 4; if (sum(v) != s) return false; *key = v & 255; v = ((v >> 8) ^ MIX ^ (u64)*key * 0x010204081021ull) & 0xffffffffffffull; *ip = v >> 16; *port = v & 65535; return *ip && *port; }
u16 key16(u8 k) { return k * 0x0101 ^ 0x5a17; }
// ---- to the outside: "VCSO" key from to number, and then a packet of the room; "VCSK" key from time: is anyone there; "VCSk" the same back
enum { HEAD = 20 }; struct Again { u32 due; sockaddr_in a; std::vector<u8> b; }; std::vector<Again> g_again_; u16 g_seq; struct Got { u16 top = 0; u64 bits = 0; }; std::map<Mac, Got> g_got;      // while little is said (a room waiting) every packet goes twice, a moment apart: the game gives a room up when a single one is lost
void env(const u8 *from, const u8 *to, const u8 *p, u32 n, const sockaddr_in &a, u16 seq) { u8 b[1500]; if (n + HEAD > sizeof b) return; memcpy(b, "VCSO", 4); b[4] = g_key >> 8; b[5] = g_key; memcpy(b + 6, from, 6); memcpy(b + 12, to, 6); b[18] = seq >> 8; b[19] = seq; memcpy(b + HEAD, p, n); wire_send(b, n + HEAD, a); static u32 t0, few; u32 t = ms(); if (t - t0 > 1000) t0 = t, few = 0; if (++few < 60 && g_again_.size() < 200) g_again_.push_back({t + 45, a, std::vector<u8>(b, b + n + HEAD)}); }
bool first(const Mac &m, u16 q) { Got &g = g_got[m]; int d = (s16)(q - g.top); if (!g.bits || d > 0 || d < -2000) { g.bits = !g.bits || d < 0 || d > 63 ? 1 : g.bits << d | 1; g.top = q; return true; } if (d < -63) return false; u64 b = 1ull << -d; if (g.bits & b) return false; g.bits |= b; return true; }
void knock(const sockaddr_in &a, char k, u32 t) { u8 b[17]; memcpy(b, "VCS", 3); b[3] = k; b[4] = g_key >> 8; b[5] = g_key; memcpy(b + 6, wire_mac(), 6); for (int i = 0; i < 4; i++) b[12 + i] = t >> (24 - i * 8); b[16] = g_host; wire_send(b, 17, a); }
void stun() { u8 b[20] = {0, 1, 0, 0, 0x21, 0x12, 0xa4, 0x42}; memcpy(b + 8, g_id, 12); for (auto &a : g_stun) wire_send(b, 20, a); }
void stun_in(const u8 *p, int n, const sockaddr_in &a) {
    if (memcmp(p + 8, g_id, 12)) return; int len = std::min(n - 20, p[2] << 8 | p[3]); for (int i = 20; i + 4 <= 20 + len;) { int k = p[i] << 8 | p[i + 1], l = p[i + 2] << 8 | p[i + 3]; if (i + 4 + l > n) return; const u8 *q = p + i + 4; if ((k == 0x20 || k == 1) && l >= 8 && q[1] == 1) { u16 port = q[2] << 8 | q[3]; u32 ip = (u32)q[4] << 24 | q[5] << 16 | q[6] << 8 | q[7]; if (k == 0x20) port ^= 0x2112, ip ^= 0x2112a442; if (g_ip != ip) LOG("online: seen from outside"); g_ip = ip; g_seen[ntohl(a.sin_addr.s_addr)] = port; if (!g_ext) g_ext = port; return; } i += 4 + ((l + 3) & ~3); }
}
// ---- the router
u32 own_ip() {
#ifdef __XSDK__
    in_addr a; for (int i = 0; i < 40; i++) { int r = xsdk_net_address(&a); if (!r) return ntohl(a.s_addr); if (r != EAGAIN) break; plat_sleep(200); } return 0;
#else
    int s = socket(AF_INET, SOCK_DGRAM, 0); sockaddr_in a = at(0x08080808, 53); socklen_t l = sizeof a; u32 r = 0; if (!connect(s, (sockaddr *)&a, l) && !getsockname(s, (sockaddr *)&a, &l)) r = ntohl(a.sin_addr.s_addr); close(s); return r;
#endif
}
bool ready(int s, bool wr, int wait) { fd_set f; FD_ZERO(&f); FD_SET(s, &f); timeval w = {wait / 1000, wait % 1000 * 1000}; return select(s + 1, wr ? nullptr : &f, wr ? &f : nullptr, nullptr, &w) > 0; }
std::string http(const sockaddr_in &a, const std::string &ask) {
    std::string r; int s = socket(AF_INET, SOCK_STREAM, 0); if (s < 0) return r; fcntl(s, F_SETFL, O_NONBLOCK); connect(s, (const sockaddr *)&a, sizeof a); if (ready(s, true, 2000)) { size_t at_ = 0; while (at_ < ask.size() && ready(s, true, 2000)) { int n = (int)send(s, ask.data() + at_, ask.size() - at_, 0); if (n <= 0) break; at_ += n; } static char b[2048]; while (at_ == ask.size() && r.size() < 200000 && ready(s, false, 2500)) { int n = (int)recv(s, b, sizeof b, 0); if (n <= 0) break; r.append(b, n); } } close(s); return r;
}
std::string between(const std::string &s, const std::string &a, const std::string &b, size_t from = 0) { size_t i = s.find(a, from); if (i == std::string::npos) return ""; i += a.size(); size_t e = s.find(b, i); return e == std::string::npos ? "" : s.substr(i, e - i); }
std::string lower(std::string s) { for (char &c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
bool place_of(const std::string &url, sockaddr_in *a, std::string *path) { if (lower(url.substr(0, 7)) != "http://") return false; size_t e = url.find('/', 7); std::string h = url.substr(7, e == std::string::npos ? e : e - 7); *path = e == std::string::npos ? "/" : url.substr(e); int port = 80; size_t c = h.find(':'); if (c != std::string::npos) port = atoi(h.c_str() + c + 1), h = h.substr(0, c); in_addr i; if (inet_pton(AF_INET, h.c_str(), &i) != 1) return false; *a = at(ntohl(i.s_addr), port); return true; }
std::string dots(u32 ip) { char b[20]; snprintf(b, sizeof b, "%u.%u.%u.%u", ip >> 24, ip >> 16 & 255, ip >> 8 & 255, ip & 255); return b; }
int upnp(u32 me, int port, u32 outside) {      // the port outside, or 0
    u32 gate = (me & ~255u) | 1; int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return 0; int one = 1; setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char *)&one, sizeof one); fcntl(s, F_SETFL, O_NONBLOCK); sockaddr_in any = at(INADDR_ANY, 0); bind(s, (sockaddr *)&any, sizeof any);
    static const char *const st[] = {"urn:schemas-upnp-org:device:InternetGatewayDevice:1", "urn:schemas-upnp-org:service:WANIPConnection:1", "upnp:rootdevice"}; std::vector<std::string> where; sockaddr_in to[3] = {at(0xeffffffa, 1900), at(gate, 1900), at(INADDR_BROADCAST, 1900)};
    for (int k = 0; k < 2; k++) { for (auto t : st) for (auto &a : to) { std::string m = std::string("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: ") + t + "\r\n\r\n"; sendto(s, m.data(), m.size(), 0, (sockaddr *)&a, sizeof a); } u32 t0 = ms(); while (ms() - t0 < 1500 && ready(s, false, 300)) { char b[1600]; int n = (int)recv(s, b, sizeof b - 1, 0); if (n <= 0) continue; std::string r(b, n), l = lower(r); size_t i = l.find("location:"); if (i == std::string::npos) continue; std::string u = r.substr(i + 9, r.find('\r', i) - i - 9); while (!u.empty() && u[0] == ' ') u.erase(0, 1); if (std::find(where.begin(), where.end(), u) == where.end() && where.size() < 6) where.push_back(u); } if (!where.empty()) break; }
    close(s); for (auto &u : where) { sockaddr_in a; std::string path; if (!place_of(u, &a, &path)) continue; u32 h = ntohl(a.sin_addr.s_addr); if ((h ^ me) >> 16) continue; std::string host = dots(h) + ":" + std::to_string(ntohs(a.sin_port)), d = http(a, "GET " + path + " HTTP/1.1\r\nHost: " + host + "\r\nConnection: close\r\n\r\n");
        for (const char *kind : {"WANIPConnection:1", "WANIPConnection:2", "WANPPPConnection:1"}) { std::string type = std::string("urn:schemas-upnp-org:service:") + kind; size_t i = d.find(type); if (i == std::string::npos) continue; size_t e = d.find("</service>", i); std::string c = between(d.substr(0, e), "<controlURL>", "</controlURL>", i); if (c.empty()) continue; sockaddr_in ca = a; std::string cp = c; if (c.find("://") != std::string::npos) { if (!place_of(c, &ca, &cp)) continue; } else if (c[0] != '/') cp = "/" + c;
            auto call = [&](const char *act, const std::string &args) { std::string b = std::string("<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:") + act + " xmlns:u=\"" + type + "\">" + args + "</u:" + act + "></s:Body></s:Envelope>\r\n"; return http(ca, "POST " + cp + " HTTP/1.1\r\nHost: " + host + "\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"" + type + "#" + act + "\"\r\nContent-Length: " + std::to_string(b.size()) + "\r\nConnection: close\r\n\r\n" + b); };
            std::string x = between(call("GetExternalIPAddress", ""), "<NewExternalIPAddress>", "<"); LOG("online: a router answers%s", x == dots(outside) ? "" : ", but is not itself on the internet"); if (x != dots(outside)) continue;
            for (int k = 0; k < 4; k++) for (const char *lease : {"14400", "0"}) { int ext = port + k * 7; std::string r = call("AddPortMapping", "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + std::to_string(ext) + "</NewExternalPort><NewProtocol>UDP</NewProtocol><NewInternalPort>" + std::to_string(port) + "</NewInternalPort><NewInternalClient>" + dots(me) + "</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>GTA VCS</NewPortMappingDescription><NewLeaseDuration>" + lease + "</NewLeaseDuration>"); if (r.find("AddPortMappingResponse") != std::string::npos) return ext; } } }
    return 0;
}
int natpmp(u32 me, int port, u32 outside) {
    int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return 0; fcntl(s, F_SETFL, O_NONBLOCK); sockaddr_in g = at((me & ~255u) | 1, 5351); int r = 0; bool real = false; u8 q[12] = {0, 1, 0, 0, (u8)(port >> 8), (u8)port, (u8)(port >> 8), (u8)port, 0, 0, 0x38, 0x40}, ask[2] = {0, 0};
    for (int k = 0; k < 3 && !r; k++) { sendto(s, (char *)ask, 2, 0, (sockaddr *)&g, sizeof g); sendto(s, (char *)q, 12, 0, (sockaddr *)&g, sizeof g); while (ready(s, false, 300)) { u8 b[64]; int n = (int)recv(s, (char *)b, sizeof b, 0); if (n <= 0) break; if (n >= 12 && b[1] == 128 && !b[2] && !b[3]) real = ((u32)b[8] << 24 | b[9] << 16 | b[10] << 8 | b[11]) == outside; if (n >= 16 && b[1] == 129 && !b[2] && !b[3]) r = b[10] << 8 | b[11]; } } close(s); return real ? r : 0;
}
void *look(void *arg) {      // once for each room: how we are seen, and whether the router will let people in
    plat_thread_started("online", 0); u32 gen = (u32)(uintptr_t)arg; std::vector<sockaddr_in> v; struct { const char *n, *p; } k[] = {{"stun.l.google.com", "19302"}, {"stun.cloudflare.com", "3478"}, {"stun1.l.google.com", "19302"}};
#ifndef __XSDK__
    if (const char *e = getenv("STUN")) { v.push_back(at(INADDR_LOOPBACK, atoi(e))); } else
#endif
    for (auto &q : k) { addrinfo h = {}, *r = nullptr; h.ai_family = AF_INET; h.ai_socktype = SOCK_DGRAM; if (!getaddrinfo(q.n, q.p, &h, &r) && r) { v.push_back(*(sockaddr_in *)r->ai_addr); freeaddrinfo(r); } if (v.size() >= 2) break; }
    { Hold l; if (gen != g_gen) return nullptr; g_stun = v; g_ask = 0; } LOG("online: %u to ask how we are seen", (u32)v.size()); u32 ip = 0; for (int i = 0; i < 120 && !ip; i++) { plat_sleep(50); Hold l; if (gen != g_gen) return nullptr; ip = g_ip; } if (!ip) { Hold l; if (gen == g_gen && g_st != NET_IN) g_st = NET_BAD; return nullptr; }
    { Hold l; if (gen != g_gen) return nullptr; if (g_host) g_st = NET_OPEN; } u32 me = own_ip(); int port = wire_port(), ext = me ? natpmp(me, port, ip) : 0; if (!ext && me) ext = upnp(me, port, ip); Hold l; if (gen != g_gen) return nullptr; if (ext || me == ip) g_ext = ext ? ext : port, g_open = 1; else g_open = 2; LOG("online: %s", g_open == 1 ? "anyone may come in" : "the router stays shut"); return nullptr;
}
void begin(bool host) { if (!wire_start()) { g_st = NET_BAD; return; } Hold l; g_gen++; g_host = host; g_st = host ? NET_LOOK : NET_CALL; g_open = 0; g_ip = g_ext = g_rtt = g_beat = g_ask = g_heardhub = 0; g_far.clear(); g_call.clear(); g_stun.clear(); g_seen.clear(); g_again_.clear(); g_got.clear(); g_since = ms(); for (u8 &c : g_id) c = rnd(); pthread_t t; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 256 << 10); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); pthread_create(&t, &a, look, (void *)(uintptr_t)g_gen); }
u8 g_num;
}
void online_host() { g_num = rnd(); g_key = key16(g_num); begin(true); }
bool online_code(const std::string &c) { u32 ip; u16 p; u8 k; return code_to(c, &ip, &p, &k); }
bool online_join(const std::string &c) { u32 ip; u16 p; u8 k; if (!code_to(c, &ip, &p, &k)) return false; g_num = k; g_key = key16(k); begin(false); Hold l; g_hub = at(ip, p); return true; }
bool online_add(const std::string &c) { u32 ip; u16 p; u8 k; if (!code_to(c, &ip, &p, &k)) return false; Hold l; g_call.push_back({at(ip, p), ms() + 90000}); if (g_call.size() > 6) g_call.erase(g_call.begin()); return true; }
void online_stop() { if (!g_st) return; Hold l; g_gen++; g_st = NET_OFF; g_far.clear(); g_call.clear(); }
Net_ online_state() { Net_ n; if (!g_st) return n; Hold l; n.st = g_st; n.host = g_host; n.port = g_open; n.since = ms() - g_since; n.rtt = g_rtt; n.seen = g_far.size(); if (g_ip && g_ext) n.code = code_of(g_ip, g_ext, g_num); return n; }
int online_mode() { return g_st >= NET_LOOK && g_st <= NET_IN ? g_host ? 1 : 2 : 0; }
u32 online_wait() { return g_st ? std::max(60u, std::min(700u, g_rtt * 2 + 40)) : 50; }
void online_send(const u8 *to, const u8 *p, u32 n) {
    if (!g_host) { if (g_st == NET_IN) env(wire_mac(), to, p, n, g_hub, ++g_seq); return; } bool all = to[0] == 255; ++g_seq; for (auto &f : g_far) if (all || !memcmp(f.first.data(), to, 6)) env(wire_mac(), to, p, n, f.second.a, g_seq);
}
int online_take(const u8 *p, int n, const sockaddr_in &a, const u8 **in, int *len) {      // 0 not one of these, 1 done with it, 2 there is a packet of the room inside
    if (n >= 20 && p[0] == 1 && p[1] == 1 && !memcmp(p + 4, "\x21\x12\xa4\x42", 4)) { if (g_st) stun_in(p, n, a); return 1; } if (n < 17 || memcmp(p, "VCS", 3) || (p[3] != 'O' && p[3] != 'K' && p[3] != 'k')) return 0; int m = online_mode(); if (!m || (p[4] << 8 | p[5]) != g_key || !memcmp(p + 6, wire_mac(), 6)) return 1; Mac f; memcpy(f.data(), p + 6, 6); u32 t = ms();
    if (p[3] != 'O') {
        if (p[16] == (u8)g_host) return 1; if (g_host) { auto i = g_far.find(f); if (i == g_far.end()) { if (g_far.size() >= 7) return 1; LOG("online: someone comes in"); } g_far[f] = {a, t}; } else { if (g_st != NET_IN) LOG("online: in"); g_hub = a; g_heardhub = t; if (g_st != NET_OFF) g_st = NET_IN; }
        u32 w = (u32)p[12] << 24 | p[13] << 16 | p[14] << 8 | p[15]; if (p[3] == 'K') knock(a, 'k', w); else { u32 r = t - w; if (r < 5000) g_rtt = g_rtt ? (g_rtt * 7 + r) / 8 : r; } return 1; }
    if (n < HEAD + 6) return 1; const u8 *to = p + 12; if (g_host) { auto i = g_far.find(f); if (i == g_far.end()) return 1; i->second = {a, t}; if (!first(f, p[18] << 8 | p[19])) return 1; for (auto &o : g_far) if (o.first != f && (to[0] == 255 || !memcmp(o.first.data(), to, 6))) wire_send(p, n, o.second.a); } else if (same(a, g_hub)) { g_heardhub = t; if (!first(f, p[18] << 8 | p[19])) return 1; } else return 1;
    if (to[0] != 255 && memcmp(to, wire_mac(), 6)) return 1; if (memcmp(p + HEAD + 5, p + 6, 6)) return 1; *in = p + HEAD; *len = n - HEAD; return 2;
}
void online_step(u32 t) {
    if (!g_st) return; for (size_t i = 0; i < g_again_.size();) if ((s32)(t - g_again_[i].due) >= 0) { wire_send(g_again_[i].b.data(), g_again_[i].b.size(), g_again_[i].a); g_again_.erase(g_again_.begin() + i); } else i++; if (!g_stun.empty() && t - g_ask > (g_ip ? 15000u : 700u)) g_ask = t, stun(); if (t - g_beat < 300) return; g_beat = t; if (g_host) { for (auto i = g_far.begin(); i != g_far.end();) if (t - i->second.heard > 9000) i = g_far.erase(i); else knock(i->second.a, 'K', t), ++i; for (auto i = g_call.begin(); i != g_call.end();) if ((s32)(i->until - t) < 0) i = g_call.erase(i); else knock(i->a, 'K', t), ++i; }
    else { knock(g_hub, 'K', t); if (g_st != NET_IN) for (int i = 0; i < 2; i++) knock(at(INADDR_BROADCAST, 27085 + i), 'K', t); else if (t - g_heardhub > 9000) LOG("online: the room is gone"), g_st = NET_CALL; }
}
#endif
