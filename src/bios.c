/* BIOS presence for the systems the game-options page already warns about.
 * A report only: it does not download a BIOS and it does not block launch.
 * "any" means one of the names is enough. "all" means every name must exist.
 * A directory containing ".." is rejected and never opened. */
#include "tsuchi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct { const char *id; int all; const char *const *names; } Spec;

static const char *ps[]={"scph5500.bin","scph5501.bin","scph5502.bin","scph1001.bin",NULL};
static const char *pce[]={"syscard3.pce","syscard2.pce","syscard1.pce",NULL};
static const char *scd[]={"bios_CD_U.bin","bios_CD_E.bin","bios_CD_J.bin",NULL};
static const char *sat[]={"sega_101.bin","mpr-17933.bin",NULL};
static const char *three[]={"panafz10.bin","panafz1.bin",NULL};
static const char *pcfx[]={"pcfx.rom",NULL};
static const char *neocd[]={"neocd.bin","neocd.zip",NULL};
static const char *nds[]={"bios7.bin","bios9.bin","firmware.bin",NULL};

static const Spec specs[]={
    {"PS",0,ps},{"PCECD",0,pce},{"SEGACD",0,scd},{"SATURN",0,sat},
    {"3DO",0,three},{"PCFX",0,pcfx},{"NEOCD",0,neocd},{"NDS",1,nds},
};

static int dir_safe(const char *dir){
    return dir && dir[0] && !strstr(dir,"..");
}
static int file_ok(const char *dir, const char *name){
    if(!dir_safe(dir)||!name||!name[0]||strchr(name,'/')||strchr(name,'\\')) return 0;
    size_t dl=strlen(dir), nl=strlen(name);
    if(dl+1+nl+1>512) return 0;
    char p[512];
    memcpy(p,dir,dl);
    p[dl]='/';
    memcpy(p+dl+1,name,nl+1);
    return access(p,R_OK)==0;
}
static const Spec *find_spec(const char *id){
    if(!id) return NULL;
    for(size_t i=0;i<sizeof(specs)/sizeof(specs[0]);i++)
        if(!strcmp(specs[i].id,id)) return &specs[i];
    return NULL;
}
static const char *const BIOS_DEFAULTS[]={
    "/mnt/sdcard/Bios",
    "/mnt/sdcard/bios",
    "/mnt/system/stock/deep/retro/system",
    "/mnt/sdcard/stock/deep/retro/system",
    "/data/retroarch/system",
    NULL
};
static int file_ok_any(const char *dir, const char *name){
    if(dir){
        if(file_ok(dir, name)) return 1;
        int is_def=0;
        for(int i=0;BIOS_DEFAULTS[i];i++) if(!strcmp(dir,BIOS_DEFAULTS[i])){ is_def=1; break; }
        if(!is_def) return 0;
        for(int i=0;BIOS_DEFAULTS[i];i++)
            if(file_ok(BIOS_DEFAULTS[i],name)) return 1;
        return 0;
    }
    const char *e=getenv("TSUCHI_BIOS");
    if(e&&*e) return dir_safe(e)?file_ok(e,name):0;
    for(int i=0;BIOS_DEFAULTS[i];i++)
        if(file_ok(BIOS_DEFAULTS[i],name)) return 1;
    return 0;
}
const char *bios_folder(void){
    const char *e=getenv("TSUCHI_BIOS");
    if(e&&*e) return strstr(e,"..")?NULL:e;
    for(int i=0;BIOS_DEFAULTS[i];i++) if(access(BIOS_DEFAULTS[i],R_OK)==0) return BIOS_DEFAULTS[i];
    return NULL;
}
int bios_status(const char *dir, const char *id){
    const Spec *s=find_spec(id);
    if(!s) return 0;
    if(s->all){
        for(int i=0;s->names[i];i++) if(!file_ok_any(dir,s->names[i])) return 2;
        return 1;
    }
    for(int i=0;s->names[i];i++) if(file_ok_any(dir,s->names[i])) return 1;
    return 2;
}
static int put_row(char *dst, int cap, const char *id, const char *st, const char *file){
    size_t a=strlen(id), b=strlen(st), c=file?strlen(file):0;
    size_t need=a+1+b+(file?1+c:0);
    if((int)need>=cap) return -1;
    memcpy(dst,id,a); dst[a]='\t';
    memcpy(dst+a+1,st,b);
    if(file){ dst[a+1+b]='\t'; memcpy(dst+a+2+b,file,c+1); }
    else dst[a+1+b]=0;
    return 0;
}
int bios_report(const char *dir, char rows[][96], int max, int *trunc){
    if(dir && !dir_safe(dir)) return -1;
    if(!rows||max<1) return -1;
    if(trunc) *trunc=0;
    int n=0, cut=0;
    for(size_t s=0;s<sizeof(specs)/sizeof(specs[0]);s++){
        const Spec *sp=&specs[s];
        if(sp->all){
            int miss=0;
            for(int i=0;sp->names[i];i++){
                if(file_ok_any(dir,sp->names[i])) continue;
                miss=1;
                if(n<max){ if(put_row(rows[n],96,sp->id,"missing",sp->names[i])==0) n++; else cut=1; }
                else cut=1;
            }
            if(!miss){
                if(n<max){ if(put_row(rows[n],96,sp->id,"ok",NULL)==0) n++; else cut=1; }
                else cut=1;
            }
        } else {
            int hit=0;
            for(int i=0;sp->names[i];i++) if(file_ok_any(dir,sp->names[i])) hit=1;
            if(n<max){ if(put_row(rows[n],96,sp->id,hit?"ok":"missing",NULL)==0) n++; else cut=1; }
            else cut=1;
        }
    }
    if(trunc) *trunc=cut;
    return n;
}
