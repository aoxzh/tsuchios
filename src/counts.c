/* How many ROM files sit in each system folder, two levels deep.
 * One line per system name. The same name on two cards is added together.
 * A root containing ".." is rejected. This does not start a game. */
#include "tsuchi.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

typedef struct { char name[64]; int count; } Row;

static int keep_rom(const char *name, void *ctx){
    (void)ctx;
    return rom_name_ok(name);
}
static void take(const char *path, void *ctx){
    (void)path; (void)ctx;
}
static int skip_top(const char *name){
    return !strcasecmp(name,"APPS")||!strcasecmp(name,"System Volume Information");
}
static int by_name(const void *a, const void *b){
    const Row *x=a, *y=b;
    return strcmp(x->name,y->name);
}
static int put_line(char *dst, int cap, const char *name, int count){
    char num[16];
    int k=snprintf(num,sizeof(num),"%d",count);
    if(k<=0||k>=(int)sizeof(num)) return -1;
    size_t nl=strlen(name);
    if((int)(nl+1+(size_t)k)>=cap) return -1;
    memcpy(dst,name,nl);
    dst[nl]='\t';
    memcpy(dst+nl+1,num,(size_t)k+1);
    return 0;
}
static int find_row(Row *rows, int n, const char *name){
    for(int i=0;i<n;i++) if(!strcmp(rows[i].name,name)) return i;
    return -1;
}
int rom_counts(const char **roots, int nroots, char lines[][96], int max, int *trunc){
    if(!roots||!lines||max<1) return -1;
    for(int r=0;r<nroots;r++) if(roots[r]&&strstr(roots[r],"..")) return -1;
    if(trunc) *trunc=0;
    Row rows[48];
    int n=0, cut=0;
    for(int r=0;r<nroots;r++){
        const char *root=roots[r];
        if(!root||!root[0]) continue;
        DIR *d=opendir(root);
        if(!d) continue;
        struct dirent *e;
        while((e=readdir(d))){
            if(e->d_name[0]=='.'||skip_top(e->d_name)) continue;
            if(strstr(e->d_name,"..")||strchr(e->d_name,'\t')) continue;
            size_t rl=strlen(root), nl=strlen(e->d_name);
            if(nl==0||nl>=sizeof(rows[0].name)||rl+1+nl>=700){ cut=1; continue; }
            char dir[700];
            memcpy(dir,root,rl);
            dir[rl]='/';
            memcpy(dir+rl+1,e->d_name,nl+1);
            struct stat st;
            if(stat(dir,&st)||!S_ISDIR(st.st_mode)) continue;
            int c=dir_walk(dir,2,keep_rom,take,NULL);
            if(c<=0) continue;
            int at=find_row(rows,n,e->d_name);
            if(at<0){
                if(n>=48){ cut=1; continue; }
                memcpy(rows[n].name,e->d_name,nl+1);
                rows[n].count=c;
                n++;
            } else rows[at].count+=c;
        }
        closedir(d);
    }
    if(n>1) qsort(rows,(size_t)n,sizeof(Row),by_name);
    int outn=n<max?n:max;
    if(n>max) cut=1;
    for(int i=0;i<outn;i++){
        if(put_line(lines[i],96,rows[i].name,rows[i].count)!=0) cut=1;
    }
    if(trunc) *trunc=cut;
    return outn;
}
