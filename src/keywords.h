#ifndef STELLAR_KEYWORDS_H
#define STELLAR_KEYWORDS_H
#include <stddef.h>
int is_c_keyword(const char *s);
int sanitize_name(char *out, size_t n, const char *in);
#endif
