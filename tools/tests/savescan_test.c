/* Host check for src/savescan.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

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
    char p[512];
    snprintf(p,sizeof(p),"%s/Zelda.state",argv[1]); touch(p,"aa");
    snprintf(p,sizeof(p),"%s/Zelda.state2",argv[1]); touch(p,"bbbb");
    snprintf(p,sizeof(p),"%s/Zelda.state2.png",argv[1]); touch(p,"png");
    snprintf(p,sizeof(p),"%s/Zelda.state.auto",argv[1]); touch(p,"auto");
    snprintf(p,sizeof(p),"%s/ZeldaKart.state",argv[1]); touch(p,"no");
    snprintf(p,sizeof(p),"%s/Other.state",argv[1]); touch(p,"no");

    /* Regression: >100 unrelated files in Saves must not hide this ROM's slots,
     * and .state10 must not collide with slot 10 (.state.auto). */
    for(int i=0;i<110;i++){
        snprintf(p,sizeof(p),"%s/AAA_Noise_%03d.state",argv[1],i);
        touch(p,"zz");
    }
    snprintf(p,sizeof(p),"%s/Zelda.state10",argv[1]); touch(p,"ten");

    SaveSlot slots[8];
    int n=saves_for_rom(argv[1],"/card/Roms/GBA/Zelda.gba",slots,8);
    CHECK(n==3);
    CHECK(slots[0].slot==10&&slots[0].bytes==4);
    CHECK(slots[1].slot==0&&slots[1].bytes==2&&slots[1].png==0);
    CHECK(slots[2].slot==2&&slots[2].bytes==4&&slots[2].png==1);
    CHECK(saves_for_stem(argv[1],"../Zelda",slots,8)<0);
    CHECK(saves_for_stem(argv[1],"Zelda/x",slots,8)<0);
    CHECK(saves_for_stem("/no/such", "Zelda", slots, 8)==0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("savescan ok\n");
    return 0;
}
