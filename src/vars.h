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
const char* dict_values_type(VarTable *t, const char *dict);
int dict_mask(VarTable *t, const char *dict);
const char* dict_type(VarTable *t, const char *dict, const char *key);
#endif
