/* Host check for src/backups.c. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void touch_at(const char *path, long when){
    FILE *f=fopen(path,"w");
    struct utimbuf ub;
    if(!f){ perror(path); failures++; return; }
    fputs("x\n",f);
    fclose(f);
    ub.actime=when; ub.modtime=when;
    utime(path,&ub);
}

int main(int argc, char **argv){
    char path[512], got[512];
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    CHECK(backup_newest(NULL, got, sizeof(got))==-1);
    CHECK(backup_newest("/tmp/../x", got, sizeof(got))==-1);
    CHECK(backup_newest("/no/such/tsuchi-backup-dir", got, sizeof(got))==1);

    snprintf(path,sizeof(path),"%s/notes.txt", argv[1]);
    touch_at(path, 3000);
    snprintf(path,sizeof(path),"%s/tsuchi-old.tar.gz", argv[1]);
    touch_at(path, 1000);
    snprintf(path,sizeof(path),"%s/tsuchi-new.tar.gz", argv[1]);
    touch_at(path, 2000);
    snprintf(path,sizeof(path),"%s/tsuchi-link.tar.gz", argv[1]);
    CHECK(symlink("tsuchi-new.tar.gz", path)==0);

    CHECK(backup_newest(argv[1], got, sizeof(got))==0);
    CHECK(strstr(got,"tsuchi-new.tar.gz")!=NULL);
    CHECK(strstr(got,"tsuchi-old.tar.gz")==NULL);
    CHECK(strstr(got,"notes.txt")==NULL);

    if(failures){ fprintf(stderr,"%d checks failed\n", failures); return 1; }
    printf("backups ok\n");
    return 0;
}
