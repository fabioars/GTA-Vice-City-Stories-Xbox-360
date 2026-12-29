/* pl_mpeg, its pictures shared out: MPEG-1 cuts each into slices (a row of blocks here) that need nothing of one another, so
 * several of the console's processors decode one picture together. */
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat.h"
#define PLM_SLICES
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"
enum { MAXS = 176, HANDS = 3 };
static pthread_mutex_t g_m = PTHREAD_MUTEX_INITIALIZER, g_one = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t g_go = PTHREAD_COND_INITIALIZER, g_end = PTHREAD_COND_INITIALIZER;
static plm_video_t *g_v; static struct { int row; size_t bit; } g_s[MAXS]; static volatile int g_n, g_next, g_busy; static unsigned g_job; static int g_hands = -1;
static void some(plm_video_t *from) {                        /* slices until none is left, on a copy of the decoder and of its place */
	plm_video_t v = *from; plm_buffer_t b = *from->buffer; b.load_callback = NULL; b.discard_read_bytes = FALSE; b.total_size = 0; v.buffer = &b;
	for (;;) { int i = __sync_fetch_and_add(&g_next, 1); if (i >= g_n) return; b.bit_index = g_s[i].bit; plm_video_decode_slice(&v, g_s[i].row); }
}
static void *hand(void *a) {
	static const int on[HANDS] = {3, 5, 1}; plat_core(on[(intptr_t)a]); unsigned seen = 0;
	for (;;) { pthread_mutex_lock(&g_m); while (g_job == seen) pthread_cond_wait(&g_go, &g_m); seen = g_job; plm_video_t *v = g_v; if (v) g_busy++; pthread_mutex_unlock(&g_m); if (!v) continue; some(v); pthread_mutex_lock(&g_m); if (!--g_busy) pthread_cond_signal(&g_end); pthread_mutex_unlock(&g_m); }
	return NULL;
}
static int plm_slices(plm_video_t *v) {
	plm_buffer_t *b = v->buffer; const uint8_t *p = b->bytes; size_t at = b->bit_index >> 3, end = b->length; int n = 0, code = v->start_code;
	pthread_mutex_lock(&g_one);                              /* one film at a time */
	if (g_hands < 0) { g_hands = 0; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 128 << 10); for (int i = 0; i < HANDS; i++) { pthread_t t; if (!pthread_create(&t, &a, hand, (void *)(intptr_t)i)) { pthread_detach(t); g_hands++; } } }
	while (PLM_START_IS_SLICE(code) && n < MAXS) {
		g_s[n].row = code & 255; g_s[n++].bit = at << 3; code = -1;
		for (; at + 3 < end; at++) { if (p[at + 2] > 1) at += 2; else if (!p[at] && !p[at + 1] && p[at + 2] == 1) { code = p[at + 3]; break; } } if (code < 0) { at = end; break; } if (PLM_START_IS_SLICE(code)) at += 4;
	}
	if (!g_hands || n < 2 || n == MAXS) { pthread_mutex_unlock(&g_one); return FALSE; }
	pthread_mutex_lock(&g_m); g_n = n; g_next = 0; g_v = v; g_job++; pthread_cond_broadcast(&g_go); pthread_mutex_unlock(&g_m);
	some(v); pthread_mutex_lock(&g_m); g_v = NULL; while (g_busy) pthread_cond_wait(&g_end, &g_m); pthread_mutex_unlock(&g_m);
	b->bit_index = at << 3; v->macroblock_address = v->mb_size - 1; pthread_mutex_unlock(&g_one); return TRUE;
}
