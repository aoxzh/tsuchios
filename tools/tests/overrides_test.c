/* Host check for src/overrides.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    size_t n=strlen(argv[1]);
    if(n+16>512) return 2;
    char path[512];
    memcpy(path,argv[1],n);
    memcpy(path+n,"/game-cores.txt",16);
    FILE *f=fopen(path,"w");
    if(!f) return 2;
    fputs("gambatte\t/rom/a.gba\n",f);
    fputs("snes9x2005_plus\t/rom/b.sfc\n",f);
    fputs("../evil\t/rom/c.gba\n",f);
    fputs("mgba\t/rom/../secret.gba\n",f);
    fputs("\t/rom/d.gba\n",f);
    fputs("bad core\t/rom/e.gba\n",f);
    fclose(f);

    char lines[8][240];
    int trunc=0;
    int c=core_overrides(path,lines,8,&trunc);
    CHECK(c==2);
    CHECK(trunc==0);
    CHECK(strcmp(lines[0],"gambatte\t/rom/a.gba")==0);
    CHECK(strcmp(lines[1],"snes9x2005_plus\t/rom/b.sfc")==0);
    CHECK(core_overrides("../secret",lines,8,&trunc)<0);
    CHECK(core_overrides(path,lines,1,&trunc)==1);
    CHECK(trunc==1);
    CHECK(core_overrides("/no/such/game-cores.txt",lines,8,&trunc)==0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("overrides ok\n");
    return 0;
}
