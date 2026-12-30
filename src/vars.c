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

#include "vars.h"
#include "keywords.h"
#include <string.h>
void vars_init(VarTable *t){t->count=0; t->dict_count=0;}
int vars_set(VarTable *t, const char *o, const char *ty){
  for(int i=0;i<t->count;i++) if(!strcmp(t->items[i].orig,o)){
    copy_str(t->items[i].type,16,ty); return 0;}
  if(t->count>=MAX_VARS) return -1;
  Var *v=&t->items[t->count++];
  copy_str(v->orig,MAX_NAME,o);
  sanitize_name(v->san,MAX_NAME,o);
  copy_str(v->type,16,ty); return 0;
}
const char* vars_type(VarTable *t, const char *o){
  for(int i=0;i<t->count;i++) if(!strcmp(t->items[i].orig,o)) return t->items[i].type;
  return NULL;
}
int vars_exists(VarTable *t, const char *o){return vars_type(t,o)!=NULL;}
int dict_set(VarTable *t, const char *d, const char *k, const char *ty){
  for(int i=0;i<t->dict_count;i++) if(!strcmp(t->dicts[i].dict,d)&&!strcmp(t->dicts[i].key,k)){
    copy_str(t->dicts[i].type,16,ty); return 0;}
  if(t->dict_count>=128) return -1;
  DictEntry *e=&t->dicts[t->dict_count++];
  copy_str(e->dict,MAX_NAME,d); copy_str(e->key,MAX_NAME,k); copy_str(e->type,16,ty);
  return 0;
}
const char* dict_type(VarTable *t, const char *d, const char *k){
  for(int i=0;i<t->dict_count;i++) if(!strcmp(t->dicts[i].dict,d)&&!strcmp(t->dicts[i].key,k)) return t->dicts[i].type;
  return NULL;
}

const char* dict_values_type(VarTable *t, const char *d){
  int seen_str=0, seen_int=0;
  for(int i=0;i<t->dict_count;i++) if(!strcmp(t->dicts[i].dict,d)){
    if(!strcmp(t->dicts[i].type,"str")) seen_str=1; else seen_int=1;
  }
  if(seen_str&&seen_int) return "mixed";
  if(seen_str) return "str";
  if(seen_int) return "int";
  return NULL;
}
int dict_mask(VarTable *t, const char *d){
  int mask=0, bit=0;
  for(int i=0;i<t->dict_count;i++) if(!strcmp(t->dicts[i].dict,d)){
    if(!strcmp(t->dicts[i].type,"str")) mask|=(1<<bit);
    bit++;
  }
  return mask;
}
