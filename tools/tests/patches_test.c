/* Host check for src/patches.c. The patch files are empty markers, not real patches. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static int join(char *out, int cap, const char *a, const char *b){
    size_t na=strlen(a), nb=strlen(b);
    if((int)(na+1+nb+1)>cap) return -1;
    memcpy(out,a,na); out[na]='/'; memcpy(out+na+1,b,nb+1);
    return 0;
}
static void touch(const char *path, const char *body){
    FILE *f=fopen(path,"w");
    if(f){ fputs(body,f); fclose(f); }
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char gba[512], sub[512], path[512];
    CHECK(join(gba,sizeof(gba),argv[1],"GBA")==0);
    CHECK(join(sub,sizeof(sub),gba,"sub")==0);
    mkdir(gba,0755); mkdir(sub,0755);
    CHECK(join(path,sizeof(path),gba,"Zelda.gba")==0); touch(path,"rom");
    CHECK(join(path,sizeof(path),gba,"Zelda.ips")==0); touch(path,"x");
    CHECK(join(path,sizeof(path),gba,"Link.gba")==0); touch(path,"rom");
    CHECK(join(path,sizeof(path),gba,"Link.bps")==0); touch(path,"x");
    CHECK(join(path,sizeof(path),gba,"Both.gba")==0); touch(path,"rom");
    CHECK(join(path,sizeof(path),gba,"Both.ips")==0); touch(path,"x");
    CHECK(join(path,sizeof(path),gba,"Both.bps")==0); touch(path,"x");
    CHECK(join(path,sizeof(path),gba,"notes.txt")==0); touch(path,"readme");
    CHECK(join(path,sizeof(path),gba,"notes.ips")==0); touch(path,"x");
    CHECK(join(path,sizeof(path),sub,"Metroid.gba")==0); touch(path,"rom");

    const char *roots[1]={argv[1]};
    char lines[8][240];
    int trunc=0;
    int n=patch_scan(roots,1,lines,8,&trunc);
    CHECK(n==4);
    CHECK(trunc==0);
    int ips_z=0, bps_l=0, ips_b=0, bps_b=0, notes=0, met=0;
    for(int i=0;i<n;i++){
        if(strstr(lines[i],"notes")) notes=1;
        if(strstr(lines[i],"Metroid")) met=1;
        if(!strncmp(lines[i],"ips\t",4)&&strstr(lines[i],"Zelda.gba")) ips_z=1;
        if(!strncmp(lines[i],"bps\t",4)&&strstr(lines[i],"Link.gba")) bps_l=1;
        if(!strncmp(lines[i],"ips\t",4)&&strstr(lines[i],"Both.gba")) ips_b=1;
        if(!strncmp(lines[i],"bps\t",4)&&strstr(lines[i],"Both.gba")) bps_b=1;
    }
    CHECK(ips_z&&bps_l&&ips_b&&bps_b);
    CHECK(!notes&&!met);
    CHECK(strcmp(lines[0],lines[1])<=0);

    const char *bad[]={"../secret"};
    CHECK(patch_scan(bad,1,lines,8,&trunc)<0);
    n=patch_scan(roots,1,lines,1,&trunc);
    CHECK(n==1);
    CHECK(trunc==1);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("patches ok\n");
    return 0;
}
