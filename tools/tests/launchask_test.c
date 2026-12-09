/* Host check for the confirm-before-launch switch. No display. */
#include "tsuchi.h"

#include <stdio.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    CHECK(launch_needs_confirm(1)==1);
    CHECK(launch_needs_confirm(0)==0);
    CHECK(launch_needs_confirm(2)==0);
    CHECK(launch_needs_confirm(-1)==0);

    sysconf_load(argv[1]);
    CHECK(sysconf_get(SC_CONFIRM_LAUNCH)==0);
    CHECK(launch_needs_confirm(sysconf_get(SC_CONFIRM_LAUNCH))==0);
    sysconf_set(SC_CONFIRM_LAUNCH,1);
    CHECK(sysconf_save(argv[1])==0);
    sysconf_load(argv[1]);
    CHECK(sysconf_get(SC_CONFIRM_LAUNCH)==1);
    CHECK(launch_needs_confirm(sysconf_get(SC_CONFIRM_LAUNCH))==1);
    CHECK(sysconf_key("confirm_launch")==SC_CONFIRM_LAUNCH);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("launchask ok\n");
    return 0;
}
