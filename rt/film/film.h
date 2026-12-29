#pragma once
#include <stdint.h>
typedef struct Film Film; Film *film_open(const char *path, int loop, int sound); int film_tex(Film *f); int film_ended(Film *f); void film_close(Film *f); void film_mix(int32_t *acc, int n, float v);
typedef struct Fast Fast; Fast *fast_open(const char *path); int fast_tex(Fast *f); int fast_ended(Fast *f); int fast_read(Fast *f); int fast_size(Fast *f, int *h); void fast_close(Fast *f); void fast_mix(int32_t *acc, int n);
