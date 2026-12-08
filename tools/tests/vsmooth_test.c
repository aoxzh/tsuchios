/* Host check for src/vsmooth.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char path[512];
    size_t n=strlen(argv[1]);
    if(n+18>sizeof(path)) return 2;
    memcpy(path,argv[1],n);
    memcpy(path+n,"/game-smooth.txt",17);
    CHECK(vsmooth_lookup(path,"/rom/a.gba")<0);
    CHECK(vsmooth_set(path,"/rom/a.gba",1)==0);
    CHECK(vsmooth_set(path,"/rom/b.nes",0)==0);
    CHECK(vsmooth_lookup(path,"/rom/a.gba")==1);
    CHECK(vsmooth_lookup(path,"/rom/b.nes")==0);
    CHECK(vsmooth_set(path,"/rom/a.gba",0)==0);
    CHECK(vsmooth_lookup(path,"/rom/a.gba")==0);
    CHECK(vsmooth_set(path,"/rom/a.gba",-1)==0);
    CHECK(vsmooth_lookup(path,"/rom/a.gba")<0);
    CHECK(vsmooth_set(path,"/rom/a.gba",2)<0);
    CHECK(vsmooth_set(path,"bad\trom",1)<0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("vsmooth ok\n");
    return 0;
}
