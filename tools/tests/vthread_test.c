/* Host check for src/vthread.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char path[512];
    snprintf(path,sizeof(path),"%s/game-thread.txt",argv[1]);
    CHECK(vthread_lookup(path,"/rom/a.gba")<0);
    CHECK(vthread_set(path,"/rom/a.gba",1)==0);
    CHECK(vthread_set(path,"/rom/b.nes",0)==0);
    CHECK(vthread_lookup(path,"/rom/a.gba")==1);
    CHECK(vthread_lookup(path,"/rom/b.nes")==0);
    CHECK(vthread_set(path,"/rom/a.gba",0)==0);
    CHECK(vthread_lookup(path,"/rom/a.gba")==0);
    CHECK(vthread_lookup(path,"/rom/b.nes")==0);
    CHECK(vthread_set(path,"/rom/a.gba",-1)==0);
    CHECK(vthread_lookup(path,"/rom/a.gba")<0);
    CHECK(vthread_set(path,"/rom/a.gba",2)<0);
    CHECK(vthread_set(path,"bad\trom",1)<0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("vthread ok\n");
    return 0;
}
