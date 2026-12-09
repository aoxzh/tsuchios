/* Host check for src/rbuf.c. No display or device. */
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
    memcpy(path+n,"/game-rbuf.txt",15);
    CHECK(rbuf_lookup(path,"/rom/a.gba")<0);
    CHECK(rbuf_set(path,"/rom/a.gba",50)==0);
    CHECK(rbuf_set(path,"/rom/b.nes",10)==0);
    CHECK(rbuf_lookup(path,"/rom/a.gba")==50);
    CHECK(rbuf_lookup(path,"/rom/b.nes")==10);
    CHECK(rbuf_set(path,"/rom/a.gba",20)==0);
    CHECK(rbuf_lookup(path,"/rom/a.gba")==20);
    CHECK(rbuf_set(path,"/rom/a.gba",100)==0);
    CHECK(rbuf_lookup(path,"/rom/a.gba")==100);
    CHECK(rbuf_set(path,"/rom/a.gba",0)<0);
    CHECK(rbuf_set(path,"/rom/a.gba",15)<0);
    CHECK(rbuf_set(path,"/rom/a.gba",200)<0);
    CHECK(rbuf_lookup(path,"/rom/a.gba")==100);
    CHECK(rbuf_set(path,"/rom/a.gba",-1)==0);
    CHECK(rbuf_lookup(path,"/rom/a.gba")<0);
    CHECK(rbuf_lookup(path,"/rom/b.nes")==10);
    CHECK(rbuf_set(path,"bad\trom",50)<0);
    put_line(path,"010\t/rom/a.gba\n00\t/rom/b.nes\n15\t/rom/c.gba\n1000\t/rom/d.gba\n");
    CHECK(rbuf_lookup(path,"/rom/a.gba")<0);
    CHECK(rbuf_lookup(path,"/rom/b.nes")<0);
    CHECK(rbuf_lookup(path,"/rom/c.gba")<0);
    CHECK(rbuf_lookup(path,"/rom/d.gba")<0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("rbuf ok\n");
    return 0;
}
