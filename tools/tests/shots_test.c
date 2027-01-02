/* Host check for src/shots.c. The files are markers, not images. */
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
    char path[512];
    CHECK(join(path,sizeof(path),argv[1],"old.bmp")==0); touch(path,"x"); stamp(path,1000);
    CHECK(join(path,sizeof(path),argv[1],"mid.jpg")==0); touch(path,"x"); stamp(path,2000);
    CHECK(join(path,sizeof(path),argv[1],"new.png")==0); touch(path,"x"); stamp(path,3000);
    CHECK(join(path,sizeof(path),argv[1],"readme.txt")==0); touch(path,"no"); stamp(path,9000);
    CHECK(join(path,sizeof(path),argv[1],"empty.png")==0); touch(path,"");

    char lines[8][240];
    int trunc=0;
    int n=shot_list(argv[1],lines,8,&trunc);
    CHECK(n==3);
    CHECK(trunc==0);
    CHECK(strstr(lines[0],"new.png")!=NULL);
    CHECK(strncmp(lines[0],"3000\t",5)==0);
    CHECK(strstr(lines[1],"mid.jpg")!=NULL);
    CHECK(strstr(lines[2],"old.bmp")!=NULL);
    for(int i=0;i<n;i++) CHECK(strstr(lines[i],"readme.txt")==NULL);
    CHECK(shot_list("../secret",lines,8,&trunc)<0);
    n=shot_list(argv[1],lines,1,&trunc);
    CHECK(n==1);
    CHECK(trunc==1);
    CHECK(strstr(lines[0],"new.png")!=NULL);
    CHECK(shot_list("/no/such/shots",lines,8,&trunc)==0);

    /* Regression: >64 screenshots must keep the newest entries, not first 64 by readdir. */
    for(int i=0;i<75;i++){
        char nm[64];
        snprintf(nm,sizeof(nm),"shot_%03d.png",i);
        CHECK(join(path,sizeof(path),argv[1],nm)==0);
        touch(path,"p");
        stamp(path,4000+i);
    }
    n=shot_list(argv[1],lines,8,&trunc);
    CHECK(n==8);
    CHECK(trunc==1);
    CHECK(strstr(lines[0],"shot_074.png")!=NULL);
    CHECK(strstr(lines[7],"shot_067.png")!=NULL);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("shots ok\n");
    return 0;
}
