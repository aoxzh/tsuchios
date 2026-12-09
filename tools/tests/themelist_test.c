/* Host check for src/themelist.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void write_file(const char *path, const char *body){
    FILE *f=fopen(path,"w");
    if(!f){ perror(path); return; }
    fputs(body,f);
    fclose(f);
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char dir[512], path[700];
    snprintf(dir,sizeof(dir),"%s/themes",argv[1]);
    mkdir(dir,0755);
    snprintf(path,sizeof(path),"%s/README.txt",dir);
    write_file(path,"name=Ignore\n");
    snprintf(path,sizeof(path),"%s/store.txt",dir);
    write_file(path,"name=Store\n");
    snprintf(path,sizeof(path),"%s/10-matcha.txt",dir);
    write_file(path,"name=抹茶\nname_en=Matcha\naccent=#8FBF6A\n");
    snprintf(path,sizeof(path),"%s/sakura",dir);
    mkdir(path,0755);
    snprintf(path,sizeof(path),"%s/sakura/theme.txt",dir);
    write_file(path,"name=樱\nname_en=Sakura\naccent=#f08fb0\n");
    snprintf(path,sizeof(path),"%s/bad.txt",dir);
    write_file(path,"name=Broken\naccent=zz\n");

    ThemeInfo rows[8];
    int n=theme_list(dir,rows,8);
    CHECK(n==5);
    CHECK(strcmp(rows[0].name_en,"Graphite")==0);
    CHECK(strcmp(rows[0].accent,"#e2574c")==0);
    CHECK(strcmp(rows[1].name,"深蓝")==0);
    CHECK(strcmp(rows[1].accent,"#5aa9ea")==0);
    CHECK(strcmp(rows[2].id,"10-matcha.txt")==0);
    CHECK(strcmp(rows[2].name,"抹茶")==0);
    CHECK(strcmp(rows[2].accent,"#8fbf6a")==0);
    CHECK(strcmp(rows[3].id,"bad.txt")==0);
    CHECK(rows[3].accent[0]==0);
    CHECK(strcmp(rows[4].id,"sakura")==0);
    CHECK(strcmp(rows[4].name_en,"Sakura")==0);
    CHECK(theme_list("/no/such/themes",rows,8)==2);
    CHECK(theme_list(dir,rows,1)==1);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("themelist ok\n");
    return 0;
}
