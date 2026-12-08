/* <config>/game-sram.txt: "<0|10|30|60|300>\\t<rom path>".
 * Seconds between RetroArch SRAM flushes (autosave_interval).
 * 0 is stored and means do not flush on a timer.
 * play.sh reads it. A missing line leaves RetroArch's own setting.
 * This does not change savestate auto save, auto load, or slot advance,
 * and it does not delete saves. This is not an on-screen overlay. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int rom_ok(const char *rom){
    return rom&&rom[0]&&!strchr(rom,'\t')&&!strchr(rom,'\n')&&!strchr(rom,'\r');
}
static int sram_ok(int v){
    return v==0||v==10||v==30||v==60||v==300;
}
static int parse_sram(const char *s, int *out){
    if(!s||!out) return -1;
    int v=-1;
    if(s[0]=='0'&&!s[1]) v=0;
    else if(s[0]=='1'&&s[1]=='0'&&!s[2]) v=10;
    else if(s[0]=='3'&&s[1]=='0'&&s[2]=='0'&&!s[3]) v=300;
    else if(s[0]=='3'&&s[1]=='0'&&!s[2]) v=30;
    else if(s[0]=='6'&&s[1]=='0'&&!s[2]) v=60;
    else return -1;
    if(!sram_ok(v)) return -1;
    *out=v;
    return 0;
}
int sram_lookup(const char *path, const char *rom){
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
        mode=parse_sram(line,&v)==0?v:-1;
        break;
    }
    fclose(f);
    return mode;
}
int sram_set(const char *path, const char *rom, int mode){
    if(!path||!path[0]||!rom_ok(rom)) return -1;
    if(mode!=-1&&!sram_ok(mode)) return -1;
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
