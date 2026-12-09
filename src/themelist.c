/* Read theme files without opening the framebuffer.
 * Order matches the launcher: two built-in themes, then *.txt, then
 * folders that contain theme.txt. README.txt and store.txt are skipped. */
#include "tsuchi.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static void copy_cap(char *dst, int cap, const char *src){
    if(!dst||cap<=0) return;
    dst[0]=0;
    if(!src) return;
    size_t n=strlen(src);
    if((int)n>=cap) n=(size_t)cap-1;
    memcpy(dst,src,n);
    dst[n]=0;
}
static int hex6(const char *v, char *out, int cap){
    if(!out||cap<8) return -1;
    while(*v==' '||*v=='\t') v++;
    if(*v=='#') v++;
    for(int i=0;i<6;i++){
        char c=v[i];
        int ok=(c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F');
        if(!ok) return -1;
    }
    if(v[6]&&v[6]!=' '&&v[6]!='\t') return -1;
    out[0]='#';
    for(int i=0;i<6;i++){
        char c=v[i];
        if(c>='A'&&c<='F') c=(char)(c-'A'+'a');
        out[1+i]=c;
    }
    out[7]=0;
    return 0;
}
static void parse_file(const char *path, const char *fallback, ThemeInfo *row){
    memset(row,0,sizeof(*row));
    copy_cap(row->id, (int)sizeof(row->id), fallback);
    copy_cap(row->name, (int)sizeof(row->name), fallback);
    copy_cap(row->name_en, (int)sizeof(row->name_en), fallback);
    FILE *f=fopen(path,"r");
    if(!f) return;
    char line[180];
    while(fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        if(line[0]=='#') continue;
        char *eq=strchr(line,'=');
        if(!eq) continue;
        *eq=0;
        const char *v=eq+1;
        if(!strcmp(line,"name")&&v[0]) copy_cap(row->name,(int)sizeof(row->name),v);
        else if(!strcmp(line,"name_en")&&v[0]) copy_cap(row->name_en,(int)sizeof(row->name_en),v);
        else if(!strcmp(line,"accent")) hex6(v,row->accent,(int)sizeof(row->accent));
    }
    fclose(f);
    if(!row->name_en[0]) copy_cap(row->name_en,(int)sizeof(row->name_en),row->name);
}
static int cmp_name(const void *a, const void *b){
    return strcmp((const char *)a, (const char *)b);
}
static void add_builtin(ThemeInfo *row, const char *name, const char *en, const char *accent){
    memset(row,0,sizeof(*row));
    copy_cap(row->id,(int)sizeof(row->id),"builtin");
    copy_cap(row->name,(int)sizeof(row->name),name);
    copy_cap(row->name_en,(int)sizeof(row->name_en),en);
    copy_cap(row->accent,(int)sizeof(row->accent),accent);
}
int theme_list(const char *dir, ThemeInfo *out, int max){
    if(!out||max<=0) return -1;
    int n=0;
    if(n<max) add_builtin(&out[n++],"石墨","Graphite","#e2574c");
    if(n<max) add_builtin(&out[n++],"深蓝","Navy","#5aa9ea");
    if(!dir||!dir[0]) return n;
    DIR *d=opendir(dir);
    if(!d) return n;
    char files[48][96];
    char folders[48][96];
    int nf=0, nd=0;
    struct dirent *e;
    while((e=readdir(d))){
        if(e->d_name[0]=='.') continue;
        size_t L=strlen(e->d_name);
        if(L==0||L>=96) continue;
        if(L>4&&!strcmp(e->d_name+L-4,".txt")){
            if(!strcasecmp(e->d_name,"README.txt")||!strcasecmp(e->d_name,"store.txt")) continue;
            if(nf<48){ memcpy(files[nf],e->d_name,L+1); nf++; }
            continue;
        }
        char child[700];
        size_t dl=strlen(dir);
        if(dl+1+L+10>=sizeof(child)) continue;
        memcpy(child,dir,dl);
        child[dl]='/';
        memcpy(child+dl+1,e->d_name,L);
        memcpy(child+dl+1+L,"/theme.txt",11);
        if(access(child,R_OK)==0 && nd<48){ memcpy(folders[nd],e->d_name,L+1); nd++; }
    }
    closedir(d);
    if(nf>1) qsort(files,(size_t)nf,sizeof(files[0]),cmp_name);
    if(nd>1) qsort(folders,(size_t)nd,sizeof(folders[0]),cmp_name);
    for(int i=0;i<nf&&n<max;i++){
        char path[700];
        size_t dl=strlen(dir), fl=strlen(files[i]);
        if(dl+1+fl>=sizeof(path)) continue;
        memcpy(path,dir,dl); path[dl]='/'; memcpy(path+dl+1,files[i],fl+1);
        char stem[96];
        memcpy(stem,files[i],fl+1);
        char *dot=strrchr(stem,'.');
        if(dot&&dot!=stem) *dot=0;
        parse_file(path,stem,&out[n]);
        copy_cap(out[n].id,(int)sizeof(out[n].id),files[i]);
        n++;
    }
    for(int i=0;i<nd&&n<max;i++){
        char path[700];
        size_t dl=strlen(dir), fl=strlen(folders[i]);
        if(dl+1+fl+10>=sizeof(path)) continue;
        memcpy(path,dir,dl); path[dl]='/';
        memcpy(path+dl+1,folders[i],fl);
        memcpy(path+dl+1+fl,"/theme.txt",11);
        parse_file(path,folders[i],&out[n]);
        copy_cap(out[n].id,(int)sizeof(out[n].id),folders[i]);
        n++;
    }
    return n;
}
