/* Find ROM files whose folded titles collide. The fold is the same one
 * the game list uses: case, dropped (tags), and pinyin. One copy of a
 * name is not reported. */
#include "tsuchi.h"
#include "util.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

typedef struct { char key[48]; char path[180]; } DupeItem;
typedef struct { DupeItem *items; int n, cap, trunc; } Acc;

static int keep_rom(const char *name, void *ctx){
    (void)ctx;
    return rom_name_ok(name);
}
static void take(const char *path, void *ctx){
    Acc *a=ctx;
    if(a->n>=a->cap){ a->trunc=1; return; }
    char stem[160], fold[48];
    path_stem(path,stem,sizeof(stem));
    alpha_fold(stem,fold,sizeof(fold));
    if(!fold[0]) return;
    size_t k=strlen(fold);
    if(k>=sizeof(a->items[0].key)) k=sizeof(a->items[0].key)-1;
    memcpy(a->items[a->n].key,fold,k);
    a->items[a->n].key[k]=0;
    size_t p=strlen(path);
    if(p>=sizeof(a->items[0].path)) p=sizeof(a->items[0].path)-1;
    memcpy(a->items[a->n].path,path,p);
    a->items[a->n].path[p]=0;
    a->n++;
}
static int skip_top(const char *name){
    return !strcasecmp(name,"APPS")||!strcasecmp(name,"System Volume Information");
}
static int by_key(const void *a, const void *b){
    const DupeItem *x=a,*y=b;
    int c=strcmp(x->key,y->key);
    if(c) return c;
    return strcmp(x->path,y->path);
}
int dupe_scan(const char **roots, int nroots, char lines[][240], int max, int *truncated){
    if(!roots||!lines||max<=0) return -1;
    if(truncated) *truncated=0;
    Acc a;
    a.cap=512;
    a.n=0;
    a.trunc=0;
    a.items=calloc((size_t)a.cap,sizeof(DupeItem));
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
    if(a.n>1) qsort(a.items,(size_t)a.n,sizeof(DupeItem),by_key);
    int outn=0;
    for(int i=0;i<a.n;){
        int j=i+1;
        while(j<a.n&&!strcmp(a.items[j].key,a.items[i].key)) j++;
        if(j-i>=2){
            for(int k=i;k<j;k++){
                if(outn>=max){ a.trunc=1; break; }
                snprintf(lines[outn],240,"%s\t%s",a.items[k].key,a.items[k].path);
                outn++;
            }
        }
        if(outn>=max&&j<a.n) a.trunc=1;
        i=j;
    }
    if(truncated) *truncated=a.trunc;
    free(a.items);
    return outn;
}
