/* The menu's films (MPEG-1): decoded beside the menu, in a thread of their own on the console. */
#include "film.h"
#include "plat.h"
#include "pl_mpeg.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
/* What a film takes goes back to the console afterwards: malloc would keep it, and the city is what goes short. */
static void *big(size_t n) { void *p = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); return p == MAP_FAILED ? NULL : p; }
static void big_free(void *p, size_t n) { if (p) munmap(p, n); }
#ifdef GPU
#define ALONE 1
#else
#define ALONE 1
#endif
enum { RING = 1 << 19, AHEAD = 48, SOME = 12 };              /* the sound of a whole opening; pictures decoded before their time */
typedef struct { uint8_t *y; double t; } Pic;
struct Film { plm_t *p; int w, h, cw, ch, loop, tex, sound, begun, ahead; volatile int all, ended, stop; int waited; uint32_t t0, shown, late; double fps, at; unsigned n; Pic q[AHEAD]; volatile unsigned qr, qw;
	uint32_t *px; uint8_t *file; size_t len; double due; volatile int fresh; pthread_t th, tp; int two; float *ring; volatile uint32_t rr, rw; };
static Film *volatile g_loud;
void film_mix(int32_t *acc, int n, float v) { Film *f = g_loud; if (!f) return; for (int i = 0; i < n && f->rr != f->rw; i++, f->rr++) { uint32_t k = f->rr & (RING - 1); acc[i * 2] += (int32_t)(f->ring[k * 2] * 32000 * v); acc[i * 2 + 1] += (int32_t)(f->ring[k * 2 + 1] * 32000 * v); } }
static void sound(Film *f, double to) {                      /* the sound as far as the pictures, and a little more */
	while (f->sound && f->rw - f->rr < RING - 4096) { if (f->at > to + .5) return; plm_samples_t *s = plm_decode_audio(f->p); if (!s) return; f->at = s->time; for (unsigned i = 0; i < s->count; i++) { uint32_t k = f->rw & (RING - 1); f->ring[k * 2] = s->interleaved[i * 2]; f->ring[k * 2 + 1] = s->interleaved[i * 2 + 1]; __sync_synchronize(); f->rw++; } }
}
static void yuv(const Film *f, const uint8_t *q, uint32_t *o) {
	static uint8_t clip[1024]; static int ready; if (!ready) { for (int i = 0; i < 1024; i++) { int v = i - 384; clip[i] = v < 0 ? 0 : v > 255 ? 255 : v; } ready = 1; } const uint8_t *C = clip + 384; int w = f->w, h = f->h; const uint8_t *cr = q + f->cw * f->ch, *cb = cr + f->cw * f->ch / 4;
	for (int y = 0; y < h; y++) { const uint8_t *Y = q + y * f->cw, *U = cb + (y / 2) * (f->cw / 2), *V = cr + (y / 2) * (f->cw / 2);
		for (int x = 0; x < w; x += 2) { int u = U[x / 2] - 128, v = V[x / 2] - 128, r = (104597 * v) >> 16, g = (25674 * u + 53278 * v) >> 16, b = (132201 * u) >> 16; for (int k = 0; k < 2; k++) { int c = ((Y[x + k] - 16) * 76309) >> 16; *o++ = 0xFF000000u | C[c + r] << 16 | C[c - g] << 8 | C[c + b]; } } }
}
static int decode(Film *f) {                                 /* one picture more, into the row of those waiting */
	if (f->all || f->qw - f->qr >= (unsigned)f->ahead) return 0; plm_frame_t *v = plm_decode_video(f->p);
	if (!v) { if (f->loop && f->n) { plm_rewind(f->p); v = plm_decode_video(f->p); } if (!v) { sound(f, 1e9); f->all = 1; return 0; } }
	Pic *q = &f->q[f->qw % f->ahead]; memcpy(q->y, v->y.data, f->cw * f->ch * 3 / 2); q->t = f->n++ / f->fps; __sync_synchronize(); f->qw++; sound(f, q->t); return 1;      /* its planes lie one after another */
}
static double clock_(const Film *f) { return f->begun ? (plat_ms() - f->t0) / 1000.0 : 0; }
static int paint(Film *f) {                                  /* the next picture's colours, before it is due */
	if (f->fresh) return 0; if (f->qr == f->qw) { if (f->all && clock_(f) >= f->due + 1 / f->fps) f->ended = 1; return 0; } double t = clock_(f);
	while (f->qw - f->qr > 1 && f->q[(f->qr + 1) % f->ahead].t <= t) { f->qr++; f->late++; } Pic *q = &f->q[f->qr % f->ahead]; yuv(f, q->y, f->px); f->due = q->t; __sync_synchronize(); f->qr++; f->fresh = 1; return 1;
}
static void *decoder(void *v) { Film *f = v; plat_core(2); while (!f->stop && !f->all) if (!decode(f)) plat_sleep(2); return NULL; }
static void *painter(void *v) { Film *f = v; plat_core(5); while (!f->stop) if (!paint(f)) plat_sleep(1); return NULL; }
Film *film_open(const char *path, int loop, int sound) {     /* decoding begins; its time runs from the first film_tex */
	FILE *h = vfs_open(path, "rb"); if (!h) { LOG("no film %s", path); return NULL; } plm_t *p = NULL; uint8_t *whole = NULL; size_t len = 0; if (!loop) { setvbuf(h, NULL, _IONBF, 0); fseek(h, 0, SEEK_END); long n = ftell(h); fseek(h, 0, SEEK_SET); uint8_t *b = n > 0 && n < (24 << 20) ? big(n) : NULL; if (b) { if (fread(b, 1, n, h) == (size_t)n) { p = plm_create_with_memory(b, n, 0); whole = b; len = n; fclose(h); } else { big_free(b, n); fseek(h, 0, SEEK_SET); } } }      /* a short one whole, so that it never waits for the disc */
	if (!p) p = plm_create_with_file(h, 1); if (!p) { big_free(whole, len); return NULL; } Film *f = calloc(1, sizeof *f); f->p = p; f->file = whole; f->len = len; f->w = plm_get_width(p); f->h = plm_get_height(p); f->loop = loop; f->fps = plm_get_framerate(p); f->px = big(f->w * f->h * 4 + 4);
	if (!f->w || !f->px || f->fps < 1) { plm_destroy(p); big_free(f->px, f->w * f->h * 4 + 4); big_free(whole, len); free(f); return NULL; } f->cw = (f->w + 15) & ~15; f->ch = (f->h + 15) & ~15; for (int n = loop ? SOME : AHEAD; f->ahead < n; f->ahead++) if (!(f->q[f->ahead].y = big(f->cw * f->ch * 3 / 2))) break; if (f->ahead < 3) { film_close(f); return NULL; }
	plm_set_audio_enabled(p, sound); if (sound && (f->ring = big(RING * 8))) f->sound = 1;
	if (ALONE) { pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 256 << 10); if (!pthread_create(&f->th, &a, decoder, f)) { f->two = 1; if (!pthread_create(&f->tp, &a, painter, f)) f->two = 2; else { f->ended = 1; } } else f->ended = 1; } return f;
}
int film_tex(Film *f) {
	if (!f) return -1; if (!f->begun) { if (ALONE && !f->ended && (!f->fresh || (!f->all && f->qw - f->qr < (f->sound ? 48u : 8u) && f->waited++ < 120))) return -1; f->begun = 1; f->t0 = plat_ms(); if (f->sound) g_loud = f; } if (!ALONE) { while (!f->all && (f->qr == f->qw || f->q[(f->qw - 1) % f->ahead].t <= clock_(f))) if (!decode(f)) break; paint(f); }
	if (f->fresh && clock_(f) + .004 >= f->due) { __sync_synchronize(); if (f->tex) gfx_tex_set(f->tex, f->w, f->h, f->px); else f->tex = gfx_tex_new(f->w, f->h, f->px); f->fresh = 0; f->shown++; } return f->tex;
}
int film_ended(Film *f) { return !f || (f->ended && !f->fresh); }
void film_close(Film *f) {
	if (!f) return; if (f->begun) LOG("film %dx%d: %u pictures in %u ms, %u left out", f->w, f->h, (unsigned)f->shown, (unsigned)(plat_ms() - f->t0), (unsigned)f->late); f->stop = 1; if (f->two > 0) pthread_join(f->th, NULL); if (f->two > 1) pthread_join(f->tp, NULL); plat_lock(); if (g_loud == f) g_loud = NULL; plat_unlock();
	plm_destroy(f->p); if (f->tex) gfx_tex_free(f->tex); for (int i = 0; i < f->ahead; i++) big_free(f->q[i].y, f->cw * f->ch * 3 / 2); big_free(f->px, f->w * f->h * 4 + 4); big_free(f->ring, RING * 8); big_free(f->file, f->len); free(f);
}
int film_size(Film *f, int *h) { *h = f->h; return f->w; }
