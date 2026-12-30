#include "compiler.h"
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv){
  if(argc<3){printf("Usage: ./pyrust <in.stellar> <out.c>\n");return 1;}
  FILE *f=fopen(argv[1],"r");
  if(!f){fprintf(stderr,"Error: cannot open %s, file not found\n",argv[1]);return 1;}
  fclose(f);
  size_t l=strlen(argv[1]);
  if(l<8 || strcmp(argv[1]+l-8,".stellar")!=0){
    fprintf(stderr,"Error: Stellar files must end in .stellar, got %s\n",argv[1]);
    return 1;
  }
  StellarResult r=compile_file(argv[1],argv[2]);
  if(!r.ok){fprintf(stderr,"Error in %s line %d: %s\n",r.path,r.line,r.err);return 1;}
  printf("Compiled %s -> %s (v1.5 .stellar)\n",argv[1],argv[2]);
  return 0;
}
