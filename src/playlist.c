/* Report files named by a .m3u, .cue, or .gdi that are not in the same
 * folder. References are basenames, same as the library scan. A name that
 * contains ".." is ignored. Nothing here deletes a file. */
#include "tsuchi.h"
#include "util.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static int ends_with(const char *name, const char *ext){
    size_t n=strlen(name), e=strlen(ext);
    if(n<=e) return 0;
    return strcasecmp(name+n-e, ext)==0;
}
static int playlist_kind(const char *path){
    if(ends_with(path,".cue")) return 1;
    if(ends_with(path,".gdi")) return 2;
    if(ends_with(path,".m3u")) return 3;
    return 0;
}
static int base_ok(const char *name){
    if(!name||!name[0]) return 0;
    if(strchr(name,'/')||strchr(name,'\\')||strstr(name,"..")) return 0;
    return 1;
}
static void take_base(const char *raw, char *out, int cap){
    out[0]=0;
    if(!raw||cap<=1) return;
    if(strstr(raw,"..")||raw[0]=='/'||raw[0]=='\\') return;
    char tmp[240];
    size_t n=strlen(raw);
    if(n>=sizeof(tmp)) n=sizeof(tmp)-1;
    memcpy(tmp,raw,n);
    tmp[n]=0;
    for(char *c=tmp;*c;c++) if(*c=='\\') *c='/';
    const char *b=path_basename(tmp);
    if(!base_ok(b)) return;
    size_t L=strlen(b);
    if((int)L>=cap) L=(size_t)cap-1;
    memcpy(out,b,L);
    out[L]=0;
}
static void cue_name(const char *v, char *out, int cap){
    out[0]=0;
    if(strncasecmp(v,"FILE",4)) return;
    const char *q1=strchr(v,'"');
    if(q1){
        const char *q2=strchr(q1+1,'"');
        if(!q2) return;
        char raw[240];
        size_t n=(size_t)(q2-q1-1);
        if(n>=sizeof(raw)) n=sizeof(raw)-1;
        memcpy(raw,q1+1,n);
        raw[n]=0;
        take_base(raw,out,cap);
        return;
    }
    const char *t=v+4;
    while(*t==' '||*t=='\t') t++;
    const char *sp=strchr(t,' ');
    char raw[240];
    size_t n=sp?(size_t)(sp-t):strlen(t);
    if(n>=sizeof(raw)) n=sizeof(raw)-1;
    memcpy(raw,t,n);
    raw[n]=0;
    take_base(raw,out,cap);
}
static void gdi_name(const char *v, char *out, int cap){
    out[0]=0;
    const char *q1=strchr(v,'"');
    if(q1){
        const char *q2=strchr(q1+1,'"');
        if(!q2) return;
        char raw[240];
        size_t n=(size_t)(q2-q1-1);
        if(n>=sizeof(raw)) n=sizeof(raw)-1;
        memcpy(raw,q1+1,n);
        raw[n]=0;
        take_base(raw,out,cap);
        return;
    }
    char a[5][80];
    int n=sscanf(v,"%79s %79s %79s %79s %79s",a[0],a[1],a[2],a[3],a[4]);
    if(n<5) return;
    take_base(a[4],out,cap);
}
int playlist_missing(const char *path, char missing[][80], int max){
    if(!path||!missing||max<=0) return -1;
    int kind=playlist_kind(path);
    if(!kind) return -1;
    FILE *f=fopen(path,"r");
    if(!f) return -1;
    char dir[512];
    path_dirname(path,dir,sizeof(dir));
    int n=0;
    char line[512];
    int lineno=0;
    while(n<max&&fgets(line,sizeof(line),f)&&lineno++<4000){
        line[strcspn(line,"\r\n")]=0;
        char *v=line;
        while(*v==' '||*v=='\t') v++;
        if(!*v||*v=='#') continue;
        char name[80];
        if(kind==1) cue_name(v,name,sizeof(name));
        else if(kind==2) gdi_name(v,name,sizeof(name));
        else take_base(v,name,sizeof(name));
        if(!name[0]) continue;
        char full[700];
        size_t dl=strlen(dir), nl=strlen(name);
        if(dl+1+nl>=sizeof(full)) continue;
        memcpy(full,dir,dl);
        full[dl]='/';
        memcpy(full+dl+1,name,nl+1);
        struct stat st;
        if(stat(full,&st)==0&&S_ISREG(st.st_mode)&&st.st_size>0) continue;
        int dup=0;
        for(int i=0;i<n;i++) if(!strcmp(missing[i],name)){ dup=1; break; }
        if(dup) continue;
        memcpy(missing[n],name,nl+1);
        n++;
    }
    fclose(f);
    return n;
}
int playlist_tracks(const char *path, char lines[][96], int max, int *trunc){
    if(!path||strstr(path,"..")||!lines||max<1) return -1;
    int kind=playlist_kind(path);
    if(!kind) return -1;
    FILE *f=fopen(path,"r");
    if(!f) return -1;
    char dir[512];
    path_dirname(path,dir,sizeof(dir));
    if(trunc) *trunc=0;
    int n=0, cut=0;
    char line[512];
    int lineno=0;
    while(fgets(line,sizeof(line),f)&&lineno++<4000){
        line[strcspn(line,"\r\n")]=0;
        char *v=line;
        while(*v==' '||*v=='\t') v++;
        if(!*v||*v=='#') continue;
        char name[80];
        if(kind==1) cue_name(v,name,sizeof(name));
        else if(kind==2) gdi_name(v,name,sizeof(name));
        else take_base(v,name,sizeof(name));
        if(!name[0]) continue;
        int dup=0;
        for(int i=0;i<n;i++){
            char *tab=strchr(lines[i],'\t');
            if(tab&&!strcmp(tab+1,name)){ dup=1; break; }
        }
        if(dup) continue;
        if(n>=max){ cut=1; continue; }
        char full[700];
        size_t dl=strlen(dir), nl=strlen(name);
        int present=0;
        if(dl+1+nl<sizeof(full)){
            memcpy(full,dir,dl);
            full[dl]='/';
            memcpy(full+dl+1,name,nl+1);
            struct stat st;
            if(stat(full,&st)==0&&S_ISREG(st.st_mode)&&st.st_size>0) present=1;
        }
        if(1+(int)nl+1>=96){ cut=1; continue; }
        lines[n][0]=present?'1':'0';
        lines[n][1]='\t';
        memcpy(lines[n]+2,name,nl+1);
        n++;
    }
    fclose(f);
    if(trunc) *trunc=cut;
    return n;
}

