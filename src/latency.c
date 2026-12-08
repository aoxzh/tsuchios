/* <config>/game-latency.txt: "<32|64|96|128>\\t<rom path>".
 * RetroArch audio_latency in milliseconds.
 * play.sh reads it. A missing line leaves RetroArch's own setting.
 * This does not change volume or mute and is not an on-screen overlay. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int rom_ok(const char *rom){
    return rom&&rom[0]&&!strchr(rom,'\t')&&!strchr(rom,'\n')&&!strchr(rom,'\r');
}
static int ms_ok(int v){
    return v==32||v==64||v==96||v==128;
}
static int parse_ms(const char *s, int *out){
    if(!s||!out) return -1;
    int v=-1;
    if(s[0]=='3'&&s[1]=='2'&&!s[2]) v=32;
    else if(s[0]=='6'&&s[1]=='4'&&!s[2]) v=64;
    else if(s[0]=='9'&&s[1]=='6'&&!s[2]) v=96;
    else if(s[0]=='1'&&s[1]=='2'&&s[2]=='8'&&!s[3]) v=128;
    else return -1;
    if(!ms_ok(v)) return -1;
    *out=v;
    return 0;
}
int latency_lookup(const char *path, const char *rom){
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
        mode=parse_ms(line,&v)==0?v:-1;
        break;
    }
    fclose(f);
    return mode;
}
int latency_set(const char *path, const char *rom, int mode){
    if(!path||!path[0]||!rom_ok(rom)) return -1;
    if(mode!=-1&&!ms_ok(mode)) return -1;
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
