/* Host check for src/favpaths.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int only_keep(const char *rom, void *ctx){
    (void)ctx;
    return rom&&!strcmp(rom,"/rom/keep.gba");
}

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char path[512];
    snprintf(path,sizeof(path),"%s/fav.txt",argv[1]);
    const char *roms[]={"/rom/a.gba","bad\nrow","/rom/b.nes",""};
    CHECK(fav_paths_write(path,roms,4)==0);
    char rows[4][180];
    int n=fav_paths_read(path,rows,4);
    CHECK(n==2);
    CHECK(strcmp(rows[0],"/rom/a.gba")==0);
    CHECK(strcmp(rows[1],"/rom/b.nes")==0);
    CHECK(fav_paths_write(path,NULL,0)==0);
    CHECK(fav_paths_read(path,rows,4)==0);
    CHECK(fav_paths_read("/no/such/fav.txt",rows,4)==0);
    CHECK(fav_paths_write(NULL,roms,1)<0);

    /* A favourite whose ROM is gone must survive a rewrite that only knows
     * the games still on the card. */
    const char *both[]={"/rom/keep.gba","/rom/gone.gba"};
    CHECK(fav_paths_write(path,both,2)==0);
    const char *keep[]={"/rom/keep.gba"};
    CHECK(fav_paths_rewrite(path,keep,1,only_keep,NULL)==0);
    n=fav_paths_read(path,rows,4);
    CHECK(n==2);
    CHECK(strcmp(rows[0],"/rom/keep.gba")==0);
    CHECK(strcmp(rows[1],"/rom/gone.gba")==0);
    /* Unstarring the ROM that is still here drops that path and keeps the missing one. */
    CHECK(fav_paths_rewrite(path,NULL,0,only_keep,NULL)==0);
    n=fav_paths_read(path,rows,4);
    CHECK(n==1);
    CHECK(strcmp(rows[0],"/rom/gone.gba")==0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("favpaths ok\n");
    return 0;
}
