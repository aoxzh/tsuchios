/* Host check for src/rstep.c. No display or device. */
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
    memcpy(path+n,"/game-rstep.txt",16);
    CHECK(rstep_lookup(path,"/rom/a.gba")<0);
    CHECK(rstep_set(path,"/rom/a.gba",2)==0);
    CHECK(rstep_set(path,"/rom/b.nes",8)==0);
    CHECK(rstep_lookup(path,"/rom/a.gba")==2);
    CHECK(rstep_lookup(path,"/rom/b.nes")==8);
    CHECK(rstep_set(path,"/rom/a.gba",1)==0);
    CHECK(rstep_lookup(path,"/rom/a.gba")==1);
    CHECK(rstep_set(path,"/rom/a.gba",4)==0);
    CHECK(rstep_lookup(path,"/rom/a.gba")==4);
    CHECK(rstep_set(path,"/rom/a.gba",6)==0);
    CHECK(rstep_lookup(path,"/rom/a.gba")==6);
    CHECK(rstep_set(path,"/rom/a.gba",3)<0);
    CHECK(rstep_set(path,"/rom/a.gba",0)<0);
    CHECK(rstep_lookup(path,"/rom/a.gba")==6);
    CHECK(rstep_set(path,"/rom/a.gba",-1)==0);
    CHECK(rstep_lookup(path,"/rom/a.gba")<0);
    CHECK(rstep_lookup(path,"/rom/b.nes")==8);
    CHECK(rstep_set(path,"bad\trom",1)<0);
    put_line(path,"01\t/rom/a.gba\n3\t/rom/b.nes\n10\t/rom/c.gba\n");
    CHECK(rstep_lookup(path,"/rom/a.gba")<0);
    CHECK(rstep_lookup(path,"/rom/b.nes")<0);
    CHECK(rstep_lookup(path,"/rom/c.gba")<0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("rstep ok\n");
    return 0;
}
