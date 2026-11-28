/* Game video preview.
 *
 * Plays a local video file or an http(s) URL that the scraper recorded, using
 * an external player. Nothing is linked in and no codec ships with the launcher:
 * the OS image may or may not have mpv/ffplay, so the caller gets a clear
 * "not installed" result and the info page turns it into a toast.
 *
 * Kept free of UI/display dependencies so tools/tests/test-video.sh can
 * compile it on the host. TSUCHI_VIDEO_PLAYER overrides the player command
 * (useful for tests and for a custom build).
 */
#define _GNU_SOURCE
#include "tsuchi.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *find_player(void){
    const char *env=getenv("TSUCHI_VIDEO_PLAYER");
    if(env&&*env){
        if(!strcmp(env,"none")||!strcmp(env,"off")) return NULL;  /* tests / disable */
        return env;
    }
    static const char *cand[]={
        "/usr/bin/mpv", "/usr/local/bin/mpv", "/mnt/system/usr/bin/mpv",
        "/usr/bin/ffplay", "/usr/local/bin/ffplay",
        "/usr/bin/mplayer", "/usr/bin/gst-play-1.0",
        NULL
    };
    for(int i=0;cand[i];i++) if(access(cand[i],X_OK)==0) return cand[i];
    return NULL;
}

int video_player_available(void){ return find_player()!=NULL; }

/* 0 ok, -1 empty path, -2 no player. The command is shell-quoted. */
int video_cmd(const char *video, char *out, int n){
    if(out&&n>0) out[0]=0;
    if(!video||!*video) return -1;
    const char *player=find_player();
    if(!player) return -2;
    const char *env=getenv("TSUCHI_VIDEO_PLAYER");
    char qv[1100]; shell_quote(video,qv,sizeof(qv));
    if(env&&*env){
        /* A custom command is used verbatim, so flags can be included. */
        snprintf(out,(size_t)n,"%s %s",env,qv);
        return 0;
    }
    const char *base=path_basename(player);
    if(strstr(base,"mpv"))
        snprintf(out,(size_t)n,"%s --fs --no-osc --really-quiet --no-input-terminal %s",player,qv);
    else if(strstr(base,"ffplay"))
        snprintf(out,(size_t)n,"%s -fs -autoexit -loglevel error -nostdin %s",player,qv);
    else if(strstr(base,"gst-play"))
        snprintf(out,(size_t)n,"%s %s",player,qv);
    else
        snprintf(out,(size_t)n,"%s %s",player,qv);
    return 0;
}

/* Play and wait (the launcher is single-threaded). Returns 0, -2 or -3. */
int video_play(const char *video, char *msg, int n){
    char cmd[1600];
    int rc=video_cmd(video,cmd,sizeof(cmd));
    if(rc==-1){ snprintf(msg,(size_t)n,"%s","没有可播放的视频"); return -1; }
    if(rc==-2){ snprintf(msg,(size_t)n,"%s","未安装视频播放器（mpv / ffplay）"); return -2; }
    if(system(cmd)!=0){ snprintf(msg,(size_t)n,"%s","播放器退出异常"); return -3; }
    snprintf(msg,(size_t)n,"%s","播放结束");
    return 0;
}
