/* On-device maintenance under the config directory: check it is writable,
 * drop the ROM scan cache, drop the theme-catalog cache, report free space,
 * drop play history and play time (not saves), write a settings backup to
 * the games card, or drop the scan cache and ask the UI to restart.
 * Nothing here deletes ROMs, saves, or settings. */
#include "tsuchi.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>

static const struct { const char *id, *title, *blurb; int restart; } TASKS[] = {
    {"check", "检查配置", "确认配置目录可写，并列出缓存", 0},
    {"clear-scan", "清除扫描缓存", "删除游戏库扫描缓存", 0},
    {"clear-catalog", "清除主题缓存", "删除已下载的主题目录", 0},
    {"space", "剩余空间", "查看剩余空间和缓存大小", 0},
    {"clear-history", "清除游玩记录", "先确认，再删除最近记录和时长", 0},
    {"backup", "备份设置", "写到游戏卡 Backup/，不含日志和存档", 0},
    {"restore", "恢复备份", "写回最近一次备份。先确认。不删游戏", 0},
    {"rescan", "重新扫描", "清除扫描缓存并重启启动器", 1},
};
#define NTASKS ((int)(sizeof(TASKS)/sizeof(TASKS[0])))

int task_count(void){ return NTASKS; }
const char *task_id(int i){ return i>=0&&i<NTASKS?TASKS[i].id:""; }
const char *task_title(int i){ return i>=0&&i<NTASKS?TASKS[i].title:""; }
const char *task_blurb(int i){ return i>=0&&i<NTASKS?TASKS[i].blurb:""; }
int task_wants_restart(const char *id){
    for(int i=0;i<NTASKS;i++) if(id&&!strcmp(id,TASKS[i].id)) return TASKS[i].restart;
    return 0;
}

