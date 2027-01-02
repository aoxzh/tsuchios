/* List RetroArch save states for one game. Names follow the launcher:
 * <stem>.state, <stem>.stateN, <stem>.state.auto. A .png beside a state
 * is a thumbnail, not another slot. */
#include "tsuchi.h"
#include "util.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int stem_ok(const char *stem){
    if(!stem||!stem[0]||strlen(stem)>120) return 0;
    if(strchr(stem,'/')||strchr(stem,'\\')||strstr(stem,"..")) return 0;
    return 1;
}
/* 0 = state file, 1 = thumbnail, -1 = not ours. slot set on success. */
static int classify(const char *stem, const char *name, int *slot){
    size_t n=strlen(stem);
    if(strncmp(name,stem,n)!=0||name[n]!='.') return -1;
    const char *rest=name+n+1;
    if(!strcmp(rest,"state")){ *slot=0; return 0; }
    if(!strcmp(rest,"state.auto")){ *slot=10; return 0; }
    if(!strcmp(rest,"state.png")){ *slot=0; return 1; }
    if(!strcmp(rest,"state.auto.png")){ *slot=10; return 1; }
    if(strncmp(rest,"state",5)!=0) return -1;
    const char *num=rest+5;
    int png=0;
    size_t L=strlen(num);
    if(L>4&&!strcmp(num+L-4,".png")){ png=1; L-=4; }
    if(L<1||L>2) return -1;
    int v=0;
    for(size_t i=0;i<L;i++){
        if(num[i]<'0'||num[i]>'9') return -1;
        v=v*10+(num[i]-'0');
    }
    if(v<1||v>99||v==10) return -1;
    *slot=v;
    return png;
}
static int by_slot(const void *a, const void *b){
    const SaveSlot *x=a,*y=b;
    int xa=x->slot==10?-1:x->slot;
    int ya=y->slot==10?-1:y->slot;
    return xa-ya;
}
int saves_for_stem(const char *dir, const char *stem, SaveSlot *out, int max){
    if(!dir||!out||max<=0||!stem_ok(stem)) return -1;
    DIR *d=opendir(dir);
    if(!d) return 0;
    /* Only keep entries belonging to this ROM so a Saves folder with hundreds
     * of other games never truncates this game's slots. */
    char names[64][160];
    int nn=0;
    struct dirent *e;
    while((e=readdir(d))){
        size_t L=strlen(e->d_name);
        if(L==0||L>=sizeof(names[0])) continue;
        int slot=0;
        if(classify(stem,e->d_name,&slot)<0) continue;
        if(nn<64){
            memcpy(names[nn],e->d_name,L+1);
            nn++;
        }
    }
    closedir(d);
    SaveSlot tmp[24];
    int n=0;
    for(int pass=0;pass<2;pass++){
        for(int i=0;i<nn;i++){
            int slot=0, kind=classify(stem,names[i],&slot);
            if(kind<0) continue;
            if(pass==0&&kind!=0) continue;
            if(pass==1&&kind!=1) continue;
            int at=-1;
            for(int k=0;k<n;k++) if(tmp[k].slot==slot){ at=k; break; }
            if(kind==1){
                if(at>=0) tmp[at].png=1;
                continue;
            }
            char full[700];
            size_t dl=strlen(dir), nl=strlen(names[i]);
            if(dl+1+nl>=sizeof(full)) continue;
            memcpy(full,dir,dl);
            full[dl]='/';
            memcpy(full+dl+1,names[i],nl+1);
            struct stat st;
            long long bytes=0;
            if(stat(full,&st)==0&&S_ISREG(st.st_mode)) bytes=(long long)st.st_size;
            if(at>=0||n>=24) continue;
            tmp[n].slot=slot;
            tmp[n].bytes=bytes;
            tmp[n].png=0;
            n++;
        }
    }
    if(n>1) qsort(tmp,(size_t)n,sizeof(tmp[0]),by_slot);
    if(n>max) n=max;
    for(int i=0;i<n;i++) out[i]=tmp[i];
    return n;
}
int saves_for_rom(const char *dir, const char *rom, SaveSlot *out, int max){
    char stem[160];
    if(!rom) return -1;
    path_stem(rom,stem,sizeof(stem));
    return saves_for_stem(dir,stem,out,max);
}
const char *saves_dir(void){
    const char *e=getenv("TSUCHI_SAVES");
    if(e&&e[0]) return e;
    static const char *cand[]={"/mnt/sdcard/Saves","/mnt/system/Saves","/data/retroarch/states","/mnt/sdcard/retroarch/states",NULL};
    for(int i=0;cand[i];i++){
        struct stat st;
        if(stat(cand[i],&st)==0&&S_ISDIR(st.st_mode)) return cand[i];
    }
    return "/mnt/sdcard/Saves";
}
