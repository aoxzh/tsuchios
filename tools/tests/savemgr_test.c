/* Host check for src/savemgr.c. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void touch(const char *path, const char *body){
    FILE *f=fopen(path,"w");
    if(!f){ perror(path); return; }
    fputs(body,f);
    fclose(f);
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char p[512], q[512];
    snprintf(p,sizeof(p),"%s/Zelda.state1",argv[1]); touch(p,"slot1");
    snprintf(q,sizeof(q),"%s/Zelda.state1.png",argv[1]); touch(q,"png");
    snprintf(p,sizeof(p),"%s/Zelda.state",argv[1]); touch(p,"slot0");
    CHECK(save_slot_copy(argv[1], "/card/Roms/GBA/Zelda.gba", 1, 2)==0);
    snprintf(p,sizeof(p),"%s/Zelda.state2",argv[1]);
    CHECK(access(p,R_OK)==0);
    snprintf(p,sizeof(p),"%s/Zelda.state2.png",argv[1]);
    CHECK(access(p,R_OK)==0);
    CHECK(save_slot_delete(argv[1], "/card/Roms/GBA/Zelda.gba", 1)==0);
    snprintf(p,sizeof(p),"%s/Zelda.state1",argv[1]);
    CHECK(access(p,F_OK)!=0);
    snprintf(p,sizeof(p),"%s/Zelda.state1.png",argv[1]);
    CHECK(access(p,F_OK)!=0);
    snprintf(p,sizeof(p),"%s/Zelda.state",argv[1]);
    CHECK(access(p,R_OK)==0);
    CHECK(save_slot_delete(argv[1], "/card/Roms/GBA/Zelda.gba", 9)!=0);
    CHECK(save_slot_copy("../x", "Zelda.gba", 0, 1)!=0);
    CHECK(save_slot_delete(argv[1], "../Zelda.gba", 0)!=0);
    if(failures){ fprintf(stderr,"%d checks failed\n",failures); return 1; }
    printf("savemgr ok\n");
    return 0;
}
