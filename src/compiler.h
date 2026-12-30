#ifndef STELLAR_COMPILER_H
#define STELLAR_COMPILER_H
typedef struct{int ok;char err[256];const char *path;int line;} StellarResult;
StellarResult compile_file(const char *in, const char *out);
#endif
