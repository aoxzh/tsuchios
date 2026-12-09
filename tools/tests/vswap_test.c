/* Host check for src/vswap.c. No display or device. */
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
    if(n+17>sizeof(path)) return 2;
    memcpy(path,argv[1],n);
    memcpy(path+n,"/game-vswap.txt",16);
    CHECK(vswap_lookup(path,"/rom/a.gba")<0);
    CHECK(vswap_set(path,"/rom/a.gba",2)==0);
    CHECK(vswap_set(path,"/rom/b.nes",1)==0);
    CHECK(vswap_lookup(path,"/rom/a.gba")==2);
    CHECK(vswap_lookup(path,"/rom/b.nes")==1);
    CHECK(vswap_set(path,"/rom/a.gba",3)==0);
    CHECK(vswap_lookup(path,"/rom/a.gba")==3);
    CHECK(vswap_set(path,"/rom/a.gba",4)==0);
    CHECK(vswap_lookup(path,"/rom/a.gba")==4);
    CHECK(vswap_set(path,"/rom/a.gba",0)<0);
    CHECK(vswap_set(path,"/rom/a.gba",5)<0);
    CHECK(vswap_lookup(path,"/rom/a.gba")==4);
    CHECK(vswap_set(path,"/rom/a.gba",-1)==0);
    CHECK(vswap_lookup(path,"/rom/a.gba")<0);
    CHECK(vswap_lookup(path,"/rom/b.nes")==1);
    CHECK(vswap_set(path,"bad\trom",2)<0);
    put_line(path,"01\t/rom/a.gba\n0\t/rom/b.nes\n5\t/rom/c.gba\n");
    CHECK(vswap_lookup(path,"/rom/a.gba")<0);
    CHECK(vswap_lookup(path,"/rom/b.nes")<0);
    CHECK(vswap_lookup(path,"/rom/c.gba")<0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("vswap ok\n");
    return 0;
}
