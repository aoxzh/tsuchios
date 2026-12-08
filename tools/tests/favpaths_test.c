/* Host check for src/favpaths.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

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

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("favpaths ok\n");
    return 0;
}
