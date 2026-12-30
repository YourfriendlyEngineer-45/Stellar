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