static void push(char lines[][TASK_LINE], int max, int *n, const char *s){
    if(!lines||!n||*n>=max||*n<0) return;
    snprintf(lines[*n], TASK_LINE, "%s", s?s:"");
    (*n)++;
}
static int under(const char *dir, const char *name, char *out, int cap){
    if(!dir||!dir[0]||!name||!*name||strchr(name,'/')||strstr(name,"..")) return -1;
    int k=snprintf(out,(size_t)cap,"%s/%s",dir,name);
    return (k>0&&k<cap)?0:-1;
}
static int exists(const char *dir, const char *name){
    char path[512];
    if(under(dir,name,path,(int)sizeof(path))) return 0;
    return access(path,F_OK)==0;
}
static int writable(const char *dir){
    struct stat st;
    if(!dir||stat(dir,&st)||!S_ISDIR(st.st_mode)) return 0;
    char path[512];
    if(under(dir,".task-probe",path,(int)sizeof(path))) return 0;
    FILE *f=fopen(path,"w");
    if(!f) return 0;
    fclose(f);
    unlink(path);
    return 1;
}
/* 1 removed, 0 already absent, -1 failed. */
static int drop(const char *dir, const char *name){
    char path[512];
    if(under(dir,name,path,(int)sizeof(path))) return -1;
    if(access(path,F_OK)!=0) return 0;
    return unlink(path)==0?1:-1;
}
static long long file_bytes(const char *dir, const char *name){
    char path[512];
    struct stat st;
    if(under(dir,name,path,(int)sizeof(path))) return -1;
    if(stat(path,&st)||!S_ISREG(st.st_mode)) return -1;
    return (long long)st.st_size;
}
static void push_bytes(char lines[][TASK_LINE], int max, int *n, long long bytes){
    char b[TASK_LINE];
    if(bytes<0){ push(lines,max,n,"无"); return; }
    if(bytes>=1024*1024)
        snprintf(b,sizeof(b),"%lld MB", bytes/(1024*1024));
    else if(bytes>=1024)
        snprintf(b,sizeof(b),"%lld KB", bytes/1024);
    else
        snprintf(b,sizeof(b),"%lld B", bytes);
    push(lines,max,n,b);
}
static int report_space(const char *dir, char lines[][TASK_LINE], int max, int *n){
    struct statvfs v;
    push(lines,max,n,"可用空间");
    if(statvfs(dir,&v)!=0){
        push(lines,max,n,"无法读取剩余空间");
    } else {
        unsigned long long fr=v.f_frsize?v.f_frsize:v.f_bsize;
        unsigned long long mb=((unsigned long long)v.f_bavail*fr)/(1024ull*1024ull);
        char b[TASK_LINE];
        snprintf(b,sizeof(b),"%llu MB", mb);
        push(lines,max,n,b);
    }
    push(lines,max,n,"扫描缓存");
    push_bytes(lines,max,n,file_bytes(dir,"index.cache"));
    push(lines,max,n,"主题缓存");
    push_bytes(lines,max,n,file_bytes(dir,"theme-catalog.json"));
    push(lines,max,n,"游玩记录");
    push_bytes(lines,max,n,file_bytes(dir,"history.txt"));
    return 0;
}
static int drop_history(const char *dir, char lines[][TASK_LINE], int max, int *n){
    push(lines,max,n,"正在清除游玩记录");
    int a=drop(dir,"history.txt");
    int b=drop(dir,"playtime.txt");
    int c=drop(dir,"playing");
    if(a<0||b<0||c<0){ push(lines,max,n,"配置目录不可写"); return -1; }
    push(lines,max,n,(a||b||c)?"已删除游玩记录":"游玩记录本来就没有");
    return 0;
}
static int osctl_path_ok(const char *p){
    if(!p||p[0]!='/') return 0;
    if(strstr(p,"..")) return 0;
    for(const char *s=p;*s;s++){
        unsigned char c=(unsigned char)*s;
        if(!(isalnum(c)||c=='/'||c=='.'||c=='_'||c=='-')) return 0;
    }
    return 1;
}
static const char *osctl_bin(void){
    const char *e=getenv("TSUCHI_OSCTL");
    if(e&&*e) return osctl_path_ok(e)?e:NULL;
    return "/usr/bin/osctl";
}
static void one_line(char *dst, int cap, const char *s){
    int i=0;
    if(!s) s="";
    while(s[i]&&s[i]!='\n'&&s[i]!='\r'&&i<cap-1){ dst[i]=s[i]; i++; }
    dst[i]=0;
}
/* osctl backup owns the file list. This only starts it and shows the path. */
static int run_backup(char lines[][TASK_LINE], int max, int *n){
    const char *bin=osctl_bin();
    if(!bin||access(bin,X_OK)!=0){
        push(lines,max,n,"找不到 osctl");
        return 1;
    }
    char cmd[512];
    int k=snprintf(cmd,sizeof(cmd),"%s backup 2>&1",bin);
    if(k<=0||k>=(int)sizeof(cmd)){ push(lines,max,n,"备份没有启动"); return 1; }
    FILE *fp=popen(cmd,"r");
    if(!fp){ push(lines,max,n,"备份没有启动"); return 1; }
    char buf[1024];
    if(!fgets(buf,sizeof(buf),fp)) buf[0]=0;
    int st=pclose(fp);
    int rc=(st>=0&&WIFEXITED(st))?WEXITSTATUS(st):-1;
    if(rc!=0){
        push(lines,max,n,"备份失败");
        if(buf[0]){
            char err[TASK_LINE];
            one_line(err,TASK_LINE,buf);
            push(lines,max,n,err);
        }
        return 1;
    }
    push(lines,max,n,"已写入");
    const char *key="\"file\":\"";
    char *p=strstr(buf,key);
    if(p){
        p+=(int)strlen(key);
        char path[TASK_LINE];
        int i=0;
        while(p[i]&&p[i]!='"'&&i<TASK_LINE-1){ path[i]=p[i]; i++; }
        path[i]=0;
        if(path[0]) push(lines,max,n,path);
    }
    return 0;
}
static const char *backup_dir(void){
    const char *e=getenv("TSUCHI_BACKUP");
    if(e&&*e) return osctl_path_ok(e)?e:NULL;
    return "/mnt/sdcard/Backup";
}
static int run_restore(char lines[][TASK_LINE], int max, int *n){
    const char *dir=backup_dir();
    const char *bin;
    char path[512], cmd[700], buf[1024];
    int pick, k, st, rc;
    FILE *fp;
    if(!dir){ push(lines,max,n,"路径不安全"); return 1; }
    pick=backup_newest(dir,path,(int)sizeof(path));
    if(pick<0){ push(lines,max,n,"路径不安全"); return 1; }
    if(pick>0){ push(lines,max,n,"没有备份"); return 1; }
    if(!osctl_path_ok(path)){ push(lines,max,n,"路径不安全"); return 1; }
    bin=osctl_bin();
    if(!bin||access(bin,X_OK)!=0){ push(lines,max,n,"找不到 osctl"); return 1; }
    k=snprintf(cmd,sizeof(cmd),"%s restore %s 2>&1",bin,path);
    if(k<=0||k>=(int)sizeof(cmd)){ push(lines,max,n,"恢复没有启动"); return 1; }
    fp=popen(cmd,"r");
    if(!fp){ push(lines,max,n,"恢复没有启动"); return 1; }
    if(!fgets(buf,sizeof(buf),fp)) buf[0]=0;
    st=pclose(fp);
    rc=(st>=0&&WIFEXITED(st))?WEXITSTATUS(st):-1;
    if(rc!=0){
        push(lines,max,n,"恢复失败");
        if(buf[0]){ char err[TASK_LINE]; one_line(err,TASK_LINE,buf); push(lines,max,n,err); }
        return 1;
    }
    push(lines,max,n,"已恢复备份");
    push(lines,max,n,path);
    push(lines,max,n,"重启启动器后生效");
    return 0;
}
static int drop_scan(const char *dir, char lines[][TASK_LINE], int max, int *n){
    push(lines,max,n,"正在清除扫描缓存");
    int a=drop(dir,"index.cache");
    int b=drop(dir,"index.cache.tmp");
    if(a<0||b<0){ push(lines,max,n,"配置目录不可写"); return -1; }
    push(lines,max,n,(a||b)?"已删除扫描缓存":"扫描缓存本来就没有");
    return 0;
}

