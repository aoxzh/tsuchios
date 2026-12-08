/* Host check for src/sidecar.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void touch(const char *path, const char *body){
    FILE *f=fopen(path,"w");
    if(f){ fputs(body,f); fclose(f); }
}

static int join(char *out, int cap, const char *a, const char *b){
    size_t na=strlen(a), nb=strlen(b);
    if((int)(na+1+nb+1)>cap) return -1;
    memcpy(out,a,na); out[na]='/'; memcpy(out+na+1,b,nb+1);
    return 0;
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char gba[512], sub[512], imgs[512], simg[512], path[512];
    CHECK(join(gba,sizeof(gba),argv[1],"GBA")==0);
    CHECK(join(sub,sizeof(sub),gba,"sub")==0);
    CHECK(join(imgs,sizeof(imgs),gba,"Imgs")==0);
    CHECK(join(simg,sizeof(simg),sub,"Imgs")==0);
    mkdir(gba,0755); mkdir(sub,0755); mkdir(imgs,0755); mkdir(simg,0755);
    CHECK(join(path,sizeof(path),gba,"Zelda.gba")==0); touch(path,"rom");
    CHECK(join(path,sizeof(path),imgs,"Zelda.png")==0); touch(path,"png");
    CHECK(join(path,sizeof(path),gba,"Link.gba")==0); touch(path,"rom");
    CHECK(join(path,sizeof(path),gba,"notes.txt")==0); touch(path,"readme");
    CHECK(join(path,sizeof(path),sub,"Metroid.gba")==0); touch(path,"rom");
    CHECK(join(path,sizeof(path),simg,"Metroid.png")==0); touch(path,"png");
    CHECK(join(path,sizeof(path),sub,"Kid.gba")==0); touch(path,"rom");

    const char *roots[1]={argv[1]};
    char lines[8][240];
    int trunc=0;
    int n=sidecar_scan(roots,1,lines,8,&trunc);
    CHECK(n==2);
    CHECK(trunc==0);
    int link=0, kid=0, zelda=0, met=0, notes=0;
    for(int i=0;i<n;i++){
        if(strstr(lines[i],"Link.gba")) link=1;
        if(strstr(lines[i],"Kid.gba")) kid=1;
        if(strstr(lines[i],"Zelda.gba")) zelda=1;
        if(strstr(lines[i],"Metroid.gba")) met=1;
        if(strstr(lines[i],"notes.txt")) notes=1;
    }
    CHECK(link&&kid);
    CHECK(!zelda&&!met&&!notes);
    CHECK(strcmp(lines[0],lines[1])<0);

    const char *bad[]={"../secret"};
    CHECK(sidecar_scan(bad,1,lines,8,&trunc)<0);
    n=sidecar_scan(roots,1,lines,1,&trunc);
    CHECK(n==1);
    CHECK(trunc==1);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("sidecar ok\n");
    return 0;
}
