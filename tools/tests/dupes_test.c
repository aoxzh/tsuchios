/* Host check for src/dupes.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void touch(const char *path){
    FILE *f=fopen(path,"w");
    if(!f){ perror(path); return; }
    fputs("x\n",f);
    fclose(f);
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char root[512], p[700];
    snprintf(root,sizeof(root),"%s/Roms",argv[1]);
    mkdir(root,0755);
    snprintf(p,sizeof(p),"%s/GBA",root); mkdir(p,0755);
    snprintf(p,sizeof(p),"%s/GBA/disc",root); mkdir(p,0755);
    snprintf(p,sizeof(p),"%s/GBA/Mario.gba",root); touch(p);
    snprintf(p,sizeof(p),"%s/GBA/disc/mario.gba",root); touch(p);
    snprintf(p,sizeof(p),"%s/GBA/Zelda (USA).gba",root); touch(p);
    snprintf(p,sizeof(p),"%s/GBA/Zelda.gba",root); touch(p);
    snprintf(p,sizeof(p),"%s/GBA/Metroid.gba",root); touch(p);
    snprintf(p,sizeof(p),"%s/GBA/game.m3u",root); touch(p);
    /* rewrite as a playlist that names a missing disc */
    {
        FILE *mf=fopen(p,"w");
        if(mf){ fputs("present.chd\nmissing.chd\n",mf); fclose(mf); }
        snprintf(p,sizeof(p),"%s/GBA/present.chd",root); touch(p);
    }

    const char *roots[]={root};
    char lines[16][240];
    int trunc=0;
    int n=dupe_scan(roots,1,lines,16,&trunc);
    CHECK(n==4);
    CHECK(trunc==0);
    int mario=0, zelda=0, metroid=0, notes=0;
    for(int i=0;i<n;i++){
        if(strstr(lines[i],"mario\t")) mario++;
        if(strstr(lines[i],"zelda\t")) zelda++;
        if(strstr(lines[i],"metroid")) metroid++;
        if(strstr(lines[i],"notes")) notes++;
    }
    CHECK(mario==2);
    CHECK(zelda==2);
    CHECK(metroid==0);
    CHECK(notes==0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("dupes ok\n");
    return 0;
}
