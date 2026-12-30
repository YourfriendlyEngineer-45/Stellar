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
#include "emit.h"
#include "keywords.h"
#include "util.h"
#include <string.h>
#include <ctype.h>
#include <stdio.h>
void emit_expand_len(char *expr, size_t n){
  char buf[MAX_LINE]; copy_str(buf,sizeof(buf),expr);
  char *p=strstr(buf,"len(");
  while(p){
    char *end=strchr(p,')'); if(!end) break;
    char name[MAX_NAME]={0};
    copy_nstr(name,sizeof(name),p+4,(size_t)(end-(p+4)));
    emit_sanitize_expr(name,sizeof(name));
    char repl[128]; snprintf(repl,sizeof(repl),"%s_len",name);
    char nb[MAX_LINE]={0}; size_t pre=(size_t)(p-buf);
    copy_nstr(nb,sizeof(nb),buf,pre);
    snprintf(nb+pre,sizeof(nb)-pre,"%s%s",repl,end+1);
    copy_str(buf,sizeof(buf),nb);
    p=strstr(buf,"len(");
  }
  copy_str(expr,n,buf);
}

static void expand_len_typed(Emitter *e, char *expr){
  // len(strVar) -> strlen(strVar), len(list) -> list_len
  char buf[MAX_LINE]; copy_str(buf,sizeof(buf),expr);
  char *pp=strstr(buf,"len(");
  while(pp){
    // skip len inside strlen - preceding char is letter
    if(pp>buf && ((pp[-1]>='a' && pp[-1]<='z') || (pp[-1]>='A' && pp[-1]<='Z'))){
      pp=strstr(pp+3,"len("); continue;
    }
    char *end=strchr(pp,')'); if(!end) break;
    char nm[MAX_NAME]={0}; copy_nstr(nm,sizeof(nm),pp+4,(size_t)(end-(pp+4)));
    if(!strcmp(nm,"argv")){ char repl2[128]; snprintf(repl2,sizeof(repl2),"argv_len"); char nb2[MAX_LINE]={0}; size_t pre2=(size_t)(pp-buf); copy_nstr(nb2,sizeof(nb2),buf,pre2); snprintf(nb2+pre2,sizeof(nb2)-pre2,"%s%s",repl2,end+1); copy_str(buf,sizeof(buf),nb2); pp=strstr(buf,"len("); continue; }
    const char *ty=vars_type(e->vars,nm);
    char repl[128];
    if(ty && !strcmp(ty,"str")) snprintf(repl,sizeof(repl),"(int)strlen(%s)",nm);
    else { char san[MAX_NAME]; sanitize_name(san,sizeof(san),nm); snprintf(repl,sizeof(repl),"%s_len",san); }
    char nb[MAX_LINE]={0}; size_t pre=(size_t)(pp-buf);
    copy_nstr(nb,sizeof(nb),buf,pre);
    snprintf(nb+pre,sizeof(nb)-pre,"%s%s",repl,end+1);
    copy_str(buf,sizeof(buf),nb);
    pp=strstr(buf,"len(");
  }
  copy_str(expr,MAX_LINE,buf);
}
void emit_expand_len_typed(Emitter *e, char *expr){ expand_len_typed(e,expr); }

void emit_fix_str_cmp(char *expr){
  char buf[MAX_LINE]; copy_str(buf,sizeof(buf),expr);
  // X == "lit" -> !strcmp(X, "lit"), X != "lit" -> strcmp(X, "lit")
  for(int iter=0;iter<4;iter++){
    char *eq=strstr(buf,"== \"");
    char *ne=NULL; int is_ne=0;
    if(!eq){ ne=strstr(buf,"!= \""); if(ne){ eq=ne; is_ne=1; } }
    if(!eq) break;
    // left operand: scan back
    size_t epos=(size_t)(eq-buf);
    size_t ls=epos; while(ls>0 && buf[ls-1]==' ') ls--;
    size_t le=ls; while(ls>0 && ((buf[ls-1]>='a'&&buf[ls-1]<='z')||(buf[ls-1]>='A'&&buf[ls-1]<='Z')||(buf[ls-1]>='0'&&buf[ls-1]<='9')||buf[ls-1]=='_'||buf[ls-1]==']'||buf[ls-1]=='['||buf[ls-1]=='.')) ls--;
    char left[MAX_LINE]={0}; copy_nstr(left,sizeof(left),buf+ls,le-ls);
    // right string literal
    char *q1=eq+ (is_ne?3:3); // points at '"'
    // eq points at ==, +3 = '"'
    char *q2=strchr(q1+1,'"'); if(!q2) break;
    char lit[MAX_LINE]={0}; copy_nstr(lit,sizeof(lit),q1,(size_t)(q2-q1+1));
    char nb[4096]; size_t pre=ls;
    copy_nstr(nb,sizeof(nb),buf,pre);
    if(is_ne) snprintf(nb+pre,sizeof(nb)-pre,"strcmp(%s, %s)%s",left,lit,q2+1);
    else snprintf(nb+pre,sizeof(nb)-pre,"!strcmp(%s, %s)%s",left,lit,q2+1);
    copy_str(buf,sizeof(buf),nb);
  }
  copy_str(expr,MAX_LINE,buf);
}

typedef struct{ char name[64]; char fname[16][64]; char ftype[16][16]; int n; } StructDef;
static StructDef g_structs[16]; static int g_nstructs=0;
void stellar_struct_add(const char *name){ for(int i=0;i<g_nstructs;i++) if(!strcmp(g_structs[i].name,name)) return; if(g_nstructs<16){ copy_str(g_structs[g_nstructs].name,64,name); g_structs[g_nstructs].n=0; g_nstructs++; } }
void stellar_struct_add_field(const char *sname, const char *fname, const char *ftype){ for(int i=0;i<g_nstructs;i++) if(!strcmp(g_structs[i].name,sname)){ if(g_structs[i].n<16){ copy_str(g_structs[i].fname[g_structs[i].n],64,fname); copy_str(g_structs[i].ftype[g_structs[i].n],16,ftype); g_structs[i].n++; } return; } }
const char *stellar_struct_field_type(const char *sname, const char *fname){ for(int i=0;i<g_nstructs;i++) if(!strcmp(g_structs[i].name,sname)){ for(int j=0;j<g_structs[i].n;j++) if(!strcmp(g_structs[i].fname[j],fname)) return g_structs[i].ftype[j]; } return NULL; }
int stellar_is_struct(const char *name){ for(int i=0;i<g_nstructs;i++) if(!strcmp(g_structs[i].name,name)) return 1; return 0; }

static char g_fnames[32][64]; static char g_fret[32][16]; static int g_nfunc=0;
void stellar_func_set_return(const char *name, const char *type){ for(int i=0;i<g_nfunc;i++) if(!strcmp(g_fnames[i],name)){ copy_str(g_fret[i],16,type); return; } if(g_nfunc<32){ copy_str(g_fnames[g_nfunc],64,name); copy_str(g_fret[g_nfunc],16,type); g_nfunc++; } }
const char *stellar_func_return(const char *name){ for(int i=0;i<g_nfunc;i++) if(!strcmp(g_fnames[i],name)) return g_fret[i]; return NULL; }

static char g_mtype[32][64]; static char g_mname[32][64]; static int g_nmeth=0;
void stellar_method_add(const char *type, const char *method){ for(int i=0;i<g_nmeth;i++) if(!strcmp(g_mname[i],method)) return; if(g_nmeth<32){ copy_str(g_mtype[g_nmeth],64,type); copy_str(g_mname[g_nmeth],64,method); g_nmeth++; } }
const char *stellar_method_type(const char *method){ for(int i=0;i<g_nmeth;i++) if(!strcmp(g_mname[i],method)) return g_mtype[i]; return NULL; }

static char g_etype[16][64]; static int g_nenum=0;
void stellar_enum_add(const char *type, const char *variant){ (void)variant; for(int i=0;i<g_nenum;i++) if(!strcmp(g_etype[i],type)) return; if(g_nenum<16){ copy_str(g_etype[g_nenum],64,type); g_nenum++; } }
int stellar_is_enum(const char *type){ for(int i=0;i<g_nenum;i++) if(!strcmp(g_etype[i],type)) return 1; return 0; }

