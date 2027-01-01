/* Host check for src/pick.c. */
#include "tsuchi.h"

#include <stdio.h>
#include <stdint.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(void){
    int ids[]={0,1,2,3};
    unsigned char hide[]={0,1,0,0};
    uint16_t cnt[]={2,0,0,5};
    uint32_t secs[]={100,0,0,20};
    int gi=-1;
    CHECK(pick_choose(4, ids, hide, cnt, secs, 1, 7, &gi)==0);
    CHECK(gi==2);
    CHECK(pick_choose(4, ids, hide, cnt, secs, 2, 3, &gi)==0);
    CHECK(gi==2); /* never-played wins over a short session */
    hide[2]=1;
    CHECK(pick_choose(4, ids, hide, cnt, secs, 2, 3, &gi)==0);
    CHECK(gi==3); /* 20s is less than 100s; hidden 1 and 2 skipped */
    CHECK(pick_choose(4, ids, hide, cnt, secs, 0, 1, &gi)==0);
    CHECK(gi==0 || gi==3);
    CHECK(pick_choose(0, ids, hide, cnt, secs, 0, 1, &gi)<0);
    if(failures){ fprintf(stderr,"%d checks failed\n",failures); return 1; }
    printf("pick ok\n");
    return 0;
}
