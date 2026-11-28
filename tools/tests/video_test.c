/* Host-side check for src/video.c: command building, quoting and the
 * missing-player fallback. TSUCHI_VIDEO_PLAYER points at a fake player. */
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

static int failures;
#define CHECK(c) do { if(!(c)){ fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c); failures++; } } while(0)

int main(int argc,char**argv){
    if(argc<2){ fprintf(stderr,"usage: %s <tmpdir>\n",argv[0]); return 2; }
    char cmd[1600], msg[200];
    setenv("TSUCHI_VIDEO_PLAYER","none",1);
    CHECK(!video_player_available());
    CHECK(video_cmd("/roms/001 C 超级马里奥.mp4",cmd,sizeof(cmd))==-2);
    CHECK(video_play("/roms/x.mp4",msg,sizeof(msg))==-2);
    CHECK(strstr(msg,"mpv")&&strstr(msg,"ffplay"));

    CHECK(video_cmd("",cmd,sizeof(cmd))==-1);
    CHECK(video_play("",msg,sizeof(msg))==-1);

    char log[700]; snprintf(log,sizeof(log),"%s/argv.txt",argv[1]);
    char fake[700]; snprintf(fake,sizeof(fake),"%s/player",argv[1]);
    FILE*f=fopen(fake,"w");
    if(f){ fputs("#!/bin/sh\nprintf '%s\\n' \"$@\" > \"$TSUCHI_VIDEO_LOG\"\n",f); fclose(f); }
    chmod(fake,0755);
    setenv("TSUCHI_VIDEO_PLAYER",fake,1);
    setenv("TSUCHI_VIDEO_LOG",log,1);
    CHECK(video_player_available());
    CHECK(video_cmd("https://example.com/clip.mp4",cmd,sizeof(cmd))==0);
    CHECK(strstr(cmd,fake)&&strstr(cmd,"https://example.com/clip.mp4"));
    CHECK(video_play("/roms/001 C 超级马里奥.mp4",msg,sizeof(msg))==0);
    CHECK(strcmp(msg,"播放结束")==0);
    char *got=NULL; long gl=0;
    f=fopen(log,"rb");
    if(f){ fseek(f,0,SEEK_END); gl=ftell(f); fseek(f,0,SEEK_SET); got=malloc((size_t)gl+1);
           if(got){ size_t r=fread(got,1,(size_t)gl,f); got[r]=0; } fclose(f); }
    CHECK(got&&strstr(got,"/roms/001 C 超级马里奥.mp4"));

    /* a quoted single quote survives the shell */
    setenv("TSUCHI_VIDEO_LOG",log,1);
    CHECK(video_play("/roms/it's here.mp4",msg,sizeof(msg))==0);
    if(got){ free(got); got=NULL; }
    f=fopen(log,"rb");
    if(f){ fseek(f,0,SEEK_END); gl=ftell(f); fseek(f,0,SEEK_SET); got=malloc((size_t)gl+1);
           if(got){ size_t r=fread(got,1,(size_t)gl,f); got[r]=0; } fclose(f); }
    CHECK(got&&strstr(got,"/roms/it's here.mp4"));
    if(got)free(got);

    if(failures){ fprintf(stderr,"%d video check(s) failed\n",failures); return 1; }
    printf("video: player lookup, quoting, missing-player message OK\n");
    return 0;
}
