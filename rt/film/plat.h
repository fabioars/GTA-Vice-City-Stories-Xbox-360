// What the film player asks of this port.
#pragma once
#include <stdint.h>
#include <stdio.h>
#ifdef __cplusplus
extern "C" {
#endif
void logf_c(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#ifndef LOG
#define LOG(...) logf_c(__VA_ARGS__)
#endif
uint32_t plat_ms(void); void plat_sleep(uint32_t ms); void plat_core(int n); void plat_lock(void); void plat_unlock(void);
#define vfs_open(p, m) fopen(p, m)
int gfx_tex_new(int w, int h, const uint32_t *argb); void gfx_tex_set(int id, int w, int h, const uint32_t *argb); void gfx_tex_free(int id);
uint32_t *gfx_film_mem(int k, int w, int h); void gfx_film_show(int k); void gfx_film_free(int n);      // pictures of a film, written by its own threads where the chip will read them
void gfx_blit(int id, float x, float y, float w, float h, float alpha, int blend);      // in 1280x720 units; id 0: black
#include "film.h"
#ifdef __cplusplus
}
#endif
