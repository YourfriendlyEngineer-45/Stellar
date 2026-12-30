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