int task_run(const char *id, const char *config, char lines[][TASK_LINE], int max_lines, int *nlines){
    if(nlines) *nlines=0;
    if(!id||!*id) return 2;
    int which=-1;
    for(int i=0;i<NTASKS;i++) if(!strcmp(id,TASKS[i].id)) which=i;
    if(which<0) return 2;
    int n=0;
    if(!writable(config)){
        push(lines,max_lines,&n,"配置目录不可写");
        if(nlines) *nlines=n;
        return 1;
    }
    int rc=0;
    if(which==0){
        push(lines,max_lines,&n,"配置目录可写");
        push(lines,max_lines,&n,exists(config,"index.cache")?"有扫描缓存":"没有扫描缓存");
        int settings=exists(config,"settings.bin")||exists(config,"system.conf");
        push(lines,max_lines,&n,settings?"有设置文件":"没有设置文件");
        push(lines,max_lines,&n,exists(config,"history.txt")?"有游玩记录":"没有游玩记录");
    } else if(which==1){
        if(drop_scan(config,lines,max_lines,&n)) rc=1;
    } else if(which==2){
        push(lines,max_lines,&n,"正在清除主题目录缓存");
        int d=drop(config,"theme-catalog.json");
        if(d<0){ push(lines,max_lines,&n,"配置目录不可写"); rc=1; }
        else push(lines,max_lines,&n,d?"已删除主题目录缓存":"主题目录缓存本来就没有");
    } else if(which==3){
        if(report_space(config,lines,max_lines,&n)) rc=1;
    } else if(which==4){
        if(drop_history(config,lines,max_lines,&n)) rc=1;
    } else if(which==5){
        if(run_backup(lines,max_lines,&n)) rc=1;
    } else if(which==6){
        if(run_restore(lines,max_lines,&n)) rc=1;
    } else {
        if(drop_scan(config,lines,max_lines,&n)) rc=1;
        else push(lines,max_lines,&n,"将重启启动器");
    }
    if(nlines) *nlines=n;
    return rc;
}
