/* Host check for src/hidden.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char path[512];
    snprintf(path,sizeof(path),"%s/hidden.txt",argv[1]);
    CHECK(hidden_has(path,"/rom/a.gba")==0);
    CHECK(hidden_set(path,"/rom/a.gba",1)==0);
    CHECK(hidden_set(path,"/rom/b.nes",1)==0);
    CHECK(hidden_has(path,"/rom/a.gba")==1);
    CHECK(hidden_set(path,"/rom/a.gba",1)==0);
    char rows[4][180];
    int n=hidden_read(path,rows,4);
    CHECK(n==2);
    CHECK(hidden_set(path,"/rom/a.gba",0)==0);
    CHECK(hidden_has(path,"/rom/a.gba")==0);
    CHECK(hidden_has(path,"/rom/b.nes")==1);
    CHECK(hidden_set(path,"bad\trom",1)<0);
    CHECK(hidden_set(path,"/rom/c.gba",2)<0);
    CHECK(hidden_read("/no/such/hidden.txt",rows,4)==0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("hidden ok\n");
    return 0;
}
