/* ROMs that have a same-stem .cht in the same directory.
 * The cheat file is only checked with access(). It is not read and not enabled.
 * A root or name containing ".." is rejected and never opened. */
#include "tsuchi.h"
#include "util.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct { char (*rows)[240]; int n, cap, trunc; } Acc;

static int keep_rom(const char *name, void *ctx){
    (void)ctx;
    return rom_name_ok(name);
}
static int has_cht(const char *rom){
    const char *base=path_basename(rom);
    if(!base||!base[0]||strstr(rom,"..")||strstr(base,"..")) return 0;
    const char *dot=strrchr(base,'.');
    size_t stem=dot&&dot!=base?(size_t)(dot-base):strlen(base);
    size_t full=strlen(rom), bl=strlen(base);
    if(stem==0||stem>160||full<bl+1) return 0;
    size_t dlen=full-bl-1;
    if(dlen+1+stem+4+1>700) return 0;
    char p[700];
    memcpy(p,rom,dlen);
    p[dlen]='/';
    memcpy(p+dlen+1,base,stem);
    memcpy(p+dlen+1+stem,".cht",5);
    return access(p,R_OK)==0;
}
static void take(const char *path, void *ctx){
    Acc *a=ctx;
    if(!has_cht(path)) return;
    size_t n=strlen(path);
    if(n==0||n>=240){ a->trunc=1; return; }
    if(a->n>=a->cap){ a->trunc=1; return; }
    memcpy(a->rows[a->n],path,n+1);
    a->n++;
}
static int skip_top(const char *name){
    return !strcasecmp(name,"APPS")||!strcasecmp(name,"System Volume Information");
}
static int by_path(const void *a, const void *b){
    return strcmp((const char *)a, (const char *)b);
}
int cheat_scan(const char **roots, int nroots, char lines[][240], int max, int *truncated){
    if(!roots||!lines||max<=0) return -1;
    for(int r=0;r<nroots;r++) if(roots[r]&&strstr(roots[r],"..")) return -1;
    if(truncated) *truncated=0;
    char found[64][240];
    Acc a;
    a.rows=found;
    a.n=0;
    a.cap=64;
    a.trunc=0;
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
            dir_walk(dir,2,keep_rom,take,&a);
        }
        closedir(d);
    }
    if(a.n>1) qsort(found,(size_t)a.n,240,by_path);
    int outn=a.n<max?a.n:max;
    if(a.n>max) a.trunc=1;
    for(int i=0;i<outn;i++) memcpy(lines[i],found[i],240);
    if(truncated) *truncated=a.trunc;
    return outn;
}
