/* Saved screenshots in one folder, newest first. Only the name and
 * mtime are reported. The image bytes are not read. A directory containing
 * ".." is rejected and never opened. */
#include "tsuchi.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

typedef struct { long long mt; char name[160]; } Item;

static int image_name(const char *name){
    if(!name||!name[0]||name[0]=='.'||strstr(name,"..")||strchr(name,'/')) return 0;
    size_t n=strlen(name);
    static const char *exts[]={".png",".jpg",".jpeg",".bmp",NULL};
    for(int i=0;exts[i];i++){
        size_t e=strlen(exts[i]);
        if(n>e&&!strcasecmp(name+n-e,exts[i])) return 1;
    }
    return 0;
}
static int by_new(const void *a, const void *b){
    const Item *x=a, *y=b;
    if(x->mt!=y->mt) return x->mt>y->mt?-1:1;
    return strcmp(x->name,y->name);
}
static int put_line(char *dst, long long mt, const char *name){
    char num[32];
    int k=snprintf(num,sizeof(num),"%lld",mt);
    if(k<=0||k>=(int)sizeof(num)) return -1;
    size_t nl=strlen(name);
    if((size_t)k+1+nl>=240) return -1;
    memcpy(dst,num,(size_t)k);
    dst[k]='\t';
    memcpy(dst+k+1,name,nl+1);
    return 0;
}
int shot_list(const char *dir, char lines[][240], int max, int *trunc){
    if(!dir||!dir[0]||strstr(dir,"..")||!lines||max<1) return -1;
    if(trunc) *trunc=0;
    Item found[64];
    int n=0, cut=0;
    DIR *d=opendir(dir);
    if(!d) return 0;
    struct dirent *e;
    while((e=readdir(d))){
        if(!image_name(e->d_name)) continue;
        size_t dl=strlen(dir), nl=strlen(e->d_name);
        if(dl+1+nl+1>700){ cut=1; continue; }
        char path[700];
        memcpy(path,dir,dl);
        path[dl]='/';
        memcpy(path+dl+1,e->d_name,nl+1);
        struct stat st;
        if(stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size<=0) continue;
        if(nl>=sizeof(found[0].name)){ cut=1; continue; }
        long long mt=(long long)st.st_mtime;
        if(n<64){
            memcpy(found[n].name,e->d_name,nl+1);
            found[n].mt=mt;
            n++;
        } else {
            cut=1;
            /* Keep the 64 newest entries regardless of readdir order. */
            int old=0;
            for(int k=1;k<64;k++){
                if(found[k].mt<found[old].mt ||
                   (found[k].mt==found[old].mt && strcmp(found[k].name,found[old].name)>0))
                    old=k;
            }
            if(mt>found[old].mt || (mt==found[old].mt && strcmp(e->d_name,found[old].name)<0)){
                memcpy(found[old].name,e->d_name,nl+1);
                found[old].mt=mt;
            }
        }
    }
    closedir(d);
    if(n>1) qsort(found,(size_t)n,sizeof(Item),by_new);
    int outn=n<max?n:max;
    if(n>max) cut=1;
    for(int i=0;i<outn;i++){
        if(put_line(lines[i],found[i].mt,found[i].name)!=0) cut=1;
    }
    if(trunc) *trunc=cut;
    return outn;
}
static int dir_has_shots(const char *dir){
    DIR *d=opendir(dir);
    if(!d) return 0;
    struct dirent *e;
    int hit=0;
    while((e=readdir(d))){
        if(image_name(e->d_name)){ hit=1; break; }
    }
    closedir(d);
    return hit;
}
const char *shots_folder(void){
    const char *e=getenv("TSUCHI_SHOTS");
    if(e&&*e) return strstr(e,"..")?NULL:e;
    static const char *cands[]={
        "/mnt/sdcard/Screenshots",
        "/mnt/sdcard/tsuchi/screenshots",
        "/mnt/sdcard/screenshots",
        NULL
    };
    for(int i=0;cands[i];i++) if(dir_has_shots(cands[i])) return cands[i];
    for(int i=0;cands[i];i++){
        struct stat st;
        if(stat(cands[i],&st)==0&&S_ISDIR(st.st_mode)) return cands[i];
    }
    return "/mnt/sdcard/Screenshots";
}
