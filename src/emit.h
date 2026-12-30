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

#ifndef STELLAR_EMIT_H
#define STELLAR_EMIT_H
#include <stdio.h>
#include "vars.h"
typedef struct{FILE *out;VarTable *vars;const char *in_path;int line;char err[256];} Emitter;
void emit_fix_str_cmp(char *expr);
void emit_expand_len_typed(Emitter *e, char *expr);
void emit_fix_str_cmp(char *expr);
void emit_expand_len(char *e, size_t n);
void emit_sanitize_expr(char *e, size_t n);
int emit_simple(Emitter *e, const char *p);
int emit_for(Emitter *e, const char *p, int ind);
int emit_if(Emitter *e, const char *p, int ind);
int emit_while(Emitter *e, const char *p, int ind);
void stellar_struct_add(const char *name);
void stellar_struct_add_field(const char *sname, const char *fname, const char *ftype);
const char *stellar_struct_field_type(const char *sname, const char *fname);
int stellar_is_struct(const char *name);
void stellar_func_set_return(const char *name, const char *type);
const char *stellar_func_return(const char *name);
void stellar_method_add(const char *type, const char *method);
const char *stellar_method_type(const char *method);
void stellar_enum_add(const char *type, const char *variant);
int stellar_is_enum(const char *type);
#endif
