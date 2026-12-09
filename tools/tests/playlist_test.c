/* Host check for src/playlist.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void write_file(const char *path, const char *body){
    FILE *f=fopen(path,"w");
    if(!f){ perror(path); return; }
    fputs(body,f);
    fclose(f);
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char dir[512], p[700];
    snprintf(dir,sizeof(dir),"%s/PSX",argv[1]);
    mkdir(argv[1],0755);
    mkdir(dir,0755);
    snprintf(p,sizeof(p),"%s/disc1.chd",dir);
    write_file(p,"disc");
    snprintf(p,sizeof(p),"%s/game.m3u",dir);
    write_file(p,"disc1.chd\ndisc2.chd\n../secret.chd\n");
    snprintf(p,sizeof(p),"%s/game.cue",dir);
    write_file(p,"FILE \"track.bin\" BINARY\nFILE \"disc1.chd\" BINARY\n");
    snprintf(p,sizeof(p),"%s/game.gdi",dir);
    write_file(p,"1\n1 0 4 2352 \"track.gdi\" 0\n");

    char miss[8][80];
    snprintf(p,sizeof(p),"%s/game.m3u",dir);
    int n=playlist_missing(p,miss,8);
    CHECK(n==1);
    CHECK(strcmp(miss[0],"disc2.chd")==0);

    snprintf(p,sizeof(p),"%s/game.cue",dir);
    n=playlist_missing(p,miss,8);
    CHECK(n==1);
    CHECK(strcmp(miss[0],"track.bin")==0);

    snprintf(p,sizeof(p),"%s/game.gdi",dir);
    n=playlist_missing(p,miss,8);
    CHECK(n==1);
    CHECK(strcmp(miss[0],"track.gdi")==0);

    const char *roots[]={argv[1]};
    char lines[8][240];
    int trunc=0;
    n=playlist_scan(roots,1,lines,8,&trunc);
    CHECK(n==3);
    CHECK(trunc==0);
    int saw=0;
    for(int i=0;i<n;i++) if(strstr(lines[i],"disc2.chd")) saw=1;
    CHECK(saw==1);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("playlist ok\n");
    return 0;
}
