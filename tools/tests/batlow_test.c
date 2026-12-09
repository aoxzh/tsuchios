/* Host check for the launcher low-battery tint. No display or device. */
#include "tsuchi.h"

#include <stdio.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    CHECK(battery_low_at(15,15)==1);
    CHECK(battery_low_at(16,15)==0);
    CHECK(battery_low_at(0,15)==1);
    CHECK(battery_low_at(-1,15)==0);
    CHECK(battery_low_at(10,0)==0);
    CHECK(battery_low_at(50,80)==1);
    CHECK(battery_low_at(51,80)==0);
    CHECK(battery_low_at(100,50)==0);

    sysconf_load(argv[1]);
    CHECK(sysconf_get(SC_LOW_BAT)==15);
    sysconf_set(SC_LOW_BAT,10);
    CHECK(sysconf_save(argv[1])==0);
    sysconf_load(argv[1]);
    CHECK(sysconf_get(SC_LOW_BAT)==10);
    CHECK(sysconf_key("low_bat")==SC_LOW_BAT);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("batlow ok\n");
    return 0;
}
