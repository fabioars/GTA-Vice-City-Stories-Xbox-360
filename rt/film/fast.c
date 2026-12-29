/* Films in pieces of half a second (ui/mkfilm.py): several threads take a piece each, so that a large picture sixty times a second is no trouble. */
#include "film.h"
#include "plat.h"
#include "pl_mpeg.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <stdio.h>
#ifdef __ALTIVEC__
#include <altivec.h>
#endif
enum { HANDS = 4, MOST = 60 };
struct Fast { int w, h, frames, segs, ahead, tex; double fps; uint32_t *tab, *first; uint8_t *all; size_t len; const uint8_t *pcm; volatile uint32_t pcmin, segin; FILE *file; pthread_t rd; int rds; volatile uint32_t r0, r1, busy; uint32_t npcm; volatile uint32_t heard; uint32_t *px[MOST]; volatile int is[MOST]; volatile int next, take, stop, begun; uint32_t t0; int shown, late, waited; pthread_t th[HANDS]; int nth; };
static Fast *volatile g_loud; static void *big(size_t n) { void *p = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); return p == MAP_FAILED ? NULL : p; } static void big_free(void *p, size_t n) { if (p) munmap(p, n); }
static uint32_t be(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
void fast_mix(int32_t *acc, int n) { Fast *f = g_loud; if (!f || !f->begun) return; for (int i = 0; i < n && f->heard < f->npcm && f->heard < f->pcmin; i++, f->heard++) { const uint8_t *p = f->pcm + f->heard * 4; acc[i * 2] += (int16_t)(p[0] << 8 | p[1]); acc[i * 2 + 1] += (int16_t)(p[2] << 8 | p[3]); } }
static uint8_t g_clip[1024]; static int g_lum[256], g_rv[256], g_gu[256], g_gv[256], g_bu[256];
static void tables(void) { for (int i = 0; i < 1024; i++) { int v = i - 384; g_clip[i] = v < 0 ? 0 : v > 255 ? 255 : v; } for (int i = 0; i < 256; i++) g_lum[i] = ((i - 16) * 76309) >> 16, g_rv[i] = (104597 * (i - 128)) >> 16, g_gu[i] = (25674 * (i - 128)) >> 16, g_gv[i] = (53278 * (i - 128)) >> 16, g_bu[i] = (132201 * (i - 128)) >> 16; }
static void paint(const Fast *f, plm_frame_t *v, uint32_t *o) {
#ifdef __ALTIVEC__
	if (!(f->w & 31)) {      // straight into the graphics chip's memory, sixteen dots at a time; four bits below the point
		typedef vector signed short S; const S by = {1024 - 32, 992, 992, 992, 992, 992, 992, 992}, bc = {8192, 8192, 8192, 8192, 8192, 8192, 8192, 8192}; const vector unsigned char zero = {0}, full = vec_splat_u8(-1); const vector unsigned short six = vec_splat_u16(6);
		#define T(v, n) vec_sra(v, vec_splat_u16(n))      /* the factors as sums of halves: the console cannot multiply these */
		#define A vec_adds
		#define WIDE(v, w) vec_sub((S)vec_sl((vector unsigned short)(j ? vec_mergel(zero, v) : vec_mergeh(zero, v)), six), w)
		for (int y = 0; y < f->h; y++) { const uint8_t *Y = v->y.data + y * v->y.width, *U = v->cb.data + (y >> 1) * v->cb.width, *V = v->cr.data + (y >> 1) * v->cr.width;
			for (int x = 0; x < f->w; x += 32, o += 32) { vector unsigned char u = vec_ld(x >> 1, U), q = vec_ld(x >> 1, V); for (int k = 0; k < 2; k++) {
				vector unsigned char l = vec_ld(x + k * 16, Y), uu = k ? vec_mergel(u, u) : vec_mergeh(u, u), qq = k ? vec_mergel(q, q) : vec_mergeh(q, q); vector signed short r[2], g[2], b[2];
				for (int j = 0; j < 2; j++) { S a = WIDE(l, by), c = WIDE(uu, bc), d = WIDE(qq, bc); a = A(A(a, T(a, 3)), A(T(a, 5), T(a, 7)));      // 1.164
					r[j] = T(A(a, A(A(d, T(d, 1)), A(A(T(d, 4), T(d, 5)), T(d, 9)))), 6); g[j] = T(vec_subs(vec_subs(a, A(A(T(c, 2), T(c, 3)), A(T(c, 6), T(c, 10)))), A(A(T(d, 1), T(d, 2)), T(d, 4))), 6); b[j] = T(A(a, A(A(c, c), A(T(c, 6), T(c, 9)))), 6); }      // 1.596, 0.392 and 0.813, 2.017
				vector unsigned char R = vec_packsu(r[0], r[1]), G = vec_packsu(g[0], g[1]), B = vec_packsu(b[0], b[1]), ar = vec_mergeh(full, R), gb = vec_mergeh(G, B), ar1 = vec_mergel(full, R), gb1 = vec_mergel(G, B); uint32_t *t = o + k * 16;
				vec_st((vector unsigned int)vec_mergeh((vector unsigned short)ar, (vector unsigned short)gb), 0, t); vec_st((vector unsigned int)vec_mergel((vector unsigned short)ar, (vector unsigned short)gb), 16, t); vec_st((vector unsigned int)vec_mergeh((vector unsigned short)ar1, (vector unsigned short)gb1), 32, t); vec_st((vector unsigned int)vec_mergel((vector unsigned short)ar1, (vector unsigned short)gb1), 48, t); } } }
		#undef T
		#undef A
		#undef WIDE
		return;
	}
#endif
	const uint8_t *C = g_clip + 384; for (int y = 0; y < f->h; y++) { const uint8_t *Y = v->y.data + y * v->y.width, *U = v->cb.data + (y >> 1) * v->cb.width, *V = v->cr.data + (y >> 1) * v->cr.width;
		for (int x = 0; x < f->w; x += 2) { int u = *U++, q = *V++; const uint8_t *R = C + g_rv[q], *G = C - g_gu[u] - g_gv[q], *B = C + g_bu[u]; int a = g_lum[Y[0]], b = g_lum[Y[1]]; Y += 2; *o++ = 0xFF000000u | R[a] << 16 | G[a] << 8 | B[a]; *o++ = 0xFF000000u | R[b] << 16 | G[b] << 8 | B[b]; } }
}
static void *hand(void *v) {
	Fast *f = v; static const int core[HANDS] = {2, 5, 4, 1}; static int who; plat_core(core[__sync_fetch_and_add(&who, 1) % HANDS]);
	while (!f->stop) { int s = __sync_fetch_and_add(&f->take, 1); if (s >= f->segs) break; while ((uint32_t)s >= f->segin && !f->stop) plat_sleep(2); if (f->stop) break; __sync_synchronize(); const uint8_t *e = f->all + 28 + s * 12; uint32_t at = be(e), n = be(e + 4), c = be(e + 8); plm_buffer_t *b = plm_buffer_create_with_memory(f->all + at, n, 0); plm_video_t *d = plm_video_create_with_buffer(b, 1); plm_video_set_no_delay(d, 1);
		for (uint32_t i = 0; i < c && !f->stop; i++) { uint32_t t0 = plat_ms(); plm_frame_t *p = plm_video_decode(d); t0 = plat_ms() - t0; int k = f->first[s] + i; while (k >= f->next + f->ahead - 3 && !f->stop) plat_sleep(2); if (f->stop) break; { uint32_t t1 = plat_ms(); if (p) paint(f, p, f->px[k % f->ahead]); __sync_fetch_and_add(&f->busy, t0 + plat_ms() - t1); } __sync_synchronize(); f->is[k % f->ahead] = k + 1; } plm_video_destroy(d); }
	return NULL;
}
static int part(Fast *f, uint32_t at, uint32_t n) { if (fseek(f->file, at, SEEK_SET)) return 0; while (n && !f->stop) { uint32_t k = n < 1 << 20 ? n : 1 << 20; if (fread(f->all + at, 1, k, f->file) != k) return 0; at += k; n -= k; } return !n; }
static void *reader(void *v) {      // the sound a few seconds ahead, then the pictures that go with it, and so on
	Fast *f = v; plat_core(3); f->r0 = plat_ms(); uint32_t base = f->pcm - f->all; while (!f->stop && (f->pcmin < f->npcm || f->segin < (uint32_t)f->segs)) {
		if (f->pcmin < f->npcm) { uint32_t n = f->npcm - f->pcmin; if (n > 48000 * 4 && f->npcm > 48000 * 12) n = 48000 * 4;      /* a short film's sound all at once */ if (!part(f, base + f->pcmin * 4, n * 4)) break; __sync_synchronize(); f->pcmin += n; }
		while (f->segin < (uint32_t)f->segs && !f->stop && (f->pcmin >= f->npcm || f->first[f->segin] < f->pcmin / 48000. * f->fps)) { const uint8_t *e = f->all + 28 + f->segin * 12; if (!part(f, be(e), be(e + 4))) { LOG("film: cannot be read on"); f->stop = 1; break; } __sync_synchronize(); f->segin++; } }
	f->r1 = plat_ms();
	return NULL;
}
Fast *fast_open(const char *path) {
	FILE *h = fopen(path, "rb"); if (!h) { LOG("no film %s", path); return NULL; } setvbuf(h, NULL, _IONBF, 0); fseek(h, 0, SEEK_END); long n = ftell(h); fseek(h, 0, SEEK_SET); uint8_t *a = n > 28 ? big(n) : NULL; if (!a || fread(a, 1, 28, h) != 28 || memcmp(a, "BXF1", 4) || be(a + 20) > 4000 || 28 + be(a + 20) * 12 + (long)be(a + 24) > n || fread(a + 28, 12, be(a + 20), h) != be(a + 20)) { big_free(a, n); fclose(h); LOG("film %s cannot be read", path); return NULL; }
	Fast *f = calloc(1, sizeof *f); f->all = a; f->len = n; f->file = h; f->w = be(a + 4); f->h = be(a + 8); f->fps = be(a + 12) / 1000.0; f->frames = be(a + 16); f->segs = be(a + 20); f->npcm = be(a + 24) / 4; f->pcm = a + 28 + f->segs * 12; f->first = malloc(f->segs * 4); for (int i = 0, k = 0; i < f->segs; i++) f->first[i] = k, k += be(a + 28 + i * 12 + 8);
	tables(); const int most = n < 20 << 20 ? MOST : 48; while (f->ahead < most && (f->px[f->ahead] = gfx_film_mem(f->ahead, f->w, f->h))) f->ahead++; pthread_attr_t t; pthread_attr_init(&t); pthread_attr_setstacksize(&t, 128 << 10); if (f->ahead >= 8) f->rds = !pthread_create(&f->rd, &t, reader, f); for (int i = 0; i < HANDS && f->rds; i++) if (!pthread_create(&f->th[f->nth], &t, hand, f)) f->nth++; if (!f->nth) { fast_close(f); return NULL; } return f;
}
int fast_tex(Fast *f) {
	int full = f->ahead < f->frames ? f->ahead : f->frames; if (!f->begun) { int k = 0; while (k < full && f->is[k] == k + 1) k++; if ((k < (full < 45 ? full : 45) || (f->segin < (uint32_t)f->segs && f->first[f->segin] < f->fps * 2)) && f->waited++ < 600 && !f->stop) return -1; f->t0 = plat_ms(); g_loud = f; f->begun = 1; }
	int want = (int)((plat_ms() - f->t0) * f->fps / 1000 + .3), k = f->next; if (want >= f->frames) want = f->frames - 1; const int each = f->fps > 50;      /* as many pictures as the screen has: one each time it is drawn, and the clock is only listened to when they are far apart */
	if (!each || want - k > 5) while (k < want && f->is[(k + 1) % f->ahead] == k + 2) k++, f->late++; if (k <= want + (each ? 2 : 0) && k < f->frames && f->is[k % f->ahead] == k + 1) { gfx_film_show(k % f->ahead); f->tex = k % f->ahead + 1; f->shown++; __sync_synchronize(); f->next = k + 1; } return f->tex ? f->tex : -1;
}
int fast_read(Fast *f) { return f->stop || f->segin >= (uint32_t)f->segs; }      /* is all of it in memory? */
int fast_ended(Fast *f) { return f->stop || f->begun && f->next >= f->frames && plat_ms() - f->t0 >= f->frames * 1000 / f->fps; }
int fast_size(Fast *f, int *h) { *h = f->h; return f->w; }
void fast_close(Fast *f) {
	f->stop = 1; for (int i = 0; i < f->nth; i++) pthread_join(f->th[i], NULL); if (f->rds) pthread_join(f->rd, NULL); if (f->file) fclose(f->file); if (f->begun) LOG("film %dx%d: %d pictures in %u ms, %d left out; read in %u ms, %u ms of work on %d", f->w, f->h, f->shown, (unsigned)(plat_ms() - f->t0), f->late, f->r1 ? f->r1 - f->r0 : 0, f->busy, (int)f->take * 12); plat_lock(); if (g_loud == f) g_loud = NULL; plat_unlock(); gfx_film_free(f->ahead); big_free(f->all, f->len); free(f->first); free(f);
}
