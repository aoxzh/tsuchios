/* <config>/game-ffwd.txt: "<0|2|3|4|5>\\t<rom path>".
 * 0 is unlimited (fastforward_ratio 0.0). 2–5 is that many times.
 * play.sh passes it as the cap used when the player holds fast-forward.
 * The game does not start already sped up. This is not an on-screen overlay. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int rom_ok(const char *rom){
    return rom&&rom[0]&&!strchr(rom,'\t')&&!strchr(rom,'\n')&&!strchr(rom,'\r');
}
static int ratio_ok(int mode){
    return mode==0||(mode>=2&&mode<=5);
}
int ffwd_lookup(const char *path, const char *rom){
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
        if(line[0]>='0'&&line[0]<='5'&&line[1]==0&&ratio_ok(line[0]-'0'))
            mode=line[0]-'0';
        else mode=-1;
        break;
    }
    fclose(f);
    return mode;
}
int ffwd_set(const char *path, const char *rom, int mode){
    if(!path||!path[0]||!rom_ok(rom)) return -1;
    if(mode!=-1&&!ratio_ok(mode)) return -1;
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
