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

    /* Regression: libraries with >512 games must be fully scanned. */
    enum { BIG=700 };
    int big_ids[BIG];
    unsigned char big_hide[BIG];
    uint16_t big_cnt[BIG];
    uint32_t big_secs[BIG];
    for(int i=0;i<BIG;i++){
        big_ids[i]=i;
        big_hide[i]=0;
        big_cnt[i]=3;
        big_secs[i]=120;
    }
    big_cnt[650]=0;
    big_secs[650]=0;
    CHECK(pick_choose(BIG, big_ids, big_hide, big_cnt, big_secs, 2, 19, &gi)==0);
    CHECK(gi==650);
    int hit_over_512=0;
    for(unsigned s=1;s<80;s++){
        if(pick_choose(BIG, big_ids, big_hide, big_cnt, big_secs, 0, s, &gi)==0 && gi>=512)
            hit_over_512=1;
    }
    CHECK(hit_over_512);

    if(failures){ fprintf(stderr,"%d checks failed\n",failures); return 1; }
    printf("pick ok\n");
    return 0;
}
