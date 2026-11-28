/* In-game quick menu: state/command module.
 *
 * Two pieces, both usable without the UI:
 *
 *   1. RetroArch network commands over UDP 127.0.0.1:55355 (enabled by
 *      <config>/retroarch-override.cfg). Used by the power daemon when the
 *      game is paused for the quick menu and by `osctl game ...`.
 *   2. Save-state helpers: find the newest slot, promote it to the
 *      ".state.auto" file that play.sh's one-shot entry loads, and copy a
 *      state to another slot.
 *
 * The device cannot draw the launcher over RetroArch's GL surface, so the
 * quick menu works like Pickles' pause menu: save + screenshot + quit, show
 * our own menu, then relaunch with entry-auto (docs/ingame.md).
 *
 * Kept free of UI/display dependencies; tools/tests/test-quickmenu.sh runs it
 * on the host with an empty display and a fake UDP listener.
 */
#define _GNU_SOURCE
#include "tsuchi.h"
#include "paths.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <poll.h>
#include <errno.h>

static const struct { const char *name, *cmd; } ACTIONS[]={
    {"save",     "SAVE_STATE"},
    {"load",     "LOAD_STATE"},
    {"shot",     "SCREENSHOT"},
    {"menu",     "MENU_TOGGLE"},
    {"pause",    "PAUSE_TOGGLE"},
    {"fast",     "FAST_FORWARD_HOLD"},
    {"reset",    "RESET"},
    {"exit",     "QUIT"},
    {"status",   NULL},
};
#define NACTIONS ((int)(sizeof(ACTIONS)/sizeof(ACTIONS[0])))

int qm_command_for(const char *action, const char **cmd){
    if(cmd) *cmd=NULL;
    if(!action) return -1;
    for(int i=0;i<NACTIONS;i++) if(!strcmp(ACTIONS[i].name,action)){
        if(cmd) *cmd=ACTIONS[i].cmd;
        return ACTIONS[i].cmd?0:1;      /* 1 = status, no UDP command */
    }
    return -1;
}

int qm_action_count(void){ return NACTIONS; }
const char *qm_action_name(int i){ return i>=0&&i<NACTIONS?ACTIONS[i].name:"?"; }
const char *qm_action_cmd(int i){ return i>=0&&i<NACTIONS?ACTIONS[i].cmd:NULL; }

int qm_send(const char *action, char *reply, int n){
    const char *cmd=NULL;
    if(qm_command_for(action,&cmd)!=0) return -1;
    return ra_command(cmd,reply,n);
}


/* 1 = a game is recorded as running, 0 = not. */
int qm_session(const char *ingame, int *pid_out, int *port_out){
    if(pid_out) *pid_out=0;
    if(port_out) *port_out=0;
    FILE *f=fopen(ingame?ingame:TS_INGAME,"r");
    if(!f) return 0;
    int pid=0; char kind[16]="";
    if(fscanf(f,"%d %15s",&pid,kind)<1) pid=0;
    fclose(f);
    if(pid<=0||kill(pid,0)!=0) return 0;
    if(pid_out) *pid_out=pid;
    if(port_out) *port_out=!strcmp(kind,"port");
    return 1;
}

void qm_state_path(const char *saves, const char *rom, int slot, char *out, int n){
    char stem[320]; path_stem(rom,stem,sizeof(stem));
    const char *d=saves&&*saves?saves:"/mnt/sdcard/Saves";
    if(slot==10) snprintf(out,(size_t)n,"%s/%s.state.auto",d,stem);
    else if(slot==0) snprintf(out,(size_t)n,"%s/%s.state",d,stem);
    else snprintf(out,(size_t)n,"%s/%s.state%d",d,stem,slot);
}

static long mtime_of(const char *p){
    struct stat st; return stat(p,&st)==0?(long)st.st_mtime:0;
}

/* Newest normal slot (not .auto), as a slot number; -1 if none. */
int qm_newest_slot(const char *saves, const char *rom){
    int best=-1; long best_t=0;
    char p[900];
    for(int s=0;s<10;s++){
        qm_state_path(saves,rom,s,p,sizeof(p));
        if(!file_is_regular(p)) continue;
        long t=mtime_of(p);
        if(t>=best_t){ best_t=t; best=s; }
    }
    return best;
}

int qm_newest_state(const char *saves, const char *rom, char *out, int n){
    int s=qm_newest_slot(saves,rom);
    if(s<0){ if(out&&n>0) out[0]=0; return -1; }
    qm_state_path(saves,rom,s,out,n);
    return s;
}

static int copy_file(const char *src, const char *dst){
    FILE *in=fopen(src,"rb"); if(!in) return -1;
    FILE *out=fopen(dst,"wb"); if(!out){ fclose(in); return -1; }
    char buf[65536]; size_t got; int rc=0;
    while((got=fread(buf,1,sizeof(buf),in))>0)
        if(fwrite(buf,1,got,out)!=got){ rc=-1; break; }
    if(ferror(in)) rc=-1;
    if(fclose(out)!=0) rc=-1;
    fclose(in);
    if(rc!=0) remove(dst);
    return rc;
}

static void with_png(const char *src, const char *dst){
    char s[1000],d[1000];
    snprintf(s,sizeof(s),"%s.png",src); snprintf(d,sizeof(d),"%s.png",dst);
    if(file_is_regular(s)) copy_file(s,d); else remove(d);
}

/* Make the newest slot the .state.auto that entry-auto loads. */
int qm_promote_newest(const char *saves, const char *rom, char *msg, int n){
    int slot=qm_newest_slot(saves,rom);
    if(slot<0){ if(msg&&n>0) snprintf(msg,(size_t)n,"%s","没有可用的即时存档"); return -1; }
    char src[900],dst[900];
    qm_state_path(saves,rom,slot,src,sizeof(src));
    qm_state_path(saves,rom,10,dst,sizeof(dst));
    if(copy_file(src,dst)!=0){ if(msg&&n>0) snprintf(msg,(size_t)n,"%s","写入自动存档失败"); return -1; }
    with_png(src,dst);
    if(msg&&n>0) snprintf(msg,(size_t)n,"%s %d","已准备自动存档，槽",slot);
    return slot;
}

/* Copy the auto state (or the newest slot) into slot N. N may be 0..9. */
int qm_save_slot(const char *saves, const char *rom, int slot, char *msg, int n){
    char src[900],dst[900];
    qm_state_path(saves,rom,10,src,sizeof(src));
    if(!file_is_regular(src)){
        if(qm_newest_state(saves,rom,src,sizeof(src))<0){
            if(msg&&n>0) snprintf(msg,(size_t)n,"%s","没有可用的即时存档"); return -1;
        }
    }
    qm_state_path(saves,rom,slot,dst,sizeof(dst));
    if(copy_file(src,dst)!=0){ if(msg&&n>0) snprintf(msg,(size_t)n,"%s","写入存档失败"); return -1; }
    with_png(src,dst);
    if(msg&&n>0) snprintf(msg,(size_t)n,"%s %d","已保存到槽",slot);
    return 0;
}
