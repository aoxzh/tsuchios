/* Host check for src/latency.c. No display or device. */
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
    if(n+19>sizeof(path)) return 2;
    memcpy(path,argv[1],n);
    memcpy(path+n,"/game-latency.txt",18);
    CHECK(latency_lookup(path,"/rom/a.gba")<0);
    CHECK(latency_set(path,"/rom/a.gba",64)==0);
    CHECK(latency_set(path,"/rom/b.nes",128)==0);
    CHECK(latency_lookup(path,"/rom/a.gba")==64);
    CHECK(latency_lookup(path,"/rom/b.nes")==128);
    CHECK(latency_set(path,"/rom/a.gba",32)==0);
    CHECK(latency_lookup(path,"/rom/a.gba")==32);
    CHECK(latency_set(path,"/rom/a.gba",96)==0);
    CHECK(latency_lookup(path,"/rom/a.gba")==96);
    CHECK(latency_set(path,"/rom/a.gba",48)<0);
    CHECK(latency_set(path,"/rom/a.gba",0)<0);
    CHECK(latency_set(path,"/rom/a.gba",256)<0);
    CHECK(latency_lookup(path,"/rom/a.gba")==96);
    CHECK(latency_set(path,"/rom/a.gba",-1)==0);
    CHECK(latency_lookup(path,"/rom/a.gba")<0);
    CHECK(latency_lookup(path,"/rom/b.nes")==128);
    CHECK(latency_set(path,"bad\trom",64)<0);
    put_line(path,"064\t/rom/a.gba\n16\t/rom/b.nes\n64.0\t/rom/c.gba\n");
    CHECK(latency_lookup(path,"/rom/a.gba")<0);
    CHECK(latency_lookup(path,"/rom/b.nes")<0);
    CHECK(latency_lookup(path,"/rom/c.gba")<0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("latency ok\n");
    return 0;
}
