/* Host check for src/added.c. No display or device. */
#define _GNU_SOURCE
#include "tsuchi.h"

#include <fcntl.h>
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
static void stamp(const char *path, time_t t){
    struct timespec ts[2];
    ts[0].tv_sec=t; ts[0].tv_nsec=0;
    ts[1]=ts[0];
    utimensat(AT_FDCWD,path,ts,0);
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char gba[512], sub[512], path[512];
    CHECK(join(gba,sizeof(gba),argv[1],"GBA")==0);
    CHECK(join(sub,sizeof(sub),gba,"sub")==0);
    mkdir(gba,0755); mkdir(sub,0755);
    CHECK(join(path,sizeof(path),gba,"old.gba")==0); touch(path,"rom"); stamp(path,1000);
    CHECK(join(path,sizeof(path),gba,"mid.gba")==0); touch(path,"rom"); stamp(path,2000);
    CHECK(join(path,sizeof(path),gba,"new.gba")==0); touch(path,"rom"); stamp(path,3000);
    CHECK(join(path,sizeof(path),gba,"notes.txt")==0); touch(path,"readme"); stamp(path,9000);
    CHECK(join(path,sizeof(path),sub,"late.gba")==0); touch(path,"rom"); stamp(path,4000);

    const char *roots[1]={argv[1]};
    char lines[8][240];
    int trunc=0;
    int n=added_scan(roots,1,lines,8,&trunc);
    CHECK(n==4);
    CHECK(trunc==0);
    CHECK(strstr(lines[0],"late.gba")!=NULL);
    CHECK(strstr(lines[1],"new.gba")!=NULL);
    CHECK(strstr(lines[2],"mid.gba")!=NULL);
    CHECK(strstr(lines[3],"old.gba")!=NULL);
    CHECK(strncmp(lines[0],"4000\t",5)==0);
    for(int i=0;i<n;i++) CHECK(strstr(lines[i],"notes.txt")==NULL);

    const char *bad[]={"../secret"};
    CHECK(added_scan(bad,1,lines,8,&trunc)<0);
    n=added_scan(roots,1,lines,1,&trunc);
    CHECK(n==1);
    CHECK(trunc==1);
    CHECK(strstr(lines[0],"late.gba")!=NULL);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("added ok\n");
    return 0;
}
