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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compiler.h"

static void print_help(void){
  printf("Stellar v1.14 - Arena-only language\n");
  printf("\nUsage:\n");
  printf("  stellar run <file.stellar> [args...]  Compile + run\n");
  printf("  stellar build <file.stellar> [-o out] Compile + gcc to binary\n");
  printf("  stellar <file.stellar> <out.c>        Compile to C only (legacy)\n");
  printf("  stellar --help                        Show this help\n");
  printf("  stellar --version                     Show version\n");
}

static int has_ext(const char *f, const char *e){
  size_t a=strlen(f), b=strlen(e);
  return a>b && !strcmp(f+a-b, e);
}

static void base_name(const char *path, char *out, size_t n){
  const char *s=strrchr(path, '/');
  s = s ? s+1 : path;
  size_t i=0;
  while(s[i] && s[i]!='.' && i+1<n){ out[i]=s[i]; i++; }
  out[i]=0;
}

static int do_gcc(const char *cfile, const char *bin){
  char cmd[1024];
  snprintf(cmd, sizeof(cmd),
    "gcc -O2 -Wall -Wextra -Werror -o %s %s", bin, cfile);
  int rc = system(cmd);
  if(rc!=0){ fprintf(stderr, "gcc failed: %s\n", cmd); return 1; }
  return 0;
}

int main(int argc, char **argv){
  if(argc<2){ print_help(); return 1; }
  if(!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h")){ print_help(); return 0; }
  if(!strcmp(argv[1], "--version") || !strcmp(argv[1], "-v")){ printf("Stellar v1.14\n"); return 0; }
  if(strcmp(argv[1], "run")!=0 && strcmp(argv[1], "build")!=0){
    if(argc==3 && has_ext(argv[1], ".stellar")){
      StellarResult r = compile_file(argv[1], argv[2]);
      if(!r.ok){ fprintf(stderr, "Error in %s line %d: %s\n", r.path, r.line, r.err); return 1; }
      return 0;
    }
    fprintf(stderr, "Unknown command: %s\n", argv[1]);
    print_help(); return 1;
  }
  int is_run = !strcmp(argv[1], "run");
  if(argc<3){ fprintf(stderr, "Missing file: stellar %s <file.stellar>\n", argv[1]); return 1; }
  const char *in = argv[2];
  if(!has_ext(in, ".stellar")){ fprintf(stderr, "Error: %s is not a .stellar file\n", in); return 1; }
  char base[128]; base_name(in, base, sizeof(base));
  char cfile[256]; char bin[256];
  if(is_run){
    snprintf(cfile, sizeof(cfile), "/tmp/stellar_run.c");
    snprintf(bin, sizeof(bin), "/tmp/stellar_run_bin");
  } else {
    snprintf(cfile, sizeof(cfile), "out/%s.c", base);
    snprintf(bin, sizeof(bin), "%s", base);
    for(int i=3;i+1<argc;i++) if(!strcmp(argv[i], "-o")) snprintf(bin, sizeof(bin), "%s", argv[i+1]);
    int mrc = system("mkdir -p out"); (void)mrc;
  }
  { StellarResult r = compile_file(in, cfile);
    if(!r.ok){ fprintf(stderr, "Error in %s line %d: %s\n", r.path, r.line, r.err); return 1; } }
  if(do_gcc(cfile, bin)!=0) return 1;
  if(is_run){
    char cmd[2048]; size_t o=0;
    o += (size_t)snprintf(cmd+o, sizeof(cmd)-o, "%s", bin);
    for(int i=3;i<argc;i++){
      o += (size_t)snprintf(cmd+o, sizeof(cmd)-o, " %s", argv[i]);
      if(o>=sizeof(cmd)-1) break;
    }
    int rc = system(cmd);
    return rc!=0 ? 1 : 0;
  }
  printf("Built %s -> %s\n", in, bin);
  return 0;
}
