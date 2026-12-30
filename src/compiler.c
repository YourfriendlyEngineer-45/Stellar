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

#define _POSIX_C_SOURCE 200809L
#include "compiler.h"
#include "emit.h"
#include "keywords.h"
#include "util.h"
#include <stdio.h>
#include <string.h>

static StellarResult make_err(const char *msg, const char *path, int line){
  StellarResult r; r.ok=0; r.path=path; r.line=line;
  copy_str(r.err, sizeof(r.err), msg);
  return r;
}
static StellarResult make_ok(void){
  StellarResult r; r.ok=1; r.err[0]=0; r.path=0; r.line=0;
  return r;
}
typedef struct{char name[MAX_NAME];int indent;int kind;} Scope;
enum{K_ARENA=0,K_TRY=1,K_IF=2,K_ELSE=3,K_FOR=4,K_WHILE=5,K_MATCH=6};
typedef struct{Scope scopes[32];int depth;VarTable vars;Emitter emit;} Ctx;
static void close_scopes(Ctx *c, int indent){
  while(c->depth>0 && indent<=c->scopes[c->depth-1].indent){
    c->depth--; int k=c->scopes[c->depth].kind;
    if(k==K_MATCH) fprintf(c->emit.out,"  break;\n");
    if(k==K_TRY) fprintf(c->emit.out,"  __end_%s:;\n",c->scopes[c->depth].name);
    else if(k==K_ARENA){fprintf(c->emit.out,"  arena.off = __cp_%s;\n",c->scopes[c->depth].name);fprintf(c->emit.out,"  }\n");}
    else fprintf(c->emit.out,"  }\n");
  }
}
static void push_scope(Ctx *c, const char *n, int ind, int k){
  copy_str(c->scopes[c->depth].name,MAX_NAME,n);
  c->scopes[c->depth].indent=ind; c->scopes[c->depth].kind=k; c->depth++;
}
static StellarResult emit_func(Ctx *c, char lines[][MAX_LINE], int n, int start, int ind){
  char *p=lines[start]+get_indent(lines[start]);
  char raw[MAX_NAME]={0}, params[256]={0};
  char *lp=strchr(p,'('); char *rp=strchr(p,')');
  if(!lp||!rp) return make_err("bad def",0,0);
  copy_nstr(raw,sizeof(raw),p+4,(size_t)(lp-(p+4)));
  copy_nstr(params,sizeof(params),lp+1,(size_t)(rp-lp-1));
  char fname[MAX_NAME]; sanitize_name(fname,sizeof(fname),raw);
  char method_type[64]={0}, method_name[64]={0}; int is_method=0;
  { char *dot=strchr(raw,'.'); if(dot){ copy_nstr(method_type,sizeof(method_type),raw,(size_t)(dot-raw)); copy_str(method_name,sizeof(method_name),dot+1); stellar_method_add(method_type,method_name); is_method=1; for(int q=0;fname[q];q++) if(fname[q]=='.') fname[q]='_'; } }
  char cp[512]={0};
  if(!strlen(params)) copy_str(cp,sizeof(cp),"void");
  else {
    char tmp[256]; copy_str(tmp,sizeof(tmp),params);
    char *sv=NULL; char *tok=strtok_r(tmp,",",&sv); int first=1;
    while(tok){while(*tok==' ')tok++; trim_trailing_space(tok);
      char ps[MAX_NAME]; sanitize_name(ps,sizeof(ps),tok);
      char ptype[64]={0}; char *pc=strchr(tok,':'); if(pc){ const char *a2=pc+1; while(*a2==' ') a2++; sscanf(a2,"%63s",ptype); copy_nstr(ps,sizeof(ps),tok,(size_t)(pc-tok)); trim_trailing_space(ps); sanitize_name(ps,sizeof(ps),ps); }
      if(!first) strncat(cp,", ",sizeof(cp)-strlen(cp)-1);
      if(is_method && !strcmp(ps,"self")){ strncat(cp,method_type,sizeof(cp)-strlen(cp)-1); strncat(cp," *",sizeof(cp)-strlen(cp)-1); }
      else if(ptype[0] && stellar_is_struct(ptype)){ strncat(cp,ptype,sizeof(cp)-strlen(cp)-1); strncat(cp," ",sizeof(cp)-strlen(cp)-1); }
      else if(ptype[0] && !strcmp(ptype,"float")){ strncat(cp,"double ",sizeof(cp)-strlen(cp)-1); }
      else if(ptype[0] && !strcmp(ptype,"str")){ strncat(cp,"char *",sizeof(cp)-strlen(cp)-1); }
      else strncat(cp,"int ",sizeof(cp)-strlen(cp)-1);
      strncat(cp,ps,sizeof(cp)-strlen(cp)-1);
      first=0; tok=strtok_r(NULL,",",&sv);}
  }
  int is_str=0; int is_float=0;
  for(int j=start+1;j<n;j++){if(get_indent(lines[j])<=ind) break;
    char *qq=lines[j]+get_indent(lines[j]);
    if(!strncmp(qq,"return ",7) && strchr(qq+7,'.') && strchr(qq+7,'*')==NULL) { /* fallthrough, checked below */ }
    if(!strncmp(qq,"return ",7)){ char *rp=qq+7; int has_dot=0, has_digit=0; for(int k=0;rp[k];k++){ if(rp[k]=='.') has_dot=1; if(rp[k]>='0'&&rp[k]<='9') has_digit=1; } if(has_dot&&has_digit) is_float=1; }
    char *q=lines[j]+get_indent(lines[j]);
    if(!strncmp(q,"return ",7)&&q[7]=='"') is_str=1;}
  int has_ret=0; for(int j=start+1;j<n;j++){ if(get_indent(lines[j])<=ind) break; char *qq=lines[j]+get_indent(lines[j]); if(!strncmp(qq,"return",6)) has_ret=1; }
  fprintf(c->emit.out,"%s fn_%s(%s){\n",!has_ret?"void":(is_str?"char*":(is_float?"double":"int")),fname,cp);
  stellar_func_set_return(fname, !has_ret?"void":(is_str?"str":(is_float?"float":"int")));
  vars_init(&c->vars);
  if(strcmp(cp,"void")){char t2[512]; copy_str(t2,sizeof(t2),cp);
    char *sv=NULL; char *t=strtok_r(t2,",",&sv);
    while(t){while(*t==' ')t++; if(strstr(t,"*self")){ vars_set(&c->vars,"self",method_type); t=strtok_r(NULL,",",&sv); continue; } if(!strncmp(t,"double ",7)) vars_set(&c->vars,t+7,"float"); else if(!strncmp(t,"char *",6)) vars_set(&c->vars,t+6,"str"); else if(!strncmp(t,"int ",4)) vars_set(&c->vars,t+4,"int"); else { char tn[64]={0}; sscanf(t,"%63s",tn); char *sp=strchr(t,' '); if(sp){ while(*sp==' ') sp++; vars_set(&c->vars,sp,tn); } } t=strtok_r(NULL,",",&sv);}}
  c->depth=0;
  for(int j=start+1;j<n;j++){
    int ind2=get_indent(lines[j]); if(ind2<=ind) break;
    char *q=lines[j]+ind2; char *nl=strchr(q,'\n'); if(nl) *nl=0;
    if(!*q||*q=='#') continue;
    c->emit.line=j+1; close_scopes(c,ind2);
    if(!strncmp(q,"elif ",5)){ char eb[MAX_LINE]; copy_str(eb,sizeof(eb),q+5); char *cc=strrchr(eb,':'); if(cc) *cc=0; emit_sanitize_expr(eb,sizeof(eb)); emit_expand_len_typed(&c->emit,eb); emit_fix_str_cmp(eb); fprintf(c->emit.out,"  } else if (%s) {\n",eb); push_scope(c,"if",ind2,K_IF); continue; }
    if(!strcmp(q,"else:")){fprintf(c->emit.out,"  else {\n");push_scope(c,"else",ind2,K_ELSE);continue;}
    if(!strncmp(q,"match ",6)){ char mb[MAX_LINE]; copy_str(mb,sizeof(mb),q+6); char *cc=strrchr(mb,':'); if(cc) *cc=0; emit_sanitize_expr(mb,sizeof(mb)); fprintf(c->emit.out,"  switch (%s) {\n",mb); push_scope(c,"match",ind2,K_MATCH); continue; }
    if(!strncmp(q,"case ",5)){ fprintf(c->emit.out,"  break;\n"); char cb[MAX_LINE]; copy_str(cb,sizeof(cb),q+5); char *cc2=strrchr(cb,':'); if(cc2) *cc2=0; if(!strcmp(cb,"_")) fprintf(c->emit.out,"  default:\n"); else { emit_sanitize_expr(cb,sizeof(cb)); emit_fix_str_cmp(cb); fprintf(c->emit.out,"  case %s:\n",cb); } continue; }
    if(!strncmp(q,"if ",3)){if(emit_if(&c->emit,q,ind2)) push_scope(c,"if",ind2,K_IF);continue;}
    if(!strncmp(q,"for ",4)){if(emit_for(&c->emit,q,ind2)) push_scope(c,"for",ind2,K_FOR);continue;}
    if(!strncmp(q,"while ",6)){if(emit_while(&c->emit,q,ind2)) push_scope(c,"while",ind2,K_WHILE);continue;}
    if(!strcmp(q,"fail")){for(int k=c->depth-1;k>=0;k--) if(c->scopes[k].kind==K_TRY){
      fprintf(c->emit.out,"  arena.off = __cp_%s;\n",c->scopes[k].name);
      fprintf(c->emit.out,"  goto __end_%s;\n",c->scopes[k].name); break;} continue;}
    if(emit_simple(&c->emit,q)!=0) return make_err("",0,0);
    if(c->emit.err[0]) return make_err("",0,0);
  }
  close_scopes(c,-1); fprintf(c->emit.out,"}\n");
  return make_ok();
}
StellarResult compile_file(const char *in_path, const char *out_path){
  FILE *in=fopen(in_path,"r");
  if(!in) return make_err("cannot open input",in_path,0);
  char lines[MAX_LINES][MAX_LINE]; int nlines=0;
  while(nlines<MAX_LINES && fgets(lines[nlines],sizeof(lines[0]),in)) nlines++;
  fclose(in);
  // Imports: collect first, then prepend once - never re-scan
  char mods[8][MAX_NAME]; int mod_cnt=0;
  for(int ii=0;ii<nlines;ii++){
    char *pp=lines[ii]+get_indent(lines[ii]);
    if(!strncmp(pp,"import ",7) && mod_cnt<8){
      sscanf(pp+7,"%63s",mods[mod_cnt++]);
      lines[ii][0]=0; // blank import line so it never re-triggers
    }
  }
  for(int m=0;m<mod_cnt;m++){
    char ipath[256]; snprintf(ipath,sizeof(ipath),"stdlib/%.32s.stellar",mods[m]);
    FILE *im=fopen(ipath,"r");
    if(!im){ char msg[128]; snprintf(msg,sizeof(msg),"cannot find module %.32s",mods[m]); return make_err(msg,in_path,0); }
    char ilines[128][MAX_LINE]; int icnt=0;
    while(icnt<128 && fgets(ilines[icnt],sizeof(ilines[0]),im)) icnt++;
    fclose(im);
    for(int k=nlines-1;k>=0;k--) if(k+icnt<MAX_LINES) copy_str(lines[k+icnt],MAX_LINE,lines[k]);
    for(int k=0;k<icnt;k++) copy_str(lines[k],MAX_LINE,ilines[k]);
    nlines+=icnt;
  }
  FILE *out=fopen(out_path,"w");
  if(!out) return make_err("cannot open output",out_path,0);
  fprintf(out,"#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n");
  fprintf(out,"typedef struct { char *base; size_t off; size_t cap; } Arena;\nArena arena;\n");
  fprintf(out,"static __attribute__((unused)) void* aalloc(Arena *a, size_t s){ s=(s+7)&~7; void *p=a->base+a->off; a->off+=s; memset(p,0,s); return p; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_str_find(const char *s, const char *sub){ const char *f=strstr(s,sub); return f?(int)(f-s):-1; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_str_startswith(const char *s, const char *p){ size_t n=strlen(p); return strncmp(s,p,n)==0; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_str_endswith(const char *s, const char *suf){ size_t n=strlen(s), m=strlen(suf); if(m>n) return 0; return strcmp(s+n-m,suf)==0; }\n");
  fprintf(out,"static __attribute__((unused)) char* stellar_str_strip(Arena *a, const char *s){ while(*s==' '||*s=='\\t'||*s=='\\n'||*s=='\\r') s++; size_t n=strlen(s); while(n>0&&(s[n-1]==' '||s[n-1]=='\\t'||s[n-1]=='\\n'||s[n-1]=='\\r')) n--; char *q=aalloc(a,n+1); memcpy(q,s,n); q[n]=0; return q; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_str_count(const char *s, const char *sub){ if(!*sub) return 0; int c=0; const char *p=s; size_t m=strlen(sub); while((p=strstr(p,sub))){ c++; p+=m; } return c; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_int_count(int *a, int n, int v){ int c=0; for(int i=0;i<n;i++) if(a[i]==v) c++; return c; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_int_index(int *a, int n, int v){ for(int i=0;i<n;i++) if(a[i]==v) return i; return -1; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_str_list_count(char **a, int n, const char *v){ int c=0; for(int i=0;i<n;i++) if(!strcmp(a[i],v)) c++; return c; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_str_list_index(char **a, int n, const char *v){ for(int i=0;i<n;i++) if(!strcmp(a[i],v)) return i; return -1; }\n");
  fprintf(out,"static __attribute__((unused)) void stellar_int_sort(int *a, int n){ for(int i=0;i<n;i++) for(int j=i+1;j<n;j++) if(a[j]<a[i]){ int t=a[i]; a[i]=a[j]; a[j]=t; } }\n");
  fprintf(out,"static __attribute__((unused)) void stellar_int_reverse(int *a, int n){ for(int i=0;i<n/2;i++){ int t=a[i]; a[i]=a[n-1-i]; a[n-1-i]=t; } }\n");
  fprintf(out,"static __attribute__((unused)) void stellar_str_list_sort(char **a, int n){ for(int i=0;i<n;i++) for(int j=i+1;j<n;j++) if(strcmp(a[j],a[i])<0){ char *t=a[i]; a[i]=a[j]; a[j]=t; } }\n");
  fprintf(out,"static __attribute__((unused)) void stellar_str_list_reverse(char **a, int n){ for(int i=0;i<n/2;i++){ char *t=a[i]; a[i]=a[n-1-i]; a[n-1-i]=t; } }\n");
  fprintf(out,"static __attribute__((unused)) char** stellar_dict_items(Arena *a, char **keys, char **svals, int *ivals, int n, int mask){ char **q=aalloc(a,(size_t)(n>0?n:1)*sizeof(char*)); for(int i=0;i<n;i++){ char *v; if(mask>>i&1) v=svals[i]; else { char *tmp=aalloc(a,32); snprintf(tmp,32,\"%%d\",ivals[i]); v=tmp; } size_t L=strlen(keys[i])+1+strlen(v)+1; char *s=aalloc(a,L); snprintf(s,L,\"%%s=%%s\",keys[i],v); q[i]=s; } return q; }\n");
  fprintf(out,"static __attribute__((unused)) char** stellar_dict_values_mixed(Arena *a, char **svals, int *ivals, int n, int mask){ char **q=aalloc(a,(size_t)(n>0?n:1)*sizeof(char*)); for(int i=0;i<n;i++){ if(mask>>i&1) q[i]=svals[i]; else { char *tmp=aalloc(a,32); snprintf(tmp,32,\"%%d\",ivals[i]); q[i]=tmp; } } return q; }\n");
  fprintf(out,"static __attribute__((unused)) int dict_index(char **keys, int len, const char *k){ for(int i=0;i<len;i++) if(!strcmp(keys[i],k)) return i; return -1; }\n");
  fprintf(out,"static __attribute__((unused)) const char* stellar_dict_get_str(char **keys, char **vals, int n, const char *k, const char *def){ int i=dict_index(keys,n,k); return i>=0?vals[i]:def; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_dict_get_int(char **keys, int *vals, int n, const char *k, int def){ int i=dict_index(keys,n,k); return i>=0?vals[i]:def; }\n");
  fprintf(out,"static __attribute__((unused)) char* astrdup(Arena *a, const char *s){ size_t n=strlen(s)+1; char *p=aalloc(a,n); memcpy(p,s,n); return p; }\n");
  fprintf(out,"static __attribute__((unused)) char* stellar_read_file(const char *path){ FILE *f=fopen(path,\"r\"); if(!f) return astrdup(&arena,\"\"); fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET); if(n<0) n=0; char *b=aalloc(&arena,(size_t)n+1); size_t r=fread(b,1,(size_t)n,f); b[r]=0; fclose(f); return b; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_write_file(const char *path, const char *txt){ FILE *f=fopen(path,\"w\"); if(!f) return 0; fputs(txt,f); fclose(f); return 1; }\n");
  fprintf(out,"static __attribute__((unused)) char* stellar_input(void){ char buf[1024]; if(!fgets(buf,sizeof(buf),stdin)) return astrdup(&arena,\"\"); size_t l=strlen(buf); while(l>0&&(buf[l-1]=='\\n'||buf[l-1]=='\\r')) buf[--l]=0; return astrdup(&arena,buf); }\n");
  fprintf(out,"static __attribute__((unused)) char* astrcat(Arena *a, const char *x, const char *y){ size_t n=strlen(x)+strlen(y)+1; char *p=aalloc(a,n); snprintf(p,n,\"%%s%%s\",x,y); return p; }\n");
  fprintf(out,"static int stellar_split_len=0; static int __attribute__((unused)) stellar_slice_len=0;\n");
  fprintf(out,"static __attribute__((unused)) char* stellar_str_upper(Arena *a, const char *s){ size_t n=strlen(s); char *q=aalloc(a,n+1); for(size_t i=0;i<n;i++){ char c=s[i]; if(c>=97&&c<=122) c-=32; q[i]=c; } q[n]=0; return q; }\n");
  fprintf(out,"static __attribute__((unused)) char* stellar_str_lower(Arena *a, const char *s){ size_t n=strlen(s); char *q=aalloc(a,n+1); for(size_t i=0;i<n;i++){ char c=s[i]; if(c>=65&&c<=90) c+=32; q[i]=c; } q[n]=0; return q; }\n");
  fprintf(out,"static __attribute__((unused)) char* stellar_int_str(Arena *a, int v){ char *q=aalloc(a,32); snprintf(q,32,\"%%d\",v); return q; }\n");
  fprintf(out,"static __attribute__((unused)) char* stellar_float_str(Arena *a, double v){ char *q=aalloc(a,64); snprintf(q,64,\"%%f\",v); return q; }\n");
  fprintf(out,"#define stellar_any_str(a,v) __builtin_choose_expr(__builtin_types_compatible_p(typeof(v),int), stellar_int_str(a,v), __builtin_choose_expr(__builtin_types_compatible_p(typeof(v),double), stellar_float_str(a,v), astrdup(a,v)))\n");
  fprintf(out,"static __attribute__((unused)) char* stellar_str_join(Arena *a, const char *sep, char **parts, int n){ if(n<=0) return astrdup(a,\"\"); size_t tot=1; for(int i=0;i<n;i++) tot+=strlen(parts[i]); tot+=strlen(sep)*(size_t)(n>0?n-1:0); char *q=aalloc(a,tot); q[0]=0; for(int i=0;i<n;i++){ if(i) strcat(q,sep); strcat(q,parts[i]); } return q; }\n");
  fprintf(out,"static __attribute__((unused)) char** stellar_str_split(Arena *a, const char *s, const char *sep){ char **o=aalloc(a,64*sizeof(char*)); int n=0; const char *cur=s; while(1){ const char *f=strstr(cur,sep); if(!f){ o[n++]=astrdup(a,cur); break; } size_t L=(size_t)(f-cur); char *tok=aalloc(a,L+1); memcpy(tok,cur,L); tok[L]=0; o[n++]=tok; cur=f+strlen(sep); if(n>=64) break; } stellar_split_len=n; return o; }\n");
  fprintf(out,"static __attribute__((unused)) char* stellar_str_slice(Arena *a, const char *s, int st, int en){ int n=(int)strlen(s); if(st<0) st=0; if(en<0||en>n) en=n; if(st>en) st=en; int L=en-st; char *q=aalloc(a,(size_t)L+1); memcpy(q,s+st,(size_t)L); q[L]=0; return q; }\n");
  fprintf(out,"static __attribute__((unused)) char* stellar_str_replace(Arena *a, const char *s, const char *old, const char *nw){ const char *f=strstr(s,old); if(!f) return astrdup(a,s); size_t pre=(size_t)(f-s); size_t n=pre+strlen(nw)+strlen(f+strlen(old))+1; char *q=aalloc(a,n); memcpy(q,s,pre); q[pre]=0; strcat(q,nw); strcat(q,f+strlen(old)); return q; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_str_contains(const char *s, const char *sub){ return strstr(s,sub)!=NULL; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_int_contains(int *a, int n, int v){ for(int i=0;i<n;i++) if(a[i]==v) return 1; return 0; }\n");
  fprintf(out,"static __attribute__((unused)) int stellar_str_list_contains(char **a, int n, const char *v){ for(int i=0;i<n;i++) if(!strcmp(a[i],v)) return 1; return 0; }\n");
  fprintf(out,"static __attribute__((unused)) int* stellar_int_slice(Arena *a, int *s, int st, int en, int n, int *outn){ if(st<0) st=0; if(en<0||en>n) en=n; if(st>en) st=en; int L=en-st; int *q=aalloc(a,(size_t)(L>0?L:1)*sizeof(int)); for(int i=0;i<L;i++) q[i]=s[st+i]; *outn=L; return q; }\n");
  fprintf(out,"static __attribute__((unused)) char** stellar_str_list_slice(Arena *a, char **s, int st, int en, int n, int *outn){ if(st<0) st=0; if(en<0||en>n) en=n; if(st>en) st=en; int L=en-st; char **q=aalloc(a,(size_t)(L>0?L:1)*sizeof(char*)); for(int i=0;i<L;i++) q[i]=s[st+i]; *outn=L; return q; }\n");
  // v1.12: enum blocks -> typedef enum
  for(int i=0;i<nlines;i++){
    int ind=get_indent(lines[i]); char *pp=lines[i]+ind; char *nn=strchr(pp,'\n'); if(nn) *nn=0;
    if(!strncmp(pp,"enum ",5)){
      char ename[MAX_NAME]={0}; sscanf(pp+5,"%63[^:]",ename); trim_trailing_space(ename);
      stellar_enum_add(ename,"");
      fprintf(out,"typedef enum {\n");
      int first=1;
      for(int j=i+1;j<nlines;j++){
        int ind2=get_indent(lines[j]); if(ind2<=ind) break;
        char *qq=lines[j]+ind2; char *n2=strchr(qq,'\n'); if(n2) *n2=0;
        if(!*qq) continue;
        char vn[64]={0}; sscanf(qq,"%63s",vn); trim_trailing_space(vn);
        if(!first) fprintf(out,",\n");
        fprintf(out,"  %s_%s",ename,vn); first=0;
      }
      fprintf(out,"\n} %s;\n",ename);
    }
  }
  // v1.9: type blocks -> typedef struct
  for(int i=0;i<nlines;i++){
    int ind=get_indent(lines[i]); char *pp=lines[i]+ind; char *nl=strchr(pp,'\n'); if(nl) *nl=0;
    if(!strncmp(pp,"type ",5)){
      char sname[MAX_NAME]={0}; sscanf(pp+5,"%63[^:]",sname); trim_trailing_space(sname);
      stellar_struct_add(sname);
      fprintf(out,"typedef struct {\n");
      for(int j=i+1;j<nlines;j++){
        int ind2=get_indent(lines[j]); if(ind2<=ind) break;
        char *q=lines[j]+ind2; char *nn=strchr(q,'\n'); if(nn) *nn=0;
        if(!*q) continue;
        char fn[64]={0}, ft[16]={0}; char *cc=strchr(q,':');
        if(!cc) continue;
        copy_nstr(fn,64,q,(size_t)(cc-q)); trim_trailing_space(fn);
        const char *aa=cc+1; while(*aa==' ') aa++; sscanf(aa,"%15s",ft);
        stellar_struct_add_field(sname,fn,ft);
        if(!strcmp(ft,"str")) fprintf(out,"  char *%s;\n",fn);
        else if(!strcmp(ft,"float")) fprintf(out,"  double %s;\n",fn);
        else fprintf(out,"  int %s;\n",fn);
      }
      fprintf(out,"} %s;\n",sname);
    }
  }
  Ctx ctx; ctx.emit.out=out; ctx.emit.vars=&ctx.vars; ctx.emit.in_path=in_path; ctx.emit.line=0; ctx.emit.err[0]=0;
  for(int i=0;i<nlines;i++){
    int ind=get_indent(lines[i]); char *p=lines[i]+ind; char *nl=strchr(p,'\n'); if(nl) *nl=0;
    if(!*p||*p=='#') continue;
    if(!strncmp(p,"def ",4)){
      StellarResult r=emit_func(&ctx,lines,nlines,i,ind);
      if(!r.ok||ctx.emit.err[0]){{ char m[256]; copy_str(m,sizeof(m), ctx.emit.err[0]?ctx.emit.err:"func error"); fclose(out); return make_err(m,in_path,ctx.emit.line); }}
    }
  }
  fprintf(out,"int main(int argc, char **argv){\n  arena.base=malloc(%d); arena.off=0; arena.cap=%d;\n",ARENA_SIZE,ARENA_SIZE);
  fprintf(out,"  char **__attribute__((unused)) argv_list = aalloc(&arena, 1024*sizeof(char*));\n  int __attribute__((unused)) argv_len = argc;\n  for(int __ai=0; __ai<argc; __ai++) argv_list[__ai] = astrdup(&arena, argv[__ai]);\n");
  vars_init(&ctx.vars); vars_set(&ctx.vars,"argv","list_str"); ctx.depth=0; int in_def=0, def_ind=0;
  for(int i=0;i<nlines;i++){
    ctx.emit.line=i+1; int ind=get_indent(lines[i]); char *p=lines[i]+ind; char *nl=strchr(p,'\n'); if(nl) *nl=0;
    if(!*p||*p=='#') continue;
    if(!strncmp(p,"import ",7)) continue;
    if(!strncmp(p,"enum ",5)){in_def=1;def_ind=ind;continue;}
    if(!strncmp(p,"type ",5)){in_def=1;def_ind=ind;continue;}
    if(!strncmp(p,"def ",4)){in_def=1;def_ind=ind;continue;}
    if(in_def){if(ind>def_ind) continue; else in_def=0;}
    if(!strncmp(p,"elif ",5)){
      while(ctx.depth>0 && ind<ctx.scopes[ctx.depth-1].indent){
        ctx.depth--; int k=ctx.scopes[ctx.depth].kind;
        if(k==K_TRY) fprintf(out,"  __end_%s:;\n",ctx.scopes[ctx.depth].name);
        else if(k==K_ARENA){fprintf(out,"  arena.off = __cp_%s;\n",ctx.scopes[ctx.depth].name);fprintf(out,"  }\n");}
        else fprintf(out,"  }\n");
      }
      if(ctx.depth>0&&ctx.scopes[ctx.depth-1].kind==K_IF&&ctx.scopes[ctx.depth-1].indent==ind){
        ctx.depth--; char eb[MAX_LINE]; copy_str(eb,sizeof(eb),p+5); char *cc=strrchr(eb,':'); if(cc) *cc=0;
        emit_sanitize_expr(eb,sizeof(eb)); emit_expand_len_typed(&ctx.emit,eb); emit_fix_str_cmp(eb);
        fprintf(out,"  } else if (%s) {\n",eb); push_scope(&ctx,"if",ind,K_IF); continue;
      }
      fprintf(out,"  else if (%s) {\n",p+5); push_scope(&ctx,"if",ind,K_IF); continue;
    }
    if(!strcmp(p,"else:")){
      while(ctx.depth>0 && ind<ctx.scopes[ctx.depth-1].indent){
        ctx.depth--; int k=ctx.scopes[ctx.depth].kind;
        if(k==K_TRY) fprintf(out,"  __end_%s:;\n",ctx.scopes[ctx.depth].name);
        else if(k==K_ARENA){fprintf(out,"  arena.off = __cp_%s;\n",ctx.scopes[ctx.depth].name);fprintf(out,"  }\n");}
        else fprintf(out,"  }\n");
      }
      if(ctx.depth>0&&ctx.scopes[ctx.depth-1].kind==K_IF&&ctx.scopes[ctx.depth-1].indent==ind){ctx.depth--;fprintf(out,"  } else {\n");push_scope(&ctx,"else",ind,K_ELSE);continue;}
      fprintf(out,"  else {\n");push_scope(&ctx,"else",ind,K_ELSE);continue;
    }
    if(!strncmp(p,"match ",6)){ char mb[MAX_LINE]; copy_str(mb,sizeof(mb),p+6); char *cc=strrchr(mb,':'); if(cc) *cc=0; emit_sanitize_expr(mb,sizeof(mb)); fprintf(out,"  switch (%s) {\n",mb); push_scope(&ctx,"match",ind,K_MATCH); continue; }
    if(!strncmp(p,"case ",5)){
      // close deeper scopes, but NOT the match itself
      while(ctx.depth>0 && ind<ctx.scopes[ctx.depth-1].indent){ ctx.depth--; fprintf(out,"  }\n"); }
      fprintf(out,"  break;\n");
      char cb[MAX_LINE]; copy_str(cb,sizeof(cb),p+5); char *cc2=strrchr(cb,':'); if(cc2) *cc2=0;
      if(!strcmp(cb,"_")) fprintf(out,"  default:\n");
      else { emit_sanitize_expr(cb,sizeof(cb)); emit_fix_str_cmp(cb); fprintf(out,"  case %s:\n",cb); }
      continue;
    }
    close_scopes(&ctx,ind);
    if(!strncmp(p,"if ",3)){if(emit_if(&ctx.emit,p,ind)) push_scope(&ctx,"if",ind,K_IF);continue;}
    if(!strncmp(p,"for ",4)){if(emit_for(&ctx.emit,p,ind)) push_scope(&ctx,"for",ind,K_FOR);continue;}
    if(!strncmp(p,"while ",6)){if(emit_while(&ctx.emit,p,ind)) push_scope(&ctx,"while",ind,K_WHILE);continue;}
    if(!strncmp(p,"try ",4)){char nm[MAX_NAME]={0}; if(sscanf(p,"try arena %63[^:]",nm)==1||sscanf(p,"try %63[^:]",nm)==1){
      char cl[MAX_NAME]={0}; int j=0; for(int k=0;nm[k]&&j<60;k++) if(nm[k]!=' '&&nm[k]!='\t') cl[j++]=nm[k];
      char san[MAX_NAME]; sanitize_name(san,sizeof(san),cl); push_scope(&ctx,san,ind,K_TRY);
      fprintf(out,"  size_t __cp_%s = arena.off;\n",san); continue;}}
    if(!strncmp(p,"with ",5)){char nm[MAX_NAME]={0}; if(sscanf(p,"with arena %63[^:]",nm)==1||sscanf(p,"with %63[^:]",nm)==1){
      char cl[MAX_NAME]={0}; int j=0; for(int k=0;nm[k]&&j<60;k++) if(nm[k]!=' '&&nm[k]!='\t') cl[j++]=nm[k];
      char san[MAX_NAME]; sanitize_name(san,sizeof(san),cl); push_scope(&ctx,san,ind,K_ARENA);
      fprintf(out,"  { size_t __cp_%s = arena.off;\n",san); continue;}}
    if(!strcmp(p,"fail")){for(int k=ctx.depth-1;k>=0;k--) if(ctx.scopes[k].kind==K_TRY){
      fprintf(out,"  arena.off = __cp_%s;\n",ctx.scopes[k].name);
      fprintf(out,"  goto __end_%s;\n",ctx.scopes[k].name); break;} continue;}
    if(emit_simple(&ctx.emit,p)!=0){ char m[256]; copy_str(m,sizeof(m),ctx.emit.err); fclose(out); return make_err(m,in_path,ctx.emit.line); }
    if(ctx.emit.err[0]){ char m[256]; copy_str(m,sizeof(m),ctx.emit.err); fclose(out); return make_err(m,in_path,ctx.emit.line); }
  }
  close_scopes(&ctx,-1);
  fprintf(out,"  free(arena.base);\n  return 0;\n}\n"); fclose(out);
  return (StellarResult){1,"",in_path,0};
}
