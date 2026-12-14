/* Wipe launcher settings in one directory. Saves, favourites, collections,
 * the hidden list, history, and play time stay. Symlinks are unlinked and
 * never followed. A path containing ".." is rejected. */
#include "tsuchi.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int safe_path(const char *p){
    return p && p[0] && !strstr(p,"..");
}
static int game_opt(const char *name){
    size_t n;
    if(!name||strchr(name,'/')) return 0;
    n=strlen(name);
    return n>9 && !strncmp(name,"game-",5) && !strcmp(name+n-4,".txt");
}
static int join(const char *dir, const char *name, char *out, int cap){
    int k;
    if(!safe_path(dir)||!name||!*name||strchr(name,'/')||strstr(name,"..")) return -1;
    k=snprintf(out,(size_t)cap,"%s/%s",dir,name);
    return (k>0&&k<cap)?0:-1;
}
static int rm_at(const char *path, int depth);
static int rm_dir(const char *path, int depth){
    DIR *d;
    struct dirent *e;
    int rc=0;
    if(depth>6||!safe_path(path)) return -1;
    d=opendir(path);
    if(!d) return -1;
    while((e=readdir(d))){
        char child[700];
        if(!strcmp(e->d_name,".")||!strcmp(e->d_name,"..")) continue;
        if(join(path,e->d_name,child,(int)sizeof(child))){ rc=-1; continue; }
        if(rm_at(child,depth+1)) rc=-1;
    }
    closedir(d);
    if(rmdir(path)!=0) rc=-1;
    return rc;
}
static int rm_at(const char *path, int depth){
    struct stat st;
    if(!safe_path(path)||lstat(path,&st)!=0) return 0;
    if(S_ISLNK(st.st_mode)||S_ISREG(st.st_mode)) return unlink(path)==0?0:-1;
    if(S_ISDIR(st.st_mode)) return rm_dir(path,depth);
    return unlink(path)==0?0:-1;
}
int settings_wipe(const char *dir){
    static const char *fixed[]={
        "settings.bin","system.conf","retroarch-override.cfg","ssh.off",
        "scraper.conf","save-peer.txt","save-pc.txt",NULL};
    DIR *d;
    struct dirent *e;
    char path[700];
    int i;
    if(!safe_path(dir)||dir[0]!='/') return -1;
    for(i=0;fixed[i];i++){
        if(join(dir,fixed[i],path,(int)sizeof(path))) continue;
        unlink(path);
    }
    d=opendir(dir);
    if(d){
        while((e=readdir(d))){
            if(!game_opt(e->d_name)) continue;
            if(join(dir,e->d_name,path,(int)sizeof(path))) continue;
            unlink(path);
        }
        closedir(d);
    }
    if(join(dir,"wifi",path,(int)sizeof(path))==0) rm_at(path,0);
    return 0;
}