static VarTable *g_fvars = NULL;
void emit_set_fvars(VarTable *v){ g_fvars=v; }
static void fstring_conv(const char *ex, char *out, size_t n){
  char e2[512]={0}; copy_str(e2,sizeof(e2),ex);
  emit_sanitize_expr(e2,sizeof(e2));
  // len(x) -> (int)strlen(x) : sanitize left len( alone, expand here
  if(!strncmp(e2,"len(",4)){ char inner[256]={0}; size_t L=strlen(e2); if(L>5) copy_nstr(inner,sizeof(inner),e2+4,L-5); char isan[256]={0}; copy_str(isan,sizeof(isan),inner); emit_sanitize_expr(isan,sizeof(isan)); snprintf(out,n,"stellar_int_str(&arena, (int)strlen(%s))",isan); return; }
  if(strstr(e2,"strlen")){ snprintf(out,n,"stellar_int_str(&arena, %s)",e2); return; }
  if(e2[0]=='"'){ snprintf(out,n,"astrdup(&arena, %s)",e2); return; }
  if((e2[0]>='0'&&e2[0]<='9')||(e2[0]=='-'&&e2[1]>='0'&&e2[1]<='9')){ if(strchr(e2,'.')) snprintf(out,n,"stellar_float_str(&arena, %s)",e2); else snprintf(out,n,"stellar_int_str(&arena, %s)",e2); return; }
  // single identifier? look up type
  int single=1; for(size_t i=0;e2[i];i++) if(!(isalnum((unsigned char)e2[i])||e2[i]=='_')) single=0;
  if(single && g_fvars){ const char *ty=vars_type(g_fvars,e2); if(ty&&!strcmp(ty,"int")){ snprintf(out,n,"stellar_int_str(&arena, %s)",e2); return; } if(ty&&!strcmp(ty,"float")){ snprintf(out,n,"stellar_float_str(&arena, %s)",e2); return; } }
  // fn_ call returning int/float?
  if(!strncmp(e2,"fn_",3)){ char fnn[64]={0}; sscanf(e2+3,"%63[^ (]",fnn); const char *fr=stellar_func_return(fnn); if(fr&&!strcmp(fr,"int")){ snprintf(out,n,"stellar_int_str(&arena, %s)",e2); return; } if(fr&&!strcmp(fr,"float")){ snprintf(out,n,"stellar_float_str(&arena, %s)",e2); return; } }
  snprintf(out,n,"astrdup(&arena, %s)",e2);
}
static void fstring_expand(const char *src, char *out, size_t n){
  char acc[4096]; snprintf(acc, sizeof(acc), "\"\"");
  const char *p = src + 2;
  const char *end = strrchr(src, '"');
  if(!end || end<=p){ snprintf(out, n, "\"\""); return; }
  char lit[512]; size_t li = 0;
  while(p<end){
    if(*p=='{' && p+1<end && p[1]!='{'){
      if(li>0){ lit[li]=0; char tmp[4096]; snprintf(tmp, sizeof(tmp), "astrcat(&arena, %.900s, \"%.400s\")", acc, lit); snprintf(acc, sizeof(acc), "%.4000s", tmp); li=0; }
      const char *cl = strchr(p, '}'); if(!cl) break;
      char ex[256]={0}; size_t el=(size_t)(cl-p-1); if(el>=sizeof(ex)) el=sizeof(ex)-1; memcpy(ex, p+1, el);
      char tmp[4096]; char conv[512]={0}; fstring_conv(ex, conv, sizeof(conv)); snprintf(tmp, sizeof(tmp), "astrcat(&arena, %.900s, %.400s)", acc, conv);
      snprintf(acc, sizeof(acc), "%.4000s", tmp);
      p=cl+1; continue;
    }
    if(*p=='{' && p+1<end && p[1]=='{'){ if(li<sizeof(lit)-1) lit[li++]='{'; p+=2; continue; }
    if(*p=='}' && p+1<end && p[1]=='}'){ if(li<sizeof(lit)-1) lit[li++]='}'; p+=2; continue; }
    if(li<sizeof(lit)-1) lit[li++]=*p;
    p++;
  }
  if(li>0){ lit[li]=0; char tmp[4096]; snprintf(tmp, sizeof(tmp), "astrcat(&arena, %.900s, \"%.400s\")", acc, lit); snprintf(acc, sizeof(acc), "%.4000s", tmp); }
  snprintf(out, n, "%s", acc);
}

