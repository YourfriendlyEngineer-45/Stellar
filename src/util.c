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

#include "util.h"
#include <string.h>
int copy_str(char *dst, size_t n, const char *src){
  if(!dst||!src||n==0) return -1;
  size_t l=strlen(src);
  if(l>=n) return -1;
  memcpy(dst,src,l+1); return 0;
}
int copy_nstr(char *dst, size_t n, const char *src, size_t len){
  if(!dst||!src||n==0) return -1;
  if(len>=n) return -1;
  memcpy(dst,src,len); dst[len]=0; return 0;
}
void trim_trailing_space(char *s){
  size_t l=strlen(s);
  while(l>0&&(s[l-1]==' '||s[l-1]=='\t')){s[l-1]=0;l--;}
}
int get_indent(const char *line){
  int n=0; while(line[n]==' '||line[n]=='\t') n++; return n;
}
