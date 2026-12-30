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

#ifndef STELLAR_UTIL_H
#define STELLAR_UTIL_H
#include <stddef.h>
#define MAX_LINE 1024
#define MAX_NAME 64
#define MAX_VARS 256
#define MAX_LINES 512
#define ARENA_SIZE (1024*1024)
#define LIST_CAP 1024
int copy_str(char *dst, size_t n, const char *src);
int copy_nstr(char *dst, size_t n, const char *src, size_t len);
void trim_trailing_space(char *s);
int get_indent(const char *line);
#endif
