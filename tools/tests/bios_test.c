/* Host check for src/bios.c. Empty files stand in for BIOS names.
 * Nothing here is a real BIOS image. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void touch(const char *dir, const char *name){
    size_t dl=strlen(dir), nl=strlen(name);
    if(dl+1+nl+1>512) return;
    char p[512];
    memcpy(p,dir,dl); p[dl]='/'; memcpy(p+dl+1,name,nl+1);
    FILE *f=fopen(p,"w");
    if(f){ fputs("x",f); fclose(f); }
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char rows[16][96];
    int trunc=0;
    CHECK(bios_status(argv[1],"FC")==0);
    CHECK(bios_status(argv[1],"PS")==2);
    CHECK(bios_status(argv[1],"NDS")==2);
    int n=bios_report(argv[1],rows,16,&trunc);
    CHECK(n==10);
    CHECK(trunc==0);
    CHECK(strcmp(rows[0],"PS\tmissing")==0);
    CHECK(strcmp(rows[7],"NDS\tmissing\tbios7.bin")==0);
    CHECK(bios_report("../secret",rows,16,&trunc)<0);

    touch(argv[1],"scph5501.bin");
    CHECK(bios_status(argv[1],"PS")==1);
    n=bios_report(argv[1],rows,16,&trunc);
    CHECK(strcmp(rows[0],"PS\tok")==0);

    touch(argv[1],"bios7.bin");
    CHECK(bios_status(argv[1],"NDS")==2);
    touch(argv[1],"bios9.bin");
    touch(argv[1],"firmware.bin");
    CHECK(bios_status(argv[1],"NDS")==1);
    n=bios_report(argv[1],rows,16,&trunc);
    int nds_ok=0;
    for(int i=0;i<n;i++) if(!strcmp(rows[i],"NDS\tok")) nds_ok=1;
    CHECK(nds_ok);

    CHECK(bios_report(argv[1],rows,3,&trunc)==3);
    CHECK(trunc==1);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("bios ok\n");
    return 0;
}
