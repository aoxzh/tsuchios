/* Host check for the launcher clock format and the hour12 setting. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char buf[16];
    CHECK(clock_format(0,0,0,buf,sizeof(buf))==0);
    CHECK(strcmp(buf,"00:00")==0);
    CHECK(clock_format(13,5,0,buf,sizeof(buf))==0);
    CHECK(strcmp(buf,"13:05")==0);
    CHECK(clock_format(0,0,1,buf,sizeof(buf))==0);
    CHECK(strcmp(buf,"12:00 AM")==0);
    CHECK(clock_format(12,0,1,buf,sizeof(buf))==0);
    CHECK(strcmp(buf,"12:00 PM")==0);
    CHECK(clock_format(13,5,1,buf,sizeof(buf))==0);
    CHECK(strcmp(buf,"1:05 PM")==0);
    CHECK(clock_format(23,59,1,buf,sizeof(buf))==0);
    CHECK(strcmp(buf,"11:59 PM")==0);
    CHECK(clock_format(24,0,0,buf,sizeof(buf))!=0);
    CHECK(clock_format(0,0,1,buf,8)!=0);

    sysconf_load(argv[1]);
    CHECK(sysconf_get(SC_HOUR12)==0);
    sysconf_set(SC_HOUR12,1);
    CHECK(sysconf_save(argv[1])==0);
    sysconf_load(argv[1]);
    CHECK(sysconf_get(SC_HOUR12)==1);
    CHECK(sysconf_key("hour12")==SC_HOUR12);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("clock ok\n");
    return 0;
}
