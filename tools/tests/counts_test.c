/* Host check for per-system ROM counts. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static int join(char *out, int cap, const char *a, const char *b){
    size_t na=strlen(a), nb=strlen(b);
    if((int)(na+1+nb+1)>cap) return -1;
    memcpy(out,a,na); out[na]='/'; memcpy(out+na+1,b,nb+1);
    return 0;
}
static void touch(const char *path){
    FILE *f=fopen(path,"w");
    if(f){ fputs("rom",f); fclose(f); }
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char a[512], b[512], gba[512], nes[512], sub[512], gba2[512], path[512];
    CHECK(join(a,sizeof(a),argv[1],"A")==0);
    CHECK(join(b,sizeof(b),argv[1],"B")==0);
    CHECK(join(gba,sizeof(gba),a,"GBA")==0);
    CHECK(join(nes,sizeof(nes),a,"NES")==0);
    CHECK(join(sub,sizeof(sub),gba,"sub")==0);
    CHECK(join(gba2,sizeof(gba2),b,"GBA")==0);
    mkdir(a,0755); mkdir(b,0755); mkdir(gba,0755); mkdir(nes,0755); mkdir(sub,0755); mkdir(gba2,0755);
    CHECK(join(path,sizeof(path),gba,"a.gba")==0); touch(path);
    CHECK(join(path,sizeof(path),sub,"d.gba")==0); touch(path);
    CHECK(join(path,sizeof(path),gba,"notes.txt")==0); touch(path);
    CHECK(join(path,sizeof(path),nes,"b.nes")==0); touch(path);
    CHECK(join(path,sizeof(path),gba2,"c.gba")==0); touch(path);
    char empty[512];
    CHECK(join(empty,sizeof(empty),a,"EMPTY")==0);
    mkdir(empty,0755);

    const char *roots[2]={a,b};
    char lines[8][96];
    int trunc=0;
    int n=rom_counts(roots,2,lines,8,&trunc);
    CHECK(n==2);
    CHECK(trunc==0);
    CHECK(strcmp(lines[0],"GBA\t3")==0);
    CHECK(strcmp(lines[1],"NES\t1")==0);
    const char *bad[]={"../secret"};
    CHECK(rom_counts(bad,1,lines,8,&trunc)<0);
    n=rom_counts(roots,2,lines,1,&trunc);
    CHECK(n==1);
    CHECK(trunc==1);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("counts ok\n");
    return 0;
}
