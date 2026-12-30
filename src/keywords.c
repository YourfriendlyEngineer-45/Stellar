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

#include "keywords.h"
#include "util.h"
#include <string.h>
#include <stdio.h>
static const char *kK[]={"int","char","double","float",
"long","short","unsigned","signed","void","if","else",
"for","while","return","struct","typedef","static",
"const","break","continue","switch","case","default",
"do","enum","extern","goto","sizeof","union",
"volatile","arena","printf","malloc","free",
"aalloc","astrdup",NULL};
int is_c_keyword(const char *s){
  for(int i=0;kK[i];i++) if(!strcmp(s,kK[i])) return 1;
  return 0;
}
int sanitize_name(char *out, size_t n, const char *in){
  if(is_c_keyword(in)) return snprintf(out,n,"py_%s",in)<0?-1:0;
  return copy_str(out,n,in);
}
