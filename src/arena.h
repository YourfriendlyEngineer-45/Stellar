/*
 * Copyright 2026 Aeron Josh O. Lebrilla
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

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