void emit_sanitize_expr(char *expr, size_t n){
  if(expr[0]=='f' && expr[1]=='"'){ fstring_expand(expr, expr, n); return; }
  char buf[MAX_LINE]; copy_str(buf,sizeof(buf),expr);
  char out[MAX_LINE]={0}; size_t oi=0;
  for(size_t i=0;buf[i] && oi<sizeof(out)-1;){
    if(buf[i]=='"'){
      size_t q1=i+1; while(buf[q1] && buf[q1]!='"') q1++; if(buf[q1]=='"') q1++;
      if(buf[q1]=='.'){
        size_t mj=q1+1; while(isalnum((unsigned char)buf[mj])||buf[mj]=='_') mj++;
        char mtokL[MAX_NAME]={0}; copy_nstr(mtokL,sizeof(mtokL),buf+q1+1,mj-(q1+1));
        if(buf[mj]=='(' && (!strcmp(mtokL,"upper")||!strcmp(mtokL,"lower")||!strcmp(mtokL,"len")||!strcmp(mtokL,"split")||!strcmp(mtokL,"join"))){
          char lit[512]={0}; copy_nstr(lit,sizeof(lit),buf+i,q1-i);
          if(!strcmp(mtokL,"upper")||!strcmp(mtokL,"lower")){ char tmpb[512]; snprintf(tmpb,sizeof(tmpb),"stellar_str_%s(&arena, %s)",!strcmp(mtokL,"upper")?"upper":"lower",lit); size_t llb=strlen(tmpb); memcpy(out+oi,tmpb,llb); oi+=llb; i=mj+1; if(buf[i]==')') i++; continue; }
          if(!strcmp(mtokL,"len")){ char tmpb[512]; snprintf(tmpb,sizeof(tmpb),"(int)strlen(%s)",lit); size_t llb=strlen(tmpb); memcpy(out+oi,tmpb,llb); oi+=llb; i=mj+1; if(buf[i]==')') i++; continue; }
          size_t astart=mj+1; size_t aend=astart; int depth=1; while(buf[aend]&&depth>0){ if(buf[aend]=='(') depth++; else if(buf[aend]==')') depth--; if(depth>0) aend++; } char argb[256]={0}; copy_nstr(argb,sizeof(argb),buf+astart,aend-astart);
          if(!strcmp(mtokL,"split")){ char tmpb[512]; snprintf(tmpb,sizeof(tmpb),"stellar_str_split(&arena, %s, %s)",lit,argb); size_t llb=strlen(tmpb); memcpy(out+oi,tmpb,llb); oi+=llb; i=aend+1; continue; }
          if(!strcmp(mtokL,"join")){ char tmpb[512]; snprintf(tmpb,sizeof(tmpb),"stellar_str_join(&arena, %s, %s, %s_len)",lit,argb,argb); size_t llb=strlen(tmpb); memcpy(out+oi,tmpb,llb); oi+=llb; i=aend+1; continue; }
        }
      }
      out[oi++]=buf[i++];
      while(buf[i] && buf[i]!='"') out[oi++]=buf[i++];
      if(buf[i]=='"') out[oi++]=buf[i++];
      continue;
    }
    if(isalpha((unsigned char)buf[i])||buf[i]=='_'){
      size_t st=i; while(isalnum((unsigned char)buf[i])||buf[i]=='_') i++;
      char tok[MAX_NAME]={0}; size_t tl=i-st;
      if(tl>=sizeof(tok)) tl=sizeof(tok)-1;
      copy_nstr(tok,sizeof(tok),buf+st,tl);
      if(buf[i]=='['){
        size_t rb=i+1; while(buf[rb] && buf[rb]!=']') rb++;
        if(buf[rb]==']'){
          char inner[256]={0}; copy_nstr(inner,sizeof(inner),buf+i+1,rb-(i+1));
          if(strchr(inner,':')){
            char *cp2=strchr(inner,':'); *cp2=0; char st[64]={0}; char en[64]={0}; copy_str(st,sizeof(st),inner); copy_str(en,sizeof(en),cp2+1);
            if(!st[0]) copy_str(st,sizeof(st),"0");
            if(!en[0]) copy_str(en,sizeof(en),"-1");
            const char *bty=g_fvars?vars_type(g_fvars,tok):NULL;
            char tmpb[512];
            if(bty&&!strcmp(bty,"str")) snprintf(tmpb,sizeof(tmpb),"stellar_str_slice(&arena, %s, %s, %s)",tok,st,en);
            else if(bty&&!strncmp(bty,"list",4)&&strstr(bty,"str")) snprintf(tmpb,sizeof(tmpb),"stellar_str_list_slice(&arena, %s, %s, %s, %s_len, &stellar_slice_len)",tok,st,en,tok);
            else snprintf(tmpb,sizeof(tmpb),"stellar_int_slice(&arena, %s, %s, %s, %s_len, &stellar_slice_len)",tok,st,en,tok);
            size_t llb=strlen(tmpb); memcpy(out+oi,tmpb,llb); oi+=llb; i=rb+1; continue;
          }
        }
      }
      if(buf[i]=='.' && stellar_is_enum(tok)){
        size_t vj=i+1; while(isalnum((unsigned char)buf[vj])||buf[vj]=='_') vj++;
        char vtok[MAX_NAME]={0}; copy_nstr(vtok,sizeof(vtok),buf+i+1,vj-(i+1));
        char tmp2[128]; snprintf(tmp2,sizeof(tmp2),"%s_%s",tok,vtok);
        size_t ll2=strlen(tmp2); memcpy(out+oi,tmp2,ll2); oi+=ll2; i=vj; continue;
      }
      if(!strcmp(tok,"self") && buf[i]=='.'){ memcpy(out+oi,"self->",6); oi+=6; i++; continue; }
      // method call: obj.method( -> fn_Type_method(&obj,   or fn_Type_method(&obj  if no args
      if(buf[i]=='.'){
        size_t mj=i+1; while(isalnum((unsigned char)buf[mj])||buf[mj]=='_') mj++;
        char mtok0[MAX_NAME]={0}; copy_nstr(mtok0,sizeof(mtok0),buf+i+1,mj-(i+1));
        if(buf[mj]=='(' && (!strcmp(mtok0,"replace")||!strcmp(mtok0,"contains")||!strcmp(mtok0,"get")||!strcmp(mtok0,"keys")||!strcmp(mtok0,"find")||!strcmp(mtok0,"startswith")||!strcmp(mtok0,"endswith")||!strcmp(mtok0,"strip")||!strcmp(mtok0,"count")||!strcmp(mtok0,"index")||!strcmp(mtok0,"sort")||!strcmp(mtok0,"reverse")||!strcmp(mtok0,"values")||!strcmp(mtok0,"items"))){
          size_t astart=mj+1; size_t aend=astart; int depth=1; while(buf[aend]&&depth>0){ if(buf[aend]=='(') depth++; else if(buf[aend]==')') depth--; if(depth>0) aend++; } char argb[512]={0}; copy_nstr(argb,sizeof(argb),buf+astart,aend-astart);
          char tmpb[1024];
          if(!strcmp(mtok0,"replace")){ char *cm=NULL; int d2=0; int inq=0; for(size_t k=0;argb[k];k++){ if(argb[k]=='"') inq=!inq; if(!inq&&argb[k]==','&&d2==0){ cm=argb+k; break; } } if(cm){ *cm=0; snprintf(tmpb,sizeof(tmpb),"stellar_str_replace(&arena, %s, %s, %s)",tok,argb,cm+1); } else snprintf(tmpb,sizeof(tmpb),"%s",tok); }
          else if(!strcmp(mtok0,"contains")){ const char *ty2=g_fvars?vars_type(g_fvars,tok):NULL; if(ty2&&!strncmp(ty2,"list",4)&&strstr(ty2,"str")) snprintf(tmpb,sizeof(tmpb),"stellar_str_list_contains(%s, %s_len, %s)",tok,tok,argb); else if(ty2&&!strncmp(ty2,"list",4)) snprintf(tmpb,sizeof(tmpb),"stellar_int_contains(%s, %s_len, %s)",tok,tok,argb); else snprintf(tmpb,sizeof(tmpb),"stellar_str_contains(%s, %s)",tok,argb); }
          else if(!strcmp(mtok0,"get")){ char *cm=NULL; int inq=0; for(size_t k=0;argb[k];k++){ if(argb[k]=='"') inq=!inq; if(!inq&&argb[k]==','){ cm=argb+k; break; } } char keyb[128]={0}; char defb[256]={0}; if(cm){ copy_nstr(keyb,sizeof(keyb),argb,(size_t)(cm-argb)); copy_str(defb,sizeof(defb),cm+1); } else copy_str(keyb,sizeof(keyb),argb); char keyclean[128]={0}; { const char *kb=keyb; if(kb[0]=='"'){ size_t kl=strlen(kb); if(kl>=2) copy_nstr(keyclean,sizeof(keyclean),kb+1,kl-2); } else copy_str(keyclean,sizeof(keyclean),kb); } const char *dt2=g_fvars?dict_type(g_fvars,tok,keyclean):NULL; if(keyb[0]=='"'){ size_t kl=strlen(keyb); if(kl>=2) copy_nstr(keyclean,sizeof(keyclean),keyb+1,kl-2); } else copy_str(keyclean,sizeof(keyclean),keyb); if(dt2&&!strcmp(dt2,"str")){ if(!defb[0]) copy_str(defb,sizeof(defb),"\"\""); snprintf(tmpb,sizeof(tmpb),"stellar_dict_get_str(%s_keys, %s_svals, %s_len, \"%s\", %s)",tok,tok,tok,keyclean,defb); } else if(dt2){ if(!defb[0]) copy_str(defb,sizeof(defb),"0"); snprintf(tmpb,sizeof(tmpb),"stellar_dict_get_int(%s_keys, %s_ivals, %s_len, \"%s\", %s)",tok,tok,tok,keyclean,defb); } else { if(strchr(defb,'"')!=NULL){ if(!defb[0]) copy_str(defb,sizeof(defb),"\"\""); snprintf(tmpb,sizeof(tmpb),"stellar_dict_get_str(%s_keys, %s_svals, %s_len, \"%s\", %s)",tok,tok,tok,keyclean,defb); } else { if(!defb[0]) copy_str(defb,sizeof(defb),"0"); snprintf(tmpb,sizeof(tmpb),"stellar_dict_get_int(%s_keys, %s_ivals, %s_len, \"%s\", %s)",tok,tok,tok,keyclean,defb); } } }
          else if(!strcmp(mtok0,"find")){ snprintf(tmpb,sizeof(tmpb),"stellar_str_find(%s, %s)",tok,argb); }
          else if(!strcmp(mtok0,"startswith")){ snprintf(tmpb,sizeof(tmpb),"stellar_str_startswith(%s, %s)",tok,argb); }
          else if(!strcmp(mtok0,"endswith")){ snprintf(tmpb,sizeof(tmpb),"stellar_str_endswith(%s, %s)",tok,argb); }
          else if(!strcmp(mtok0,"strip")){ snprintf(tmpb,sizeof(tmpb),"stellar_str_strip(&arena, %s)",tok); }
          else if(!strcmp(mtok0,"count")){ const char *cty=g_fvars?vars_type(g_fvars,tok):NULL; if(cty&&!strcmp(cty,"str")) snprintf(tmpb,sizeof(tmpb),"stellar_str_count(%s, %s)",tok,argb); else if(cty&&!strncmp(cty,"list",4)&&strstr(cty,"str")) snprintf(tmpb,sizeof(tmpb),"stellar_str_list_count(%s, %s_len, %s)",tok,tok,argb); else snprintf(tmpb,sizeof(tmpb),"stellar_int_count(%s, %s_len, %s)",tok,tok,argb); }
          else if(!strcmp(mtok0,"index")){ const char *ity=g_fvars?vars_type(g_fvars,tok):NULL; if(ity&&!strncmp(ity,"list",4)&&strstr(ity,"str")) snprintf(tmpb,sizeof(tmpb),"stellar_str_list_index(%s, %s_len, %s)",tok,tok,argb); else snprintf(tmpb,sizeof(tmpb),"stellar_int_index(%s, %s_len, %s)",tok,tok,argb); }
          else if(!strcmp(mtok0,"sort")){ const char *sty=g_fvars?vars_type(g_fvars,tok):NULL; if(sty&&!strncmp(sty,"list",4)&&strstr(sty,"str")) snprintf(tmpb,sizeof(tmpb),"stellar_str_list_sort(%s, %s_len)",tok,tok); else snprintf(tmpb,sizeof(tmpb),"stellar_int_sort(%s, %s_len)",tok,tok); }
          else if(!strcmp(mtok0,"reverse")){ const char *rty=g_fvars?vars_type(g_fvars,tok):NULL; if(rty&&!strncmp(rty,"list",4)&&strstr(rty,"str")) snprintf(tmpb,sizeof(tmpb),"stellar_str_list_reverse(%s, %s_len)",tok,tok); else snprintf(tmpb,sizeof(tmpb),"stellar_int_reverse(%s, %s_len)",tok,tok); }
          else if(!strcmp(mtok0,"values")){ const char *vty=g_fvars?dict_values_type(g_fvars,tok):NULL; if(vty&&!strcmp(vty,"int")) snprintf(tmpb,sizeof(tmpb),"%s_ivals",tok); else if(vty&&!strcmp(vty,"str")) snprintf(tmpb,sizeof(tmpb),"%s_svals",tok); else { int mk=g_fvars?dict_mask(g_fvars,tok):0; snprintf(tmpb,sizeof(tmpb),"stellar_dict_values_mixed(&arena, %s_svals, %s_ivals, %s_len, %d)",tok,tok,tok,mk); } }
          else if(!strcmp(mtok0,"items")){ int mk2=g_fvars?dict_mask(g_fvars,tok):0; const char *ity2=g_fvars?dict_values_type(g_fvars,tok):NULL; const char *sa="NULL", *ia="NULL"; char sab[128]={0}, iab[128]={0}; if(!ity2||!strcmp(ity2,"str")||!strcmp(ity2,"mixed")){ snprintf(sab,sizeof(sab),"%s_svals",tok); sa=sab; } if(!ity2||!strcmp(ity2,"int")||!strcmp(ity2,"mixed")){ snprintf(iab,sizeof(iab),"%s_ivals",tok); ia=iab; } snprintf(tmpb,sizeof(tmpb),"stellar_dict_items(&arena, %s_keys, %s, %s, %s_len, %d)",tok,sa,ia,tok,mk2); }
          else if(!strcmp(mtok0,"keys")){ snprintf(tmpb,sizeof(tmpb),"%s_keys",tok); }
          size_t llb=strlen(tmpb); memcpy(out+oi,tmpb,llb); oi+=llb; i=aend+1; continue;
        }
        if(buf[mj]=='(' && (!strcmp(mtok0,"upper")||!strcmp(mtok0,"lower")||!strcmp(mtok0,"len")||!strcmp(mtok0,"pop"))){
          char tmpb[256]; if(!strcmp(mtok0,"upper")) snprintf(tmpb,sizeof(tmpb),"stellar_str_upper(&arena, %s)",tok); else if(!strcmp(mtok0,"lower")) snprintf(tmpb,sizeof(tmpb),"stellar_str_lower(&arena, %s)",tok); else if(!strcmp(mtok0,"pop")) snprintf(tmpb,sizeof(tmpb),"%s[--%s_len]",tok,tok); else { const char *lty=g_fvars?vars_type(g_fvars,tok):NULL; if(lty&&!strncmp(lty,"list",4)) snprintf(tmpb,sizeof(tmpb),"%s_len",tok); else snprintf(tmpb,sizeof(tmpb),"(int)strlen(%s)",tok); } size_t llb=strlen(tmpb); memcpy(out+oi,tmpb,llb); oi+=llb; i=mj+1; if(buf[i]==')') i++; continue;
        }
        if(buf[mj]=='(' && !strcmp(mtok0,"split")){
          char tmpb[512]; size_t astart=mj+1; size_t aend=astart; int depth=1; while(buf[aend]&&depth>0){ if(buf[aend]=='(') depth++; else if(buf[aend]==')') depth--; if(depth>0) aend++; } char argb[256]={0}; copy_nstr(argb,sizeof(argb),buf+astart,aend-astart); snprintf(tmpb,sizeof(tmpb),"stellar_str_split(&arena, %s, %s)",tok,argb); size_t llb=strlen(tmpb); memcpy(out+oi,tmpb,llb); oi+=llb; i=aend+1; continue;
        }
        if(buf[mj]=='(' && !strcmp(mtok0,"join")){
          char tmpb[512]; size_t astart=mj+1; size_t aend=astart; int depth=1; while(buf[aend]&&depth>0){ if(buf[aend]=='(') depth++; else if(buf[aend]==')') depth--; if(depth>0) aend++; } char argb[256]={0}; copy_nstr(argb,sizeof(argb),buf+astart,aend-astart); snprintf(tmpb,sizeof(tmpb),"stellar_str_join(&arena, %s, %s, %s_len)",tok,argb,argb); size_t llb=strlen(tmpb); memcpy(out+oi,tmpb,llb); oi+=llb; i=aend+1; continue;
        }
 while(isalnum((unsigned char)buf[mj])||buf[mj]=='_') mj++;
        char mtok[MAX_NAME]={0}; copy_nstr(mtok,sizeof(mtok),buf+i+1,mj-(i+1));
        const char *mtype=stellar_method_type(mtok);
        if(mtype && buf[mj]=='('){
          if(!strcmp(mtok,"upper")||!strcmp(mtok,"lower")||!strcmp(mtok,"len")){
            char tmpb[256]; if(!strcmp(mtok,"upper")) snprintf(tmpb,sizeof(tmpb),"stellar_str_upper(&arena, %s)",tok); else if(!strcmp(mtok,"lower")) snprintf(tmpb,sizeof(tmpb),"stellar_str_lower(&arena, %s)",tok); else snprintf(tmpb,sizeof(tmpb),"(int)strlen(%s)",tok); size_t llb=strlen(tmpb); memcpy(out+oi,tmpb,llb); oi+=llb; i=mj+1; if(buf[i]==')') i++; continue;
          }
          if(!strcmp(mtok,"split")){
            char tmpb[512]; size_t astart=mj+1; size_t aend=astart; int depth=1; while(buf[aend]&&depth>0){ if(buf[aend]=='(') depth++; else if(buf[aend]==')') depth--; if(depth>0) aend++; } char argb[256]={0}; copy_nstr(argb,sizeof(argb),buf+astart,aend-astart); snprintf(tmpb,sizeof(tmpb),"stellar_str_split(&arena, %s, %s)",tok,argb); size_t llb=strlen(tmpb); memcpy(out+oi,tmpb,llb); oi+=llb; i=aend+1; continue;
          }
          if(!strcmp(mtok,"join")){
            char tmpb[512]; size_t astart=mj+1; size_t aend=astart; int depth=1; while(buf[aend]&&depth>0){ if(buf[aend]=='(') depth++; else if(buf[aend]==')') depth--; if(depth>0) aend++; } char argb[256]={0}; copy_nstr(argb,sizeof(argb),buf+astart,aend-astart); snprintf(tmpb,sizeof(tmpb),"stellar_str_join(&arena, %s, %s, %s_len)",tok,argb,argb); size_t llb=strlen(tmpb); memcpy(out+oi,tmpb,llb); oi+=llb; i=aend+1; continue;
          }
          char tmp[256]; snprintf(tmp,sizeof(tmp),"fn_%s_%s(&%s",mtype,mtok,tok);
          size_t ll=strlen(tmp); memcpy(out+oi,tmp,ll); oi+=ll;
          i=mj+1; // skip .method(
          if(buf[i]==')'){ /* no args: close paren comes from original */ }
          else { memcpy(out+oi,", ",2); oi+=2; }
          continue;
        }
      }
      if(!strcmp(tok,"f") && buf[i]=='"'){ size_t q=i; while(buf[q] && buf[q]!='"') q++; if(buf[q]=='"') q++; while(buf[q] && buf[q]!='"') q++; if(buf[q]=='"') q++; char fsrc[2048]={0}; size_t fl=q-(i-1); if(fl>=sizeof(fsrc)) fl=sizeof(fsrc)-1; copy_nstr(fsrc,sizeof(fsrc),buf+i-1,fl); char fexp[2048]={0}; fstring_expand(fsrc,fexp,sizeof(fexp)); size_t ll=strlen(fexp); memcpy(out+oi,fexp,ll); oi+=ll; i=q; continue; }
      if(!strcmp(tok,"open")){ memcpy(out+oi,"stellar_read_file",17); oi+=17; continue; }
      if(!strcmp(tok,"input")){ memcpy(out+oi,"stellar_input",13); oi+=13; continue; }
      if(!strcmp(tok,"write")){ memcpy(out+oi,"stellar_write_file",18); oi+=18; continue; }
      if(!strcmp(tok,"len")||!strcmp(tok,"range")||!strcmp(tok,"print")){
        size_t l=strlen(tok); memcpy(out+oi,tok,l); oi+=l;
      } else {
        char san[MAX_NAME]; sanitize_name(san,sizeof(san),tok);
        // function call? next char is '(' -> fn_ prefix
        int is_call = (buf[i]=='(');
        if(is_call && strcmp(san,"printf")!=0 && strcmp(san,"malloc")!=0 && strncmp(san,"stellar_",8)!=0 && strncmp(san,"dict_",5)!=0){
          memcpy(out+oi,"fn_",3); oi+=3;
        }
        size_t l=strlen(san); memcpy(out+oi,san,l); oi+=l;
      }
      continue;
    }
    out[oi++]=buf[i++];
  }
  out[oi]=0; copy_str(expr,n,out);
}
static const char* infer_type(Emitter *e, const char *expr){
  while(*expr==' ') expr++;
  if(!strncmp(expr,"stellar_read_file",17)) return "str";
  if(!strncmp(expr,"stellar_input",13)) return "str";
  if(!strncmp(expr,"astrcat",7)) return "str";
  if(!strncmp(expr,"stellar_str_upper",17)) return "str";
  if(!strncmp(expr,"stellar_str_lower",17)) return "str";
  if(!strncmp(expr,"stellar_str_join",16)) return "str";
  if(!strncmp(expr,"stellar_str_split",17)) return "list";
  if(!strncmp(expr,"stellar_str_slice",17)) return "str";
  if(!strncmp(expr,"stellar_str_replace",19)) return "str";
  if(!strncmp(expr,"stellar_int_slice",17)) return "list";
  if(!strncmp(expr,"stellar_str_list_slice",22)) return "list";
  if(!strncmp(expr,"stellar_str_strip",17)) return "str";
  if(!strncmp(expr,"stellar_str_find",16)) return "int";
  if(!strncmp(expr,"stellar_str_startswith",22)) return "int";
  if(!strncmp(expr,"stellar_str_endswith",20)) return "int";
  if(!strncmp(expr,"stellar_str_count",17)) return "int";
  if(!strncmp(expr,"stellar_int_count",17)) return "int";
  if(!strncmp(expr,"stellar_str_list_count",22)) return "int";
  if(!strncmp(expr,"stellar_int_index",17)) return "int";
  if(!strncmp(expr,"stellar_str_list_index",22)) return "int";
  if(!strncmp(expr,"stellar_dict_items",18)) return "list";
  if(!strncmp(expr,"stellar_dict_values_mixed",25)) return "list";
  if(expr[0]=='"') return "str";
  if(expr[0]=='[') return "list";
  if(isdigit((unsigned char)expr[0])){ if(strchr(expr,'.')) return "float"; return "int"; }
  char tok[MAX_NAME]={0}; sscanf(expr,"%63s",tok);
  const char *t=vars_type(e->vars,tok); if(t) return t;
  return "int";
}

