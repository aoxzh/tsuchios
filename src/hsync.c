/* <config>/game-hsync.txt: "<0|1|2|3>\\t<rom path>".
 * 0 turns RetroArch video_hard_sync off.
 * 1–3 turns it on and sets video_hard_sync_frames.
 * play.sh reads it. A missing line leaves RetroArch's own setting.
 * This does not change video_vsync and is not an on-screen overlay. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int rom_ok(const char *rom){
    return rom&&rom[0]&&!strchr(rom,'\t')&&!strchr(rom,'\n')&&!strchr(rom,'\r');
}
static int frames_ok(int v){
    return v>=0&&v<=3;
}
static int parse_frames(const char *s, int *out){
    if(!s||!out||!s[0]||s[1]) return -1;
    if(s[0]<'0'||s[0]>'3') return -1;
    *out=s[0]-'0';
    return 0;
}
int hsync_lookup(const char *path, const char *rom){
    if(!path||!rom_ok(rom)) return -1;
    FILE *f=fopen(path,"r");
    if(!f) return -1;
    char line[600];
    int mode=-1;
    while(fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        char *t=strchr(line,'\t');
        if(!t||t==line||!t[1]) continue;
        *t=0;
        if(strcmp(t+1,rom)!=0) continue;
        int v=0;
        mode=parse_frames(line,&v)==0?v:-1;
        break;
    }
    fclose(f);
    return mode;
}
int hsync_set(const char *path, const char *rom, int mode){
    if(!path||!path[0]||!rom_ok(rom)) return -1;
    if(mode!=-1&&!frames_ok(mode)) return -1;
    char tmp[540];
    int k=snprintf(tmp,sizeof(tmp),"%s.tmp",path);
    if(k<=0||k>=(int)sizeof(tmp)) return -1;
    FILE *in=fopen(path,"r");
    FILE *out=fopen(tmp,"w");
    if(!out){ if(in) fclose(in); return -1; }
    if(in){
        char line[600];
        while(fgets(line,sizeof(line),in)){
            char keep[600];
            size_t n=strlen(line);
            if(n>=sizeof(keep)) n=sizeof(keep)-1;
            memcpy(keep,line,n);
            keep[n]=0;
            keep[strcspn(keep,"\r\n")]=0;
            char *t=strchr(keep,'\t');
            if(t&&strcmp(t+1,rom)==0) continue;
            fputs(line,out);
        }
        fclose(in);
    }
    if(mode>=0) fprintf(out,"%d\t%s\n",mode,rom);
    if(fclose(out)!=0){ remove(tmp); return -1; }
    if(rename(tmp,path)!=0){ remove(tmp); return -1; }
    return 0;
}
