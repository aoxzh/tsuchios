/* <config>/game-vol.txt: "<dB>\\t<rom path>".
 * dB is an integer from -12 to 12. play.sh writes RetroArch audio_volume.
 * 0 is a stored offset, different from a missing line.
 * This does not change the launcher volume and is not an on-screen overlay. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int rom_ok(const char *rom){
    return rom&&rom[0]&&!strchr(rom,'\t')&&!strchr(rom,'\n')&&!strchr(rom,'\r');
}
static int db_ok(int db){
    return db>=-12&&db<=12;
}
static int parse_db(const char *s, int *db){
    if(!s||!*s||!db) return -1;
    int sign=1;
    const char *p=s;
    if(*p=='-'){ sign=-1; p++; }
    if(*p<'1'||*p>'9'){
        if(*p=='0'&&!p[1]&&sign>0){ *db=0; return 0; }
        return -1;
    }
    int v=*p-'0';
    p++;
    if(*p){
        if(*p<'0'||*p>'9'||p[1]) return -1;
        v=v*10+(*p-'0');
    }
    v*=sign;
    if(!db_ok(v)) return -1;
    *db=v;
    return 0;
}
static int rewrite(const char *path, const char *rom, int db, int write_row){
    if(!path||!path[0]||!rom_ok(rom)) return -1;
    if(write_row&&!db_ok(db)) return -1;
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
    if(write_row) fprintf(out,"%d\t%s\n",db,rom);
    if(fclose(out)!=0){ remove(tmp); return -1; }
    if(rename(tmp,path)!=0){ remove(tmp); return -1; }
    return 0;
}
int gvol_lookup(const char *path, const char *rom, int *db){
    if(!path||!rom_ok(rom)||!db) return -1;
    FILE *f=fopen(path,"r");
    if(!f) return -1;
    char line[600];
    int found=-1;
    while(fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        char *t=strchr(line,'\t');
        if(!t||t==line||!t[1]) continue;
        *t=0;
        if(strcmp(t+1,rom)!=0) continue;
        found=parse_db(line,db)==0?0:-1;
        break;
    }
    fclose(f);
    return found;
}
int gvol_set(const char *path, const char *rom, int db){
    return rewrite(path,rom,db,1);
}
int gvol_clear(const char *path, const char *rom){
    return rewrite(path,rom,0,0);
}
