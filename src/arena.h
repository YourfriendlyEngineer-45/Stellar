#ifndef ARENA_H
#define ARENA_H
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
typedef struct { char *base; size_t off; size_t cap; } Arena;
static inline Arena arena_new(size_t cap) {
    Arena a; a.base = malloc(cap); a.off = 0; a.cap = cap; return a;
}
static inline void* aalloc(Arena *a, size_t s){
    s = (s + 7) & ~7;
    if (a->off + s > a->cap) { fprintf(stderr, "arena overflow\n"); exit(1); }
    void *p = a->base + a->off; a->off += s; memset(p, 0, s); return p;
}
static inline size_t arena_save(Arena *a){ return a->off; }
static inline void arena_restore(Arena *a, size_t cp){ a->off = cp; }
static inline void arena_free(Arena *a){ free(a->base); }
#endif
