/* Host check for src/aspect.c. No display or device. */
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
    if(n+18>sizeof(path)) return 2;
    memcpy(path,argv[1],n);
    memcpy(path+n,"/game-aspect.txt",17);
    CHECK(aspect_lookup(path,"/rom/a.gba")<0);
    CHECK(aspect_set(path,"/rom/a.gba",1)==0);
    CHECK(aspect_set(path,"/rom/b.nes",22)==0);
    CHECK(aspect_lookup(path,"/rom/a.gba")==1);
    CHECK(aspect_lookup(path,"/rom/b.nes")==22);
    CHECK(aspect_set(path,"/rom/a.gba",0)==0);
    CHECK(aspect_lookup(path,"/rom/a.gba")==0);
    CHECK(aspect_set(path,"/rom/a.gba",5)==0);
    CHECK(aspect_lookup(path,"/rom/a.gba")==5);
    CHECK(aspect_set(path,"/rom/a.gba",2)<0);
    CHECK(aspect_set(path,"/rom/a.gba",4)<0);
    CHECK(aspect_set(path,"/rom/a.gba",21)<0);
    CHECK(aspect_lookup(path,"/rom/a.gba")==5);
    CHECK(aspect_set(path,"/rom/a.gba",-1)==0);
    CHECK(aspect_lookup(path,"/rom/a.gba")<0);
    CHECK(aspect_lookup(path,"/rom/b.nes")==22);
    CHECK(aspect_set(path,"bad\trom",1)<0);
    put_line(path,"00\t/rom/a.gba\n02\t/rom/b.nes\n4\t/rom/c.gba\n");
    CHECK(aspect_lookup(path,"/rom/a.gba")<0);
    CHECK(aspect_lookup(path,"/rom/b.nes")<0);
    CHECK(aspect_lookup(path,"/rom/c.gba")<0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("aspect ok\n");
    return 0;
}
