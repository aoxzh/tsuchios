/* Host check for src/m3u.c. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void touch(const char *path){
    FILE *f=fopen(path,"w");
    if(!f){ perror(path); return; }
    fputs("x",f);
    fclose(f);
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char sys[512], p[600];
    snprintf(sys,sizeof(sys),"%s/PS",argv[1]);
    mkdir(sys,0755);
    snprintf(p,sizeof(p),"%s/Final Fantasy VII (Disc 1).cue",sys); touch(p);
    snprintf(p,sizeof(p),"%s/Final Fantasy VII (Disc 2).cue",sys); touch(p);
    snprintf(p,sizeof(p),"%s/Solo.cue",sys); touch(p);
    snprintf(p,sizeof(p),"%s/Already (Disc 1).chd",sys); touch(p);
    snprintf(p,sizeof(p),"%s/Already (Disc 2).chd",sys); touch(p);
    snprintf(p,sizeof(p),"%s/Already.m3u",sys); touch(p);

    const char *roots[1]={argv[1]};
    M3uGroup g[8];
    int trunc=0;
    int n=m3u_scan(roots,1,g,8,&trunc);
    CHECK(n==1);
    CHECK(!strcmp(g[0].stem,"Final Fantasy VII"));
    CHECK(g[0].ndisc==2);
    CHECK(g[0].disc_no[0]==1 && g[0].disc_no[1]==2);
    CHECK(m3u_write(&g[0])==0);
    snprintf(p,sizeof(p),"%s/Final Fantasy VII.m3u",sys);
    CHECK(access(p,R_OK)==0);
    CHECK(m3u_write(&g[0])!=0);
    n=m3u_scan(roots,1,g,8,&trunc);
    CHECK(n==0);
    CHECK(m3u_scan(NULL,0,g,8,&trunc)<0);

    /* Regression: [Disc N], Chinese markers (第N盘 / 盘N), and many single-disc
     * files must not starve real multi-disc sets when max is small. */
    for(int i=0;i<40;i++){
        snprintf(p,sizeof(p),"%s/SingleOnly_%02d (Disc 1).chd",sys,i);
        touch(p);
    }
    snprintf(p,sizeof(p),"%s/Chrono Cross [Disc 1].chd",sys); touch(p);
    snprintf(p,sizeof(p),"%s/Chrono Cross [Disc 2].chd",sys); touch(p);
    snprintf(p,sizeof(p),"%s/寄生前夜 盘1.chd",sys); touch(p);
    snprintf(p,sizeof(p),"%s/寄生前夜 盘2.chd",sys); touch(p);
    snprintf(p,sizeof(p),"%s/生化危机2 (第1盘).chd",sys); touch(p);
    snprintf(p,sizeof(p),"%s/生化危机2 (第2盘).chd",sys); touch(p);
    n=m3u_scan(roots,1,g,8,&trunc);
    CHECK(n==3);
    CHECK(trunc==0);
    int seen_cc=0, seen_pe=0, seen_re=0;
    for(int i=0;i<n;i++){
        if(!strcmp(g[i].stem,"Chrono Cross")&&g[i].ndisc==2) seen_cc=1;
        if(!strcmp(g[i].stem,"寄生前夜")&&g[i].ndisc==2) seen_pe=1;
        if(!strcmp(g[i].stem,"生化危机2")&&g[i].ndisc==2) seen_re=1;
    }
    CHECK(seen_cc && seen_pe && seen_re);

    if(failures){ fprintf(stderr,"%d checks failed\n",failures); return 1; }
    printf("m3u ok\n");
    return 0;
}
