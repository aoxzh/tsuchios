/* Host test for boot-into-last-game selection. No display. */
#include "tsuchi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails;

static void check(int ok, const char *msg){
    if(!ok){ fprintf(stderr,"FAIL %s\n",msg); fails++; }
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: bootlast_test DIR\n"); return 2; }
    char hist[512], hid[512], flag[512], rom_ok[512], rom_gone[512], out[600];
    snprintf(hist,sizeof(hist),"%s/history.txt",argv[1]);
    snprintf(hid,sizeof(hid),"%s/hidden.txt",argv[1]);
    snprintf(flag,sizeof(flag),"%s/boot-last",argv[1]);
    snprintf(rom_ok,sizeof(rom_ok),"%s/keep.gba",argv[1]);
    snprintf(rom_gone,sizeof(rom_gone),"%s/gone.gba",argv[1]);

    FILE *f=fopen(rom_ok,"w");
    if(!f) return 2;
    fputs("rom\n",f);
    fclose(f);

    f=fopen(hist,"w");
    if(!f) return 2;
    fprintf(f,"%s\n%s\n",rom_gone,rom_ok);
    fclose(f);

    check(boot_last_on(0)==0,"default off");
    check(boot_last_on(1)==1,"on");
    check(boot_last_on(2)==0,"other values stay off");

    check(boot_last_pick(hist,hid,out,sizeof(out))==0,"skips a missing newest rom");
    check(strcmp(out,rom_ok)==0,"picks the next rom that is still on the card");

    f=fopen(hid,"w");
    if(!f) return 2;
    fprintf(f,"%s\n",rom_ok);
    fclose(f);
    check(boot_last_pick(hist,hid,out,sizeof(out))==1,"a hidden rom is not resumed");
    check(out[0]==0,"no path when every history entry is skipped");

    check(boot_last_claim(flag)==1,"first claim wins");
    check(boot_last_claim(flag)==0,"second claim is refused");
    check(boot_last_claim("/tmp/../nope")==0,"dot-dot flag is refused");

    if(fails){ fprintf(stderr,"%d checks failed\n",fails); return 1; }
    printf("PASS bootlast_test\n");
    return 0;
}
