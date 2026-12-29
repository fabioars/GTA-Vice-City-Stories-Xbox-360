// Two programs at a time: the split screen is a second PSP (twin.py) in the same console, joined to the first by the game's own multiplayer.
#include "port.h"
#include <deque>
#include <string.h>
void mix_push(int ch, const s16 *lr, int n, u64); void mix_push2(int ch, const s16 *lr, int n, u64);
int g_split; bool g_twin; volatile int g_lobby;      // 0 the story, 1 the game's room of players, 2 the same with two on one screen
bool b_rt_load(const char *) asm("b__Z7rt_loadPKc"); void b_kernel_start() asm("b__Z12kernel_startv"); void b_letters_open() asm("b__Z12letters_openv");
bool plat_memory(u32 at, u32 end);
void mix_push2(int ch, const s16 *lr, int n, u64 t) { mix_push(ch + 16, lr, n, t); }
bool twin_start() {
    if (g_twin) return true; if (!plat_memory(0x54000000, 0x54200000) || !plat_memory(0x58400000, 0x5b900000)) { LOG("no memory for a second player"); return false; }
    if (!b_rt_load((g_root + "game/image2.bin").c_str())) { LOG("game/image2.bin is missing"); return false; } b_letters_open(); g_twin = true; b_kernel_start(); LOG("a second player's game begins"); return true;
}
// What the two say to each other over the "air" goes from hand to hand
static pthread_mutex_t A = PTHREAD_MUTEX_INITIALIZER; static std::deque<std::vector<u8>> g_air[2];
void air_put(int from, const u8 *p, u32 n) { if (!g_twin) return; Lock l(A); auto &q = g_air[!from]; if (q.size() < 4096) q.emplace_back(p, p + n); }
int air_get(int to, u8 *p, u32 room) { if (!g_twin) return 0; Lock l(A); auto &q = g_air[to]; if (q.empty()) return 0; u32 n = std::min<u32>(room, q.front().size()); memcpy(p, q.front().data(), n); q.pop_front(); return n; }

std::string plat_name(), plat_other_name(); std::string plat_name2() { std::string s = plat_other_name(); return s.empty() ? plat_name().substr(0, 13) + " 2" : s; }      // the second player: by the name of the second profile, if one is signed in

// The game's own loading picture gives way to the port's: who is loading, by the clock
extern volatile bool g_mute; volatile u32 g_loads[2], g_word; void loading_ask(int who) { g_loads[who] = plat_ms() | 1; for (int i = 0; i < 20 && !g_mute; i++) plat_sleep(4); }  void loading_done(int who) { g_loads[who] = 0; }
bool loading_on() { u32 t = plat_ms(); for (auto &x : g_loads) { u32 a = x; if (a && t - a < 60000) return true; } return false; }
