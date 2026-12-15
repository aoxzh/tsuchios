/* Host-side check for src/tasks.c. No display, device or qemu. */
#include "tsuchi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void touch(const char *path){
    FILE *f=fopen(path,"w");
    if(!f){ perror(path); return; }
    fputs("x\n", f);
    fclose(f);
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    const char *dir=argv[1];
    char lines[8][TASK_LINE];
    int n=0;

    CHECK(task_count()==8);
    CHECK(!strcmp(task_id(0),"check"));
    CHECK(!strcmp(task_id(3),"space"));
    CHECK(!strcmp(task_id(4),"clear-history"));
    CHECK(!strcmp(task_id(5),"backup"));
    CHECK(!strcmp(task_id(6),"restore"));
    CHECK(!strcmp(task_id(7),"rescan"));
    CHECK(task_wants_restart("rescan")==1);
    CHECK(task_wants_restart("restore")==0);
    CHECK(task_wants_restart("backup")==0);
    CHECK(task_wants_restart("clear-history")==0);
    CHECK(task_wants_restart("space")==0);
    CHECK(task_wants_restart("check")==0);
    CHECK(task_run("nope", dir, lines, 8, &n)==2);
    CHECK(task_run(NULL, dir, lines, 8, &n)==2);

    n=0;
    CHECK(task_run("check", dir, lines, 8, &n)==0);
    CHECK(n==4);
    CHECK(!strcmp(lines[0],"配置目录可写"));
    CHECK(!strcmp(lines[1],"没有扫描缓存"));
    CHECK(!strcmp(lines[3],"没有游玩记录"));

    char path[512];
    snprintf(path,sizeof(path),"%s/index.cache", dir);
    touch(path);
    snprintf(path,sizeof(path),"%s/keep.txt", dir);
    touch(path);
    snprintf(path,sizeof(path),"%s/theme-catalog.json", dir);
    touch(path);
    snprintf(path,sizeof(path),"%s/history.txt", dir);
    touch(path);

    n=0;
    CHECK(task_run("check", dir, lines, 8, &n)==0);
    CHECK(!strcmp(lines[1],"有扫描缓存"));
    CHECK(!strcmp(lines[3],"有游玩记录"));

    n=0;
    CHECK(task_run("clear-scan", dir, lines, 8, &n)==0);
    snprintf(path,sizeof(path),"%s/index.cache", dir);
    CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/keep.txt", dir);
    CHECK(access(path,F_OK)==0);
    snprintf(path,sizeof(path),"%s/history.txt", dir);
    CHECK(access(path,F_OK)==0);
    CHECK(!strcmp(lines[n-1],"已删除扫描缓存"));

    n=0;
    CHECK(task_run("clear-scan", dir, lines, 8, &n)==0);
    CHECK(!strcmp(lines[n-1],"扫描缓存本来就没有"));

    n=0;
    CHECK(task_run("clear-catalog", dir, lines, 8, &n)==0);
    snprintf(path,sizeof(path),"%s/theme-catalog.json", dir);
    CHECK(access(path,F_OK)!=0);
    CHECK(!strcmp(lines[n-1],"已删除主题目录缓存"));

    snprintf(path,sizeof(path),"%s/index.cache", dir);
    touch(path);
    snprintf(path,sizeof(path),"%s/index.cache.tmp", dir);
    touch(path);
    n=0;
    CHECK(task_run("rescan", dir, lines, 8, &n)==0);
    snprintf(path,sizeof(path),"%s/index.cache", dir);
    CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/index.cache.tmp", dir);
    CHECK(access(path,F_OK)!=0);
    CHECK(!strcmp(lines[n-1],"将重启启动器"));
    snprintf(path,sizeof(path),"%s/keep.txt", dir);
    CHECK(access(path,F_OK)==0);

    n=0;
    CHECK(task_run("space", dir, lines, 8, &n)==0);
    CHECK(n==8);
    CHECK(!strcmp(lines[0],"可用空间"));
    CHECK(strstr(lines[1],"MB")!=NULL);
    CHECK(!strcmp(lines[2],"扫描缓存"));
    CHECK(!strcmp(lines[3],"无"));
    CHECK(!strcmp(lines[4],"主题缓存"));
    CHECK(!strcmp(lines[6],"游玩记录"));
    snprintf(path,sizeof(path),"%s/index.cache", dir);
    touch(path);
    snprintf(path,sizeof(path),"%s/history.txt", dir);
    touch(path);
    n=0;
    CHECK(task_run("space", dir, lines, 8, &n)==0);
    CHECK(strcmp(lines[3],"无")!=0);
    CHECK(strstr(lines[3],"B")!=NULL);
    CHECK(strcmp(lines[7],"无")!=0);
    snprintf(path,sizeof(path),"%s/keep.txt", dir);
    CHECK(access(path,F_OK)==0);
    snprintf(path,sizeof(path),"%s/history.txt", dir);
    CHECK(access(path,F_OK)==0);

    snprintf(path,sizeof(path),"%s/history.txt", dir);
    touch(path);
    snprintf(path,sizeof(path),"%s/playtime.txt", dir);
    touch(path);
    snprintf(path,sizeof(path),"%s/playing", dir);
    touch(path);
    snprintf(path,sizeof(path),"%s/settings.bin", dir);
    touch(path);
    n=0;
    CHECK(task_run("clear-history", dir, lines, 8, &n)==0);
    CHECK(!strcmp(lines[n-1],"已删除游玩记录"));
    snprintf(path,sizeof(path),"%s/history.txt", dir);
    CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/playtime.txt", dir);
    CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/playing", dir);
    CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/settings.bin", dir);
    CHECK(access(path,F_OK)==0);
    snprintf(path,sizeof(path),"%s/keep.txt", dir);
    CHECK(access(path,F_OK)==0);
    n=0;
    CHECK(task_run("clear-history", dir, lines, 8, &n)==0);
    CHECK(!strcmp(lines[n-1],"游玩记录本来就没有"));

    CHECK(task_run("check", "/no/such/tsuchi-task-dir", lines, 8, &n)==1);

    unsetenv("TSUCHI_OSCTL");
    setenv("TSUCHI_OSCTL","/no/such/osctl",1);
    n=0;
    CHECK(task_run("backup", dir, lines, 8, &n)==1);
    CHECK(!strcmp(lines[0],"找不到 osctl"));
    setenv("TSUCHI_OSCTL","/tmp/osctl;rm",1);
    n=0;
    CHECK(task_run("backup", dir, lines, 8, &n)==1);
    CHECK(!strcmp(lines[0],"找不到 osctl"));

    char script[512];
    snprintf(script,sizeof(script),"%s/fake-osctl", dir);
    FILE *sf=fopen(script,"w");
    CHECK(sf!=NULL);
    fputs("#!/bin/sh\nprintf '%s\\n' '{\"file\":\"/mnt/sdcard/Backup/demo.tar.gz\",\"bytes\":4,\"items\":1}'\n", sf);
    fclose(sf);
    CHECK(chmod(script,0755)==0);
    setenv("TSUCHI_OSCTL",script,1);
    n=0;
    CHECK(task_run("backup", dir, lines, 8, &n)==0);
    CHECK(!strcmp(lines[0],"已写入"));
    CHECK(!strcmp(lines[1],"/mnt/sdcard/Backup/demo.tar.gz"));

    sf=fopen(script,"w");
    CHECK(sf!=NULL);
    fputs("#!/bin/sh\necho 'games card is not writable' >&2\nexit 1\n", sf);
    fclose(sf);
    CHECK(chmod(script,0755)==0);
    n=0;
    CHECK(task_run("backup", dir, lines, 8, &n)==1);
    CHECK(!strcmp(lines[0],"备份失败"));
    CHECK(strstr(lines[1],"not writable")!=NULL);

    sf=fopen(script,"w");
    CHECK(sf!=NULL);
    fprintf(sf, "#!/bin/sh\nprintf '%%s\\n' \"$*\" > '%s/got'\nprintf '%%s\\n' ok\n", dir);
    fclose(sf);
    CHECK(chmod(script,0755)==0);
    {
        char bdir[512], arch[512], gotp[512];
        struct utimbuf ub;
        snprintf(bdir,sizeof(bdir),"%s/backups", dir);
        CHECK(mkdir(bdir,0755)==0);
        snprintf(arch,sizeof(arch),"%s/tsuchi-old.tar.gz", bdir);
        touch(arch);
        ub.actime=ub.modtime=1000; utime(arch,&ub);
        snprintf(arch,sizeof(arch),"%s/tsuchi-new.tar.gz", bdir);
        touch(arch);
        ub.modtime=2000; utime(arch,&ub);
        setenv("TSUCHI_BACKUP", bdir, 1);
        n=0;
        CHECK(task_run("restore", dir, lines, 8, &n)==0);
        CHECK(!strcmp(lines[0],"已恢复备份"));
        CHECK(strstr(lines[1],"tsuchi-new.tar.gz")!=NULL);
        CHECK(!strcmp(lines[2],"重启启动器后生效"));
        snprintf(gotp,sizeof(gotp),"%s/got", dir);
        {
            FILE *gf=fopen(gotp,"r");
            char got[700]={0};
            if(gf){ if(fgets(got,sizeof(got),gf)){} fclose(gf); }
            CHECK(strstr(got,"restore")!=NULL);
            CHECK(strstr(got,"tsuchi-new.tar.gz")!=NULL);
            CHECK(strstr(got,"tsuchi-old.tar.gz")==NULL);
        }
        unsetenv("TSUCHI_BACKUP");
    }
    unsetenv("TSUCHI_OSCTL");

    if(failures){
        fprintf(stderr,"%d checks failed\n", failures);
        return 1;
    }
    printf("tasks ok\n");
    return 0;
}
