/* Host check for names inside one playlist. No display or device. */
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
    char m3u[512], cue[512], disc[512];
    CHECK(join(m3u,sizeof(m3u),argv[1],"set.m3u")==0);
    CHECK(join(cue,sizeof(cue),argv[1],"game.cue")==0);
    CHECK(join(disc,sizeof(disc),argv[1],"disc1.chd")==0);
    touch(disc,"x");
    touch(m3u,"disc1.chd\ndisc2.chd\n../secret.chd\ndisc1.chd\n");
    touch(cue,"FILE \"track.bin\" BINARY\n  TRACK 01 MODE1/2352\n");

    char lines[8][96];
    int trunc=0;
    int n=playlist_tracks(m3u,lines,8,&trunc);
    CHECK(n==2);
    CHECK(trunc==0);
    CHECK(strcmp(lines[0],"1\tdisc1.chd")==0);
    CHECK(strcmp(lines[1],"0\tdisc2.chd")==0);
    n=playlist_tracks(cue,lines,8,&trunc);
    CHECK(n==1);
    CHECK(strcmp(lines[0],"0\ttrack.bin")==0);
    CHECK(playlist_tracks("../set.m3u",lines,8,&trunc)<0);
    CHECK(playlist_tracks(disc,lines,8,&trunc)<0);
    n=playlist_tracks(m3u,lines,1,&trunc);
    CHECK(n==1);
    CHECK(trunc==1);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("tracks ok\n");
    return 0;
}
