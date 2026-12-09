/* Host checks for src/pmcheck.c. A temp root stands in for /. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void touch(const char *path){
    FILE *f=fopen(path,"w"); if(!f){ perror(path); return; }
    fputs("x\n",f); fclose(f);
}

int main(int argc,char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n",argv[0]); return 2; }
    CHECK(pm_need_count()==3);
    CHECK(strstr(pm_need_path(0),"bash")!=NULL);
    CHECK(!pm_ready(argv[1]));
    CHECK(!pm_need_ok(argv[1],0));

    char p[512];
    snprintf(p,sizeof(p),"%s/usr",argv[1]); mkdir(p,0755);
    snprintf(p,sizeof(p),"%s/usr/bin",argv[1]); mkdir(p,0755);
    snprintf(p,sizeof(p),"%s/usr/lib",argv[1]); mkdir(p,0755);
    snprintf(p,sizeof(p),"%s/usr/bin/bash",argv[1]); touch(p);
    CHECK(pm_need_ok(argv[1],0));
    CHECK(!pm_ready(argv[1]));
    snprintf(p,sizeof(p),"%s/usr/bin/python3",argv[1]); touch(p);
    snprintf(p,sizeof(p),"%s/usr/lib/libSDL2-2.0.so.0",argv[1]); touch(p);
    CHECK(pm_ready(argv[1]));
    CHECK(!pm_ready(NULL));

    if(failures){ fprintf(stderr,"%d checks failed\n",failures); return 1; }
    printf("pmcheck ok\n");
    return 0;
}
