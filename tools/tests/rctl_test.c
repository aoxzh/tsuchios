/* Host check for src/rctl.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void put_line(const char *path, const char *text){
    FILE *f=fopen(path,"w");
    if(!f){ failures++; return; }
    fputs(text,f);
    fclose(f);
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char path[512];
    size_t n=strlen(argv[1]);
    if(n+16>sizeof(path)) return 2;
    memcpy(path,argv[1],n);
    memcpy(path+n,"/game-rctl.txt",15);
    CHECK(rctl_lookup(path,"/rom/a.gba")<0);
    CHECK(rctl_set(path,"/rom/a.gba",1)==0);
    CHECK(rctl_set(path,"/rom/b.nes",0)==0);
    CHECK(rctl_lookup(path,"/rom/a.gba")==1);
    CHECK(rctl_lookup(path,"/rom/b.nes")==0);
    CHECK(rctl_set(path,"/rom/a.gba",0)==0);
    CHECK(rctl_lookup(path,"/rom/a.gba")==0);
    CHECK(rctl_set(path,"/rom/a.gba",2)<0);
    CHECK(rctl_lookup(path,"/rom/a.gba")==0);
    CHECK(rctl_set(path,"/rom/a.gba",-1)==0);
    CHECK(rctl_lookup(path,"/rom/a.gba")<0);
    CHECK(rctl_lookup(path,"/rom/b.nes")==0);
    CHECK(rctl_set(path,"bad\trom",1)<0);
    put_line(path,"00\t/rom/a.gba\n01\t/rom/b.nes\n2\t/rom/c.gba\n");
    CHECK(rctl_lookup(path,"/rom/a.gba")<0);
    CHECK(rctl_lookup(path,"/rom/b.nes")<0);
    CHECK(rctl_lookup(path,"/rom/c.gba")<0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("rctl ok\n");
    return 0;
}
