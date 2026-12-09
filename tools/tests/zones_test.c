/* Host check for the 22 settings time zones. No device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(void){
    CHECK(zone_count()==22);
    CHECK(zone_index("Asia/Shanghai")==0);
    CHECK(strcmp(zone_id(3),"Asia/Tokyo")==0);
    CHECK(strcmp(zone_label(3),"东京")==0);
    CHECK(zone_index("UTC")==13);
    CHECK(zone_index("America/Los_Angeles")==18);
    CHECK(zone_index("Not/AZone")<0);
    CHECK(zone_id(-1)==NULL);
    CHECK(zone_id(22)==NULL);
    CHECK(strcmp(zone_id(21),"Pacific/Auckland")==0);
    CHECK(strcmp(zone_label(0),"北京 / 上海")==0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("zones ok\n");
    return 0;
}