typedef struct { char lines[40][240]; int n; int trunc; } MissAcc;
static int keep_list(const char *name, void *ctx){
    (void)ctx;
    return ends_with(name,".m3u")||ends_with(name,".cue")||ends_with(name,".gdi");
}
static void take_list(const char *path, void *ctx){
    MissAcc *a=ctx;
    char miss[8][80];
    int n=playlist_missing(path,miss,8);
    if(n<0) return;
    for(int i=0;i<n;i++){
        if(a->n>=40){ a->trunc=1; return; }
        size_t pl=strlen(path), ml=strlen(miss[i]);
        if(pl+1+ml>=240){ a->trunc=1; continue; }
        memcpy(a->lines[a->n],path,pl);
        a->lines[a->n][pl]='\t';
        memcpy(a->lines[a->n]+pl+1,miss[i],ml+1);
        a->n++;
    }
}
static int skip_top(const char *name){
    return !strcasecmp(name,"APPS")||!strcasecmp(name,"System Volume Information");
}
int playlist_scan(const char **roots, int nroots, char lines[][240], int max, int *truncated){
    if(!roots||!lines||max<=0) return -1;
    if(truncated) *truncated=0;
    MissAcc a;
    memset(&a,0,sizeof(a));
    for(int r=0;r<nroots;r++){
        const char *root=roots[r];
        if(!root||!root[0]) continue;
        DIR *d=opendir(root);
        if(!d) continue;
        struct dirent *e;
        while((e=readdir(d))){
            if(e->d_name[0]=='.'||skip_top(e->d_name)) continue;
            size_t rl=strlen(root), nl=strlen(e->d_name);
            if(rl+1+nl>=700) continue;
            char dir[700];
            memcpy(dir,root,rl);
            dir[rl]='/';
            memcpy(dir+rl+1,e->d_name,nl+1);
            struct stat st;
            if(stat(dir,&st)||!S_ISDIR(st.st_mode)) continue;
            dir_walk(dir,2,keep_list,take_list,&a);
        }
        closedir(d);
    }
    int n=a.n<max?a.n:max;
    if(a.n>max) a.trunc=1;
    for(int i=0;i<n;i++) memcpy(lines[i],a.lines[i],240);
    if(truncated) *truncated=a.trunc;
    return n;
}
