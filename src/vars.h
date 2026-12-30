#ifndef STELLAR_VARS_H
#define STELLAR_VARS_H
#include "util.h"
typedef struct{char orig[MAX_NAME];char san[MAX_NAME];char type[16];} Var;
typedef struct{char dict[MAX_NAME];char key[MAX_NAME];char type[16];} DictEntry;
typedef struct{Var items[MAX_VARS];int count;DictEntry dicts[128];int dict_count;} VarTable;
void vars_init(VarTable *t);
int vars_set(VarTable *t, const char *orig, const char *type);
const char* vars_type(VarTable *t, const char *orig);
int vars_exists(VarTable *t, const char *orig);
int dict_set(VarTable *t, const char *dict, const char *key, const char *type);
const char* dict_type(VarTable *t, const char *dict, const char *key);
#endif