static int emit_let_is_slice(const char *p){
  const char *e=strstr(p," = "); if(!e) return 0; e+=3;
  const char *b=strchr(e,'['); if(!b) return 0;
  const char *c=strchr(b,':'); const char *r=strchr(b,']');
  return c&&r&&c<r;
}

static int emit_let(Emitter *e, const char *p){ emit_set_fvars(e->vars);
  if(strstr(p,".values()")||strstr(p,".items()")){
    char lhs2[MAX_NAME]={0}; const char *eq2=strstr(p," = "); if(eq2) copy_nstr(lhs2,sizeof(lhs2),p+4,(size_t)(eq2-(p+4)));
    char san2[MAX_NAME]; sanitize_name(san2,sizeof(san2),lhs2);
    char ex2[MAX_LINE]; copy_str(ex2,sizeof(ex2),eq2+3); emit_sanitize_expr(ex2,sizeof(ex2));
    char base2[MAX_NAME]={0}; copy_nstr(base2,sizeof(base2),eq2+3,(size_t)(strstr(eq2+3,".")-(eq2+3)));
    char bsan[MAX_NAME]; sanitize_name(bsan,sizeof(bsan),base2);
    if(strstr(p,".values()")){
      const char *vty2=dict_values_type(e->vars,base2);
      if(vty2&&!strcmp(vty2,"int")){ fprintf(e->out,"  int *%s = %s;\n",san2,ex2); vars_set(e->vars,lhs2,"list"); }
      else { fprintf(e->out,"  char **%s = %s;\n",san2,ex2); vars_set(e->vars,lhs2,"list_str"); }
    } else {
      fprintf(e->out,"  char **%s = %s;\n",san2,ex2); vars_set(e->vars,lhs2,"list_str");
    }
    fprintf(e->out,"  int %s_len = %s_len;\n",san2,bsan);
    return 0;
  }
  if(strstr(p,".keys()")){
    char lhs2[MAX_NAME]={0}; const char *eq2=strstr(p," = "); if(eq2) copy_nstr(lhs2,sizeof(lhs2),p+4,(size_t)(eq2-(p+4)));
    char san2[MAX_NAME]; sanitize_name(san2,sizeof(san2),lhs2);
    char ex2[MAX_LINE]; copy_str(ex2,sizeof(ex2),eq2+3); emit_sanitize_expr(ex2,sizeof(ex2));
    fprintf(e->out,"  char **%s = %s;\n",san2,ex2);
    char base2[MAX_NAME]={0}; copy_nstr(base2,sizeof(base2),eq2+3,(size_t)(strstr(eq2+3,".")-(eq2+3))); char bsan[MAX_NAME]; sanitize_name(bsan,sizeof(bsan),base2);
    fprintf(e->out,"  int %s_len = %s_len;\n",san2,bsan);
    vars_set(e->vars,lhs2,"list_str"); return 0;
  }
  if(emit_let_is_slice(p)){
    char lhs2[MAX_NAME]={0}; const char *eq2=strstr(p," = "); copy_nstr(lhs2,sizeof(lhs2),p+4,(size_t)(eq2-(p+4)));
    char san2[MAX_NAME]; sanitize_name(san2,sizeof(san2),lhs2);
    char ex2[MAX_LINE]; copy_str(ex2,sizeof(ex2),eq2+3); emit_sanitize_expr(ex2,sizeof(ex2)); expand_len_typed(e,ex2);
    char base2[MAX_NAME]={0}; const char *br=strchr(eq2+3,'['); if(br) copy_nstr(base2,sizeof(base2),eq2+3,(size_t)(br-(eq2+3))); const char *bty2=vars_type(e->vars,base2);
    if(bty2&&!strcmp(bty2,"str")){ fprintf(e->out,"  char *%s = %s;\n",san2,ex2); vars_set(e->vars,lhs2,"str"); }
    else if(bty2&&strstr(bty2,"str")){ fprintf(e->out,"  char **%s = %s;\n",san2,ex2); fprintf(e->out,"  int %s_len = stellar_slice_len;\n",san2); vars_set(e->vars,lhs2,"list_str"); }
    else { fprintf(e->out,"  int *%s = %s;\n",san2,ex2); fprintf(e->out,"  int %s_len = stellar_slice_len;\n",san2); vars_set(e->vars,lhs2,"list"); }
    return 0;
  }
  if(strstr(p,".split(")){
    char lhs2[MAX_NAME]={0}; const char *eq2=strstr(p," = "); if(eq2) copy_nstr(lhs2,sizeof(lhs2),p+4,(size_t)(eq2-(p+4)));
    char san2[MAX_NAME]; sanitize_name(san2,sizeof(san2),lhs2);
    char ex2[MAX_LINE]; copy_str(ex2,sizeof(ex2),eq2+3);
    emit_sanitize_expr(ex2,sizeof(ex2)); expand_len_typed(e,ex2);
    fprintf(e->out,"  char **%s = %s;\n",san2,ex2);
    fprintf(e->out,"  int %s_len = stellar_split_len;\n",san2);
    vars_set(e->vars,lhs2,"list_str"); return 0;
  }
  char name[MAX_NAME]={0}, annot[16]={0}, expr[MAX_LINE]={0};
  const char *rest=p+4;
  char *colon=strchr(rest,':'); char *eq=strstr(rest," = ");
  int has=0;
  if(colon && eq && colon<eq){
    has=1; copy_nstr(name,sizeof(name),rest,(size_t)(colon-rest));
    trim_trailing_space(name);
    const char *a=colon+1; while(*a==' ') a++;
    size_t al=0; while(a[al]&&a[al]!=' '&&a[al]!='='){annot[al]=a[al];al++;}
    annot[al]=0; copy_str(expr,sizeof(expr),eq+3);
  } else if(sscanf(rest,"%63s = %1023[^\n]",name,expr)!=2) return 0;
  trim_trailing_space(name);
  emit_sanitize_expr(expr,sizeof(expr));
  expand_len_typed(e,expr);
  if(has){
    const char *inf=infer_type(e,expr);
    if((!strcmp(annot,"int")&&!strcmp(inf,"str"))||
       (!strcmp(annot,"list")&&!strcmp(inf,"str"))||
       (!strcmp(annot,"list")&&!strcmp(inf,"int"))||
       (!strcmp(annot,"int")&&!strcmp(inf,"list"))){
      snprintf(e->err,sizeof(e->err),"type mismatch, expected %s got %s",annot,inf);
      return -1;
    }
  }
  char san[MAX_NAME]; sanitize_name(san,sizeof(san),name);
  // Struct construction: Point(3,4)
  { char tname[MAX_NAME]={0}; sscanf(expr,"%63[^ (]",tname); if(!strncmp(tname,"fn_",3)) copy_str(tname,sizeof(tname),tname+3); if(stellar_is_struct(tname) && strchr(expr,'(')){
      char *lp=strchr(expr,'('); char *rp=strrchr(expr,')'); char args[MAX_LINE]={0}; if(lp&&rp) copy_nstr(args,sizeof(args),lp+1,(size_t)(rp-lp-1));
      emit_sanitize_expr(args,sizeof(args));
      if(vars_exists(e->vars,name)) fprintf(e->out,"  %s = (%s){%s};\n",san,tname,args);
      else { fprintf(e->out,"  %s %s = {%s};\n",tname,san,args); vars_set(e->vars,name,tname); }
      return 0;
  } }
  if(!strcmp(expr,"argv")){ fprintf(e->out,"  char **%s = argv_list;\n",san); fprintf(e->out,"  int %s_len = argv_len;\n",san); vars_set(e->vars,name,"list_str"); return 0; }
  if(expr[0]=='{'){
    // {"name": "Aeron", "age": 17}
    char *end=strrchr(expr,'}'); if(end) *end=0; char *inner=expr+1;
    char keys[32][MAX_NAME]; char vals[32][MAX_LINE]; char vtypes[32][16]; int dcnt=0;
    size_t ci=0;
    while(inner[ci] && dcnt<32){
      while(inner[ci]==' '||inner[ci]==',') ci++;
      if(inner[ci]!='"') break;
      ci++; size_t ks=ci; while(inner[ci] && inner[ci]!='"') ci++;
      copy_nstr(keys[dcnt],MAX_NAME,inner+ks,ci-ks); if(inner[ci]=='"') ci++;
      while(inner[ci]==' '||inner[ci]==':') ci++;
      if(inner[ci]=='"'){ ci++; size_t vs=ci; while(inner[ci] && inner[ci]!='"') ci++; copy_nstr(vals[dcnt],MAX_LINE,inner+vs,ci-vs); copy_str(vtypes[dcnt],16,"str"); if(inner[ci]=='"') ci++; }
      else { size_t vs=ci; while(inner[ci] && inner[ci]!=',' && inner[ci]!='}') ci++; copy_nstr(vals[dcnt],MAX_LINE,inner+vs,ci-vs); trim_trailing_space(vals[dcnt]); copy_str(vtypes[dcnt],16,"int"); }
      dict_set(e->vars,name,keys[dcnt],vtypes[dcnt]);
      dcnt++;
    }
    { int _hs=0,_hi=0; for(int _k=0;_k<dcnt;_k++){ if(!strcmp(vtypes[_k],"str")) _hs=1; else _hi=1; }
    fprintf(e->out,"  char **%s_keys = aalloc(&arena, %d*sizeof(char*));\n",san,LIST_CAP);
    if(_hs) fprintf(e->out,"  char **%s_svals = aalloc(&arena, %d*sizeof(char*));\n",san,LIST_CAP);
    if(_hi) fprintf(e->out,"  int *%s_ivals = aalloc(&arena, %d*sizeof(int));\n",san,LIST_CAP); }
    fprintf(e->out,"  int %s_len = %d;\n",san,dcnt);
    for(int i=0;i<dcnt;i++){
      fprintf(e->out,"  %s_keys[%d] = astrdup(&arena, \"%s\");\n",san,i,keys[i]);
      if(!strcmp(vtypes[i],"str")) fprintf(e->out,"  %s_svals[%d] = astrdup(&arena, \"%s\");\n",san,i,vals[i]);
      else fprintf(e->out,"  %s_ivals[%d] = %s;\n",san,i,vals[i]);
    }
    vars_set(e->vars,name,"dict"); return 0;
  }
  if(expr[0]=='[' && strchr(expr,'"')){
    char *end=strrchr(expr,']'); if(end) *end=0; char *inner=expr+1;
    char elems[32][MAX_LINE]; int ecnt=0;
    size_t ci=0;
    while(inner[ci] && ecnt<32){
      while(inner[ci]==' '||inner[ci]==',') ci++;
      if(inner[ci]!='"') break;
      size_t st=ci; ci++;
      while(inner[ci] && inner[ci]!='"') ci++;
      if(inner[ci]=='"') ci++;
      copy_nstr(elems[ecnt++],MAX_LINE,inner+st,ci-st);
      if(!inner[ci]) break;
    }
    fprintf(e->out,"  char **%s = aalloc(&arena, %d*sizeof(char*));\n",san,LIST_CAP);
    fprintf(e->out,"  int %s_len = %d;\n",san,ecnt);
    for(int i=0;i<ecnt;i++) fprintf(e->out,"  %s[%d] = astrdup(&arena, %s);\n",san,i,elems[i]);
    vars_set(e->vars,name,"list_str"); return 0;
  }
  if(expr[0]=='['){
    char *end=strrchr(expr,']'); if(end) *end=0; char *inner=expr+1;
    char elems[32][MAX_NAME]; int ecnt=0;
    if(strlen(inner)>0){
      char tmp[MAX_LINE]; copy_str(tmp,sizeof(tmp),inner);
      char *sv=NULL; char *tok=strtok_r(tmp,",",&sv);
      while(tok&&ecnt<32){while(*tok==' ')tok++; copy_str(elems[ecnt++],MAX_NAME,tok); tok=strtok_r(NULL,",",&sv);}
    }
    fprintf(e->out,"  int *%s = aalloc(&arena, %d*sizeof(int));\n",san,LIST_CAP);
    fprintf(e->out,"  int %s_len = %d;\n",san,ecnt);
    for(int i=0;i<ecnt;i++) fprintf(e->out,"  %s[%d] = %s;\n",san,i,elems[i]);
    vars_set(e->vars,name,"list"); return 0;
  }
  if(strchr(expr,'+')){
    // Split by '+' outside quotes, fold left: a+b+c -> astrcat(astrcat(a,b),c)
    char parts[8][MAX_LINE]; int pcnt=0;
    int inq=0; size_t ps=0;
    for(size_t ci=0;;ci++){
      char ch=expr[ci];
      if(ch=='"') inq=!inq;
      if((ch=='+' && !inq) || ch==0){
        size_t ln=ci-ps; while(ln>0 && parts[pcnt][0]==0 && 0){}
        // copy part ps..ci-1, trim
        size_t a=ps, b=ci;
        while(a<b && expr[a]==' ') a++;
        while(b>a && expr[b-1]==' ') b--;
        if(pcnt<8){ size_t k=0; for(size_t q=a;q<b && k<sizeof(parts[0])-1;q++) parts[pcnt][k++]=expr[q]; parts[pcnt][k]=0; pcnt++; }
        ps=ci+1;
        if(ch==0) break;
      }
    }
    int is_str=0;
    for(int q=0;q<pcnt;q++){
      if(parts[q][0]=='"') is_str=1;
      else if(!strncmp(parts[q],"stellar_read_file",17)) is_str=1;
      else if(!strncmp(parts[q],"stellar_input",13)) is_str=1;
      else { const char *tt=vars_type(e->vars,parts[q]); if(tt && !strcmp(tt,"str")) is_str=1; }
    }
    if(is_str && pcnt>=2){
      char folded[4096]; copy_str(folded,sizeof(folded),parts[0]);
      for(int q=1;q<pcnt;q++){
        char nb[4096]; snprintf(nb,sizeof(nb),"astrcat(&arena, %.900s, %.900s)",folded,parts[q]);
        copy_str(folded,sizeof(folded),nb);
      }
      if(vars_exists(e->vars,name)) fprintf(e->out,"  %s = %s;\n",san,folded);
      else { fprintf(e->out,"  char *%s = %s;\n",san,folded); vars_set(e->vars,name,"str"); }
      return 0;
    }
  }
  if(vars_exists(e->vars,name)){
    if(expr[0]=='"') fprintf(e->out,"  %s = astrdup(&arena, %s);\n",san,expr);
    else fprintf(e->out,"  %s = %s;\n",san,expr);
  } else {
    if(expr[0]=='"'){fprintf(e->out,"  char *%s = astrdup(&arena, %s);\n",san,expr);vars_set(e->vars,name,"str");}
    else if(!strncmp(expr,"stellar_read_file",17)||!strncmp(expr,"stellar_input",13)){fprintf(e->out,"  char *%s = %s;\n",san,expr);vars_set(e->vars,name,"str");}
    else if(has&&!strcmp(annot,"float")){fprintf(e->out,"  double %s = %s;\n",san,expr);vars_set(e->vars,name,"float");}
    else if(!strcmp(infer_type(e,expr),"float")){fprintf(e->out,"  double %s = %s;\n",san,expr);vars_set(e->vars,name,"float");}
    else if(has&&!strcmp(annot,"str")){fprintf(e->out,"  char *%s = %s;\n",san,expr);vars_set(e->vars,name,"str");}
    else if(!strcmp(infer_type(e,expr),"str")){fprintf(e->out,"  char *%s = %s;\n",san,expr);vars_set(e->vars,name,"str");}
    else if(!strcmp(infer_type(e,expr),"list")){ if(strstr(expr,"stellar_str_")||strstr(expr,"_svals")||strstr(expr,"_keys")||strstr(expr,"dict_items")||strstr(expr,"dict_values_mixed")){fprintf(e->out,"  char **%s = %s;\n",san,expr);vars_set(e->vars,name,"list_str");} else {fprintf(e->out,"  int *%s = %s;\n",san,expr);vars_set(e->vars,name,"list");} }
    else {fprintf(e->out,"  int %s = %s;\n",san,expr);vars_set(e->vars,name,has?annot:"int");}
  }
  return 0;
}
int emit_for(Emitter *e, const char *p, int ind){
  (void)ind;
  if(strstr(p,"range(")){
    char var[MAX_NAME]={0}; sscanf(p+4,"%63s",var);
    char vsan[MAX_NAME]; sanitize_name(vsan,sizeof(vsan),var);
    char *lp=strchr(p,'('); char *rp=strchr(p,')'); if(!lp||!rp) return 0;
    char args[128]={0}; copy_nstr(args,sizeof(args),lp+1,(size_t)(rp-lp-1));
    emit_sanitize_expr(args,sizeof(args));
    char a1[MAX_NAME]={0}, a2[MAX_NAME]={0};
    if(strchr(args,',')){sscanf(args,"%63[^,],%63s",a1,a2);
      fprintf(e->out,"  int %s; for (%s = %s; %s < %s; %s++) {\n",vsan,vsan,a1,vsan,a2,vsan);
    } else fprintf(e->out,"  int %s; for (%s = 0; %s < %s; %s++) {\n",vsan,vsan,vsan,args,vsan);
    vars_set(e->vars,var,"int"); return 1;
  }
  char *in_p=strstr(p," in ");
  if(in_p){
    char var[MAX_NAME]={0}, list[MAX_NAME]={0};
    sscanf(p+4,"%63s",var); sscanf(in_p+4,"%63[^:]",list);
    char vsan[MAX_NAME]; sanitize_name(vsan,sizeof(vsan),var);
    char lsan[MAX_NAME]; sanitize_name(lsan,sizeof(lsan),list);
    const char *lt=vars_type(e->vars,list);
    if(lt && !strcmp(lt,"list_str"))
      fprintf(e->out,"  for (int __idx_%s=0; __idx_%s < %s_len; __idx_%s++) { char *%s = %s[__idx_%s];\n",vsan,vsan,lsan,vsan,vsan,lsan,vsan);
    else
      fprintf(e->out,"  for (int __idx_%s=0; __idx_%s < %s_len; __idx_%s++) { int %s = %s[__idx_%s];\n",vsan,vsan,lsan,vsan,vsan,lsan,vsan);
    vars_set(e->vars,var, (lt && !strcmp(lt,"list_str")) ? "str" : "int"); return 1;
  }
  return 0;
}
int emit_if(Emitter *e, const char *p, int ind){
  (void)ind; char buf[MAX_LINE]; copy_str(buf,sizeof(buf),p);
  char *c=strrchr(buf,':'); if(c) *c=0;
  char ex[MAX_LINE]; copy_str(ex,sizeof(ex),buf+3);
  emit_sanitize_expr(ex,sizeof(ex)); expand_len_typed(e,ex); emit_fix_str_cmp(ex);
  fprintf(e->out,"  if (%s) {\n",ex); return 1;
}
int emit_while(Emitter *e, const char *p, int ind){
  (void)ind; char buf[MAX_LINE]; copy_str(buf,sizeof(buf),p);
  char *c=strrchr(buf,':'); if(c) *c=0;
  char ex[MAX_LINE]; copy_str(ex,sizeof(ex),buf+6);
  emit_sanitize_expr(ex,sizeof(ex)); expand_len_typed(e,ex);
  fprintf(e->out,"  while (%s) {\n",ex); return 1;
}

