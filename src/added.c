/* ROMs ordered by file mtime, newest first. This is when the file
 * was written, not when it was played. A root containing ".." is rejected. */
#include "tsuchi.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

typedef struct { long long mt; char path[200]; } Item;
typedef struct { Item *items; int n, cap, trunc; } Acc;

static int keep_rom(const char *name, void *ctx){
    (void)ctx;
    return rom_name_ok(name);
}
static void take(const char *path, void *ctx){
    Acc *a=ctx;
    size_t n=strlen(path);
    if(n==0||n>=sizeof(a->items[0].path)){ a->trunc=1; return; }
    if(a->n>=a->cap){ a->trunc=1; return; }
    struct stat st;
    if(stat(path,&st)||!S_ISREG(st.st_mode)) return;
    memcpy(a->items[a->n].path,path,n+1);
    a->items[a->n].mt=(long long)st.st_mtime;
    a->n++;
}
static int skip_top(const char *name){
    return !strcasecmp(name,"APPS")||!strcasecmp(name,"System Volume Information");
}
static int by_new(const void *a, const void *b){
    const Item *x=a, *y=b;
    if(x->mt!=y->mt) return x->mt>y->mt?-1:1;
    return strcmp(x->path,y->path);
}
static int put_line(char *dst, long long mt, const char *path){
    char num[32];
    int k=snprintf(num,sizeof(num),"%lld",mt);
    if(k<=0||k>=(int)sizeof(num)) return -1;
    size_t pl=strlen(path);
    if((size_t)k+1+pl>=240) return -1;
    memcpy(dst,num,(size_t)k);
    dst[k]='\t';
    memcpy(dst+k+1,path,pl+1);
    return 0;
}
int added_scan(const char **roots, int nroots, char lines[][240], int max, int *truncated){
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
    if(a.n>1) qsort(a.items,(size_t)a.n,sizeof(Item),by_new);
    int outn=0;
    for(int i=0;i<a.n&&outn<max;i++){
        if(put_line(lines[outn],a.items[i].mt,a.items[i].path)==0) outn++;
        else a.trunc=1;
    }
    if(a.n>max) a.trunc=1;
    if(truncated) *truncated=a.trunc;
    free(a.items);
    return outn;
}
