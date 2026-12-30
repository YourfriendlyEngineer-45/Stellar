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
