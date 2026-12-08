/* Host check for src/gvol.c. No display or device. */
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
    if(n+15>sizeof(path)) return 2;
    memcpy(path,argv[1],n);
    memcpy(path+n,"/game-vol.txt",14);
    int db=99;
    CHECK(gvol_lookup(path,"/rom/a.gba",&db)<0);
    CHECK(gvol_set(path,"/rom/a.gba",-6)==0);
    CHECK(gvol_set(path,"/rom/b.nes",0)==0);
    CHECK(gvol_lookup(path,"/rom/a.gba",&db)==0&&db==-6);
    CHECK(gvol_lookup(path,"/rom/b.nes",&db)==0&&db==0);
    CHECK(gvol_set(path,"/rom/a.gba",13)<0);
    CHECK(gvol_set(path,"/rom/a.gba",-13)<0);
    CHECK(gvol_lookup(path,"/rom/a.gba",&db)==0&&db==-6);
    CHECK(gvol_set(path,"/rom/a.gba",12)==0);
    CHECK(gvol_lookup(path,"/rom/a.gba",&db)==0&&db==12);
    CHECK(gvol_clear(path,"/rom/a.gba")==0);
    CHECK(gvol_lookup(path,"/rom/a.gba",&db)<0);
    CHECK(gvol_lookup(path,"/rom/b.nes",&db)==0&&db==0);
    CHECK(gvol_set(path,"bad\trom",1)<0);
    put_line(path,"01\t/rom/a.gba\n-0\t/rom/b.nes\n1.5\t/rom/c.gba\n");
    CHECK(gvol_lookup(path,"/rom/a.gba",&db)<0);
    CHECK(gvol_lookup(path,"/rom/b.nes",&db)<0);
    CHECK(gvol_lookup(path,"/rom/c.gba",&db)<0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("gvol ok\n");
    return 0;
}