static void expand_in_op(Emitter *e, char *ex){
  char *ip=strstr(ex," in "); if(!ip) return;
  char left[512]={0}; copy_nstr(left,sizeof(left),ex,(size_t)(ip-ex));
  char right[256]={0}; copy_str(right,sizeof(right),ip+4);
  emit_set_fvars(e->vars);
  char l2[512]={0}; copy_str(l2,sizeof(l2),left); emit_sanitize_expr(l2,sizeof(l2));
  char r2[256]={0}; copy_str(r2,sizeof(r2),right); emit_sanitize_expr(r2,sizeof(r2));
  const char *rty=vars_type(e->vars,right);
  char nb[1024];
  if(rty&&!strncmp(rty,"list",4)&&strstr(rty,"str")) snprintf(nb,sizeof(nb),"stellar_str_list_contains(%s, %s_len, %s)",r2,r2,l2);
  else if(rty&&!strncmp(rty,"list",4)) snprintf(nb,sizeof(nb),"stellar_int_contains(%s, %s_len, %s)",r2,r2,l2);
  else snprintf(nb,sizeof(nb),"stellar_str_contains(%s, %s)",r2,l2);
  copy_str(ex,4096,nb);
}

int emit_simple(Emitter *e, const char *p){
  if(!strcmp(p,"break")){ fprintf(e->out,"  break;\n"); return 0; }
  if(!strcmp(p,"continue")){ fprintf(e->out,"  continue;\n"); return 0; }
  if(!strncmp(p,"write(",6)){
    char ex[MAX_LINE]; copy_str(ex,sizeof(ex),p);
    emit_sanitize_expr(ex,sizeof(ex)); expand_len_typed(e,ex);
    fprintf(e->out,"  %s;\n",ex); return 0;
  }
  if(!strncmp(p,"let ",4)) return emit_let(e,p);
  if(!strncmp(p,"return ",7)){
    char ex[MAX_LINE]; copy_str(ex,sizeof(ex),p+7);
    emit_sanitize_expr(ex,sizeof(ex)); expand_len_typed(e,ex);
    fprintf(e->out,"  return %s;\n",ex); return 0;
  }
  if(!strncmp(p,"print(",6)){
    char buf[MAX_LINE]; copy_str(buf,sizeof(buf),p+6);
    char *end=strrchr(buf,')'); if(end) *end=0;
    char *s=buf; while(*s==' ') s++;
    char ex[MAX_LINE]; copy_str(ex,sizeof(ex),s);
    expand_in_op(e,ex); emit_sanitize_expr(ex,sizeof(ex)); expand_len_typed(e,ex);
    if(ex[0]=='"') fprintf(e->out,"  printf(\"%%s\\n\", %s);\n",ex);
    else if(strstr(ex,"_contains(")!=NULL||strstr(ex,"_find(")!=NULL||strstr(ex,"_count(")!=NULL||strstr(ex,"_index(")!=NULL||strstr(ex,"_startswith(")!=NULL||strstr(ex,"_endswith(")!=NULL) fprintf(e->out,"  printf(\"%%d\\n\", %s);\n",ex);
    else if(!strncmp(ex,"stellar_str_",12)||!strncmp(ex,"astrcat",7)) fprintf(e->out,"  printf(\"%%s\\n\", %s);\n",ex);
    else if(!strncmp(ex,"stellar_dict_get_str",20)) fprintf(e->out,"  printf(\"%%s\\n\", %s);\n",ex);
    else if(!strncmp(ex,"stellar_dict_get_int",20)) fprintf(e->out,"  printf(\"%%d\\n\", %s);\n",ex);
    else if(!strncmp(ex,"stellar_dict_get_str",20)) fprintf(e->out,"  printf(\"%%s\n\", %s);\n",ex);
    else if(!strncmp(ex,"stellar_dict_get_int",20)) fprintf(e->out,"  printf(\"%%d\n\", %s);\n",ex);
    else if(strchr(ex,'[') && strchr(ex,'"') && ex[0]!='(' && !strstr(ex,"dict_index") && !strstr(ex,"stellar_")){
      // dict access: user["name"]
      char base[MAX_NAME]={0}; size_t bl=0; while(ex[bl] && ex[bl]!='['){ base[bl]=ex[bl]; bl++; } base[bl]=0;
      char *q1=strchr(ex,'"'); char *q2=q1?strchr(q1+1,'"'):NULL;
      char key[MAX_NAME]={0}; if(q1&&q2) copy_nstr(key,sizeof(key),q1+1,(size_t)(q2-q1-1));
      const char *dt=dict_type(e->vars,base,key);
      char bsan[MAX_NAME]; sanitize_name(bsan,sizeof(bsan),base);
      if(dt && !strcmp(dt,"str")) fprintf(e->out,"  printf(\"%%s\\n\", %s_svals[dict_index(%s_keys,%s_len,\"%s\")]);\n",bsan,bsan,bsan,key);
      else fprintf(e->out,"  printf(\"%%d\\n\", %s_ivals[dict_index(%s_keys,%s_len,\"%s\")]);\n",bsan,bsan,bsan,key);
    }
    else if(strchr(ex,'[')){
      // names[0] -> check if base var is list_str
      char base[MAX_NAME]={0}; size_t bl=0; while(ex[bl] && ex[bl]!='['){ base[bl]=ex[bl]; bl++; } base[bl]=0;
      const char *bt=vars_type(e->vars,base);
      if(bt && !strcmp(bt,"list_str")) fprintf(e->out,"  printf(\"%%s\\n\", %s);\n",ex);
      else fprintf(e->out,"  printf(\"%%d\\n\", %s);\n",ex);
    }
    else if(strchr(ex,'.') && !strchr(ex,'(')){
      char base[MAX_NAME]={0}; size_t bl=0; while(ex[bl] && ex[bl]!='.'){ base[bl]=ex[bl]; bl++; } base[bl]=0;
      const char *bt=vars_type(e->vars,base);
      const char *ft=NULL; if(bt && stellar_is_struct(bt)) ft=stellar_struct_field_type(bt,ex+bl+1);
      if(ft && !strcmp(ft,"str")) fprintf(e->out,"  printf(\"%%s\\n\", %s);\n",ex);
      else if(ft && !strcmp(ft,"float")) fprintf(e->out,"  printf(\"%%f\\n\", %s);\n",ex);
      else if(bt && stellar_is_struct(bt)) fprintf(e->out,"  printf(\"%%d\\n\", %s);\n",ex);
      else if(strchr(ex,'.') && isdigit((unsigned char)ex[0])) fprintf(e->out,"  printf(\"%%f\\n\", %s);\n",ex);
      else fprintf(e->out,"  printf(\"%%d\\n\", %s);\n",ex);
    }
    else {
      char tok[MAX_NAME]={0}; sscanf(ex,"%63s",tok);
      if(!strcmp(ex,tok)){
        const char *t=vars_type(e->vars,tok);
        if(t&&!strcmp(t,"str")) fprintf(e->out,"  printf(\"%%s\\n\", %s);\n",ex);
        else if(t&&!strcmp(t,"float")) fprintf(e->out,"  printf(\"%%f\\n\", %s);\n",ex);
        else if(!strncmp(ex,"fn_",3)){ char fnn[64]={0}; sscanf(ex+3,"%63[^ (]",fnn); const char *fr=stellar_func_return(fnn); if(fr && !strcmp(fr,"float")) fprintf(e->out,"  printf(\"%%f\\n\", %s);\n",ex); else if(fr && !strcmp(fr,"str")) fprintf(e->out,"  printf(\"%%s\\n\", %s);\n",ex); else fprintf(e->out,"  printf(\"%%d\\n\", %s);\n",ex); }
        else fprintf(e->out,"  printf(\"%%d\\n\", %s);\n",ex);
      } else if(strchr(ex,'.') && strchr(ex,'(')==NULL){ fprintf(e->out,"  printf(\"%%f\\n\", %s);\n",ex); }
      else if(!strncmp(ex,"fn_",3)){ char fnn[64]={0}; sscanf(ex+3,"%63[^ (]",fnn); const char *fr=stellar_func_return(fnn); if(fr && !strcmp(fr,"float")) fprintf(e->out,"  printf(\"%%f\\n\", %s);\n",ex); else if(fr && !strcmp(fr,"str")) fprintf(e->out,"  printf(\"%%s\\n\", %s);\n",ex); else fprintf(e->out,"  printf(\"%%d\\n\", %s);\n",ex); }
      else fprintf(e->out,"  printf(\"%%d\\n\", %s);\n",ex);
    }
    return 0;
  }
  char *dot=strstr(p,".append(");
  if(dot){
    char ln[MAX_NAME]={0}; copy_nstr(ln,sizeof(ln),p,(size_t)(dot-p));
    char san[MAX_NAME]; sanitize_name(san,sizeof(san),ln);
    char *lp=strchr(dot,'('); char *rp=strchr(dot,')');
    if(lp&&rp){char val[128]={0}; copy_nstr(val,sizeof(val),lp+1,(size_t)(rp-lp-1));
      emit_sanitize_expr(val,sizeof(val)); expand_len_typed(e,val);
      fprintf(e->out,"  %s[%s_len++] = %s;\n",san,san,val); return 0;}
  }
  // Bare method / function call as statement: c.grow(1.0)
  if(strchr(p,'(') && strchr(p,'.') && !strstr(p," = ")){
    char ex2[MAX_LINE]; copy_str(ex2,sizeof(ex2),p);
    emit_sanitize_expr(ex2,sizeof(ex2)); expand_len_typed(e,ex2);
    fprintf(e->out,"  %s;\n",ex2); return 0;
  }
  char *eq=strstr(p," = ");
  if(eq&&strncmp(p,"if ",3)&&strncmp(p,"for ",4)&&strncmp(p,"while ",6)){
    char lhs[MAX_NAME]={0}; copy_nstr(lhs,sizeof(lhs),p,(size_t)(eq-p));
    int ok=1; for(size_t i=0;lhs[i];i++) if(!(isalnum((unsigned char)lhs[i])||lhs[i]=='_'||lhs[i]=='.')) ok=0;
    if(ok&&lhs[0]){
      char ex[MAX_LINE]; copy_str(ex,sizeof(ex),eq+3);
      emit_sanitize_expr(ex,sizeof(ex)); expand_len_typed(e,ex);
      char san[MAX_NAME]; sanitize_name(san,sizeof(san),lhs);
      const char *t=vars_type(e->vars,lhs);
      if(strstr(lhs,"self.")!=NULL){ char nlhs[MAX_LINE]; copy_str(nlhs,sizeof(nlhs),lhs); char *sp=strstr(nlhs,"self."); memmove(sp+6,sp+5,strlen(sp+5)+1); memcpy(sp,"self->",6); fprintf(e->out,"  %s = %s;\n",nlhs,ex); return 0; }
      if(strchr(lhs,'.')){ char bb[MAX_NAME]={0}; size_t b2=0; while(lhs[b2]&&lhs[b2]!='.'){ bb[b2]=lhs[b2]; b2++; } bb[b2]=0; const char *btt=vars_type(e->vars,bb); const char *ftt=btt?stellar_struct_field_type(btt,lhs+b2+1):NULL; if(ftt&&!strcmp(ftt,"str")&&ex[0]=='"') fprintf(e->out,"  %s.%s = astrdup(&arena, %s);\n",bb,lhs+b2+1,ex); else fprintf(e->out,"  %s = %s;\n",lhs,ex); return 0; }
      if(t&&!strcmp(t,"str")&&ex[0]=='"') fprintf(e->out,"  %s = astrdup(&arena, %s);\n",san,ex);
      else fprintf(e->out,"  %s = %s;\n",san,ex);
      return 0;
    }
  }
  return 0;
}
void emit_fn_name(FILE *out, const char *n) {
  fprintf(out, "fn_%s", n);
}
void emit_var_name(FILE *out, const char *n) {
  fprintf(out, "v_%s", n);
}
