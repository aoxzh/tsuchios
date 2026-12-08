/* ROMs that have a same-stem .ips or .bps in the same directory.
 * The patch file is only checked with access(). It is not read and not applied.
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

typedef struct { char kind[4]; char path[200]; } Item;
typedef struct { Item *items; int n, cap, trunc; } Acc;

static int keep_rom(const char *name, void *ctx){
    (void)ctx;
    return rom_name_ok(name);
}
static int beside(const char *rom, const char *ext){
    const char *base=path_basename(rom);
    if(!base||!base[0]||strstr(rom,"..")||strstr(base,"..")) return 0;
    const char *dot=strrchr(base,'.');
    size_t stem=dot&&dot!=base?(size_t)(dot-base):strlen(base);
    size_t full=strlen(rom), bl=strlen(base), el=strlen(ext);
    if(stem==0||stem>160||full<bl+1||el!=4) return 0;
    size_t dlen=full-bl-1;
    if(dlen+1+stem+el+1>700) return 0;
    char p[700];
    memcpy(p,rom,dlen);
    p[dlen]='/';
    memcpy(p+dlen+1,base,stem);
    memcpy(p+dlen+1+stem,ext,el+1);
    return access(p,R_OK)==0;
}
static void add_one(Acc *a, const char *kind, const char *path){
    size_t n=strlen(path);
    if(n==0||n>=sizeof(a->items[0].path)){ a->trunc=1; return; }
    if(a->n>=a->cap){ a->trunc=1; return; }
    memcpy(a->items[a->n].kind,kind,4);
    memcpy(a->items[a->n].path,path,n+1);
    a->n++;
}
static void take(const char *path, void *ctx){
    Acc *a=ctx;
    if(beside(path,".ips")) add_one(a,"ips",path);
    if(beside(path,".bps")) add_one(a,"bps",path);
}
static int skip_top(const char *name){
    return !strcasecmp(name,"APPS")||!strcasecmp(name,"System Volume Information");
}
static int by_row(const void *a, const void *b){
    const Item *x=a, *y=b;
    int c=strcmp(x->path,y->path);
    if(c) return c;
    return strcmp(x->kind,y->kind);
}
static int put_line(char *dst, const char *kind, const char *path){
    size_t a=strlen(kind), b=strlen(path);
    if(a+1+b>=240) return -1;
    memcpy(dst,kind,a);
    dst[a]='\t';
    memcpy(dst+a+1,path,b+1);
    return 0;
}
int patch_scan(const char **roots, int nroots, char lines[][240], int max, int *truncated){
    if(!roots||!lines||max<=0) return -1;
    for(int r=0;r<nroots;r++) if(roots[r]&&strstr(roots[r],"..")) return -1;
    if(truncated) *truncated=0;
    Acc a;
    a.cap=64;
    a.n=0;
    a.trunc=0;
    a.items=calloc((size_t)a.cap,sizeof(Item));
    if(!a.items) return -1;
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
    if(a.n>1) qsort(a.items,(size_t)a.n,sizeof(Item),by_row);
    int outn=0;
    for(int i=0;i<a.n&&outn<max;i++){
        if(put_line(lines[outn],a.items[i].kind,a.items[i].path)==0) outn++;
        else a.trunc=1;
    }
    if(a.n>max) a.trunc=1;
    if(truncated) *truncated=a.trunc;
    free(a.items);
    return outn;
}
