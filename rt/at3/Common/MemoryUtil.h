#pragma once
#include <stdlib.h>
static inline void *AllocateAlignedMemory(size_t n, size_t al) { char *p = (char *)malloc(n + al + sizeof(void *)); if (!p) return nullptr; char *q = (char *)(((uintptr_t)p + sizeof(void *) + al - 1) & ~(uintptr_t)(al - 1)); ((void **)q)[-1] = p; return q; }
static inline void FreeAlignedMemory(void *q) { if (q) free(((void **)q)[-1]); }
