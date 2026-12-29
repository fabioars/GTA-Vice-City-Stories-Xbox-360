// The mixer behind the PSP's sound channels.
#include "rt.h"
#include <algorithm>
enum { RING = 16384, LATE = 2048 };      // frames; how far behind the game the speakers are
static s32 g_mix[RING][2]; static u64 g_play, g_cur[32]; static pthread_mutex_t M = PTHREAD_MUTEX_INITIALIZER;
void mix_push(int ch, const s16 *lr, int n, u64) {
    Lock l(M); u64 &c = g_cur[ch]; if (c < g_play + 64) c = g_play + LATE; if (c + n > g_play + RING - 1024) c = g_play + LATE; for (int i = 0; i < n; i++, c++) { g_mix[c % RING][0] += lr[i * 2]; g_mix[c % RING][1] += lr[i * 2 + 1]; }
}
void film_add(s32 *acc, int n);
static void *run(void *) {
    plat_thread_started("sound", 0); static s16 b[256 * 2];
    for (;;) { static s32 fa[512]; memset(fa, 0, sizeof fa); film_add(fa, 256); { Lock l(M); for (int i = 0; i < 256; i++, g_play++) { s32 *q = g_mix[g_play % RING]; for (int k = 0; k < 2; k++) b[i * 2 + k] = std::max(-32768, std::min(32767, q[k] + fa[i * 2 + k])), q[k] = 0; } } plat_audio(b, 256, 44100); }
}
void sound_start() { pthread_t t; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 128 << 10); pthread_create(&t, &a, run, nullptr); }
