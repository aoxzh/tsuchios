/* Newest settings archive in a Backup directory. Regular .tar.gz files only.
 * Symlinks are ignored. A path containing ".." is rejected. */
#include "tsuchi.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int safe_dir(const char *dir){
    return dir && dir[0]=='/' && !strstr(dir,"..");
}
static int archive_name(const char *name){
    size_t n;
    if(!name||name[0]=='.'||strchr(name,'/')||strstr(name,"..")) return 0;
    n=strlen(name);
    return n>7 && !strcmp(name+n-7,".tar.gz");
}
int backup_newest(const char *dir, char *out, int cap){
    DIR *d;
    struct dirent *e;
    long long best_mt=-1;
    char best[160];
    if(!safe_dir(dir)||!out||cap<8) return -1;
    out[0]=0;
    best[0]=0;
    d=opendir(dir);
    if(!d) return 1;
    while((e=readdir(d))){
        char path[700];
        struct stat st;
        int k;
        long long mt;
        if(!archive_name(e->d_name)) continue;
        k=snprintf(path,sizeof(path),"%s/%s",dir,e->d_name);
        if(k<=0||k>=(int)sizeof(path)) continue;
        if(lstat(path,&st)!=0||!S_ISREG(st.st_mode)) continue;
        mt=(long long)st.st_mtime;
        if(best[0] && (mt<best_mt || (mt==best_mt && strcmp(e->d_name,best)<=0))) continue;
        if(strlen(e->d_name)>=sizeof(best)) continue;
        memcpy(best,e->d_name,strlen(e->d_name)+1);
        best_mt=mt;
    }
    closedir(d);
    if(!best[0]) return 1;
    if(snprintf(out,(size_t)cap,"%s/%s",dir,best)>=cap){ out[0]=0; return -1; }
    return 0;
}
