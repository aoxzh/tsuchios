/* Host check for src/activity.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char path[512];
    snprintf(path,sizeof(path),"%s/playtime.txt",argv[1]);
    FILE *f=fopen(path,"w");
    if(!f){ perror(path); return 2; }
    fputs("30\t2\t/rom/b.gba\n",f);
    fputs("nope\n",f);
    fputs("100\t1\t/rom/a.gba\n",f);
    fputs("100\t4\t/rom/c.gba\n",f);
    fputs("# comment\n",f);
    fputs("5\t1\t/rom/d.gba\n",f);
    fclose(f);

    ActivityRow rows[8];
    CHECK(activity_top(path,rows,3)==3);
    CHECK(rows[0].secs==100&&rows[0].launches==4);
    CHECK(strcmp(rows[0].rom,"/rom/c.gba")==0);
    CHECK(rows[1].secs==100&&strcmp(rows[1].rom,"/rom/a.gba")==0);
    CHECK(rows[2].secs==30&&strcmp(rows[2].rom,"/rom/b.gba")==0);

    CHECK(activity_top(path,rows,8)==4);
    CHECK(strcmp(rows[3].rom,"/rom/d.gba")==0);
    CHECK(activity_top("/no/such/playtime.txt",rows,4)==0);
    CHECK(activity_top(NULL,rows,4)<0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("activity ok\n");
    return 0;
}
