/* Host check for src/sram.c. No display or device. */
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
    memcpy(path+n,"/game-sram.txt",15);
    CHECK(sram_lookup(path,"/rom/a.gba")<0);
    CHECK(sram_set(path,"/rom/a.gba",60)==0);
    CHECK(sram_set(path,"/rom/b.nes",0)==0);
    CHECK(sram_lookup(path,"/rom/a.gba")==60);
    CHECK(sram_lookup(path,"/rom/b.nes")==0);
    CHECK(sram_set(path,"/rom/a.gba",10)==0);
    CHECK(sram_lookup(path,"/rom/a.gba")==10);
    CHECK(sram_set(path,"/rom/a.gba",30)==0);
    CHECK(sram_lookup(path,"/rom/a.gba")==30);
    CHECK(sram_set(path,"/rom/a.gba",300)==0);
    CHECK(sram_lookup(path,"/rom/a.gba")==300);
    CHECK(sram_set(path,"/rom/a.gba",1)<0);
    CHECK(sram_set(path,"/rom/a.gba",15)<0);
    CHECK(sram_set(path,"/rom/a.gba",120)<0);
    CHECK(sram_lookup(path,"/rom/a.gba")==300);
    CHECK(sram_set(path,"/rom/a.gba",-1)==0);
    CHECK(sram_lookup(path,"/rom/a.gba")<0);
    CHECK(sram_lookup(path,"/rom/b.nes")==0);
    CHECK(sram_set(path,"bad\trom",60)<0);
    put_line(path,"00\t/rom/a.gba\n010\t/rom/b.nes\n15\t/rom/c.gba\n0300\t/rom/d.gba\n");
    CHECK(sram_lookup(path,"/rom/a.gba")<0);
    CHECK(sram_lookup(path,"/rom/b.nes")<0);
    CHECK(sram_lookup(path,"/rom/c.gba")<0);
    CHECK(sram_lookup(path,"/rom/d.gba")<0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("sram ok\n");
    return 0;
}
