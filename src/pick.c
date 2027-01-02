/* Pick one game from a prepared list.
 * mode 0: any visible game
 * mode 1: never played (play_count 0)
 * mode 2: least played among those with a play count, else never played
 * Hidden games are skipped. Does not launch. */
#include "tsuchi.h"

#include <stdint.h>
#include <stdlib.h>

static uint32_t mix32(uint32_t x){
    x += 0x9e3779b9u;
    x = (x ^ (x >> 16)) * 0x85ebca6bu;
    x = (x ^ (x >> 13)) * 0xc2b2ae35u;
    return x ^ (x >> 16);
}

int pick_choose(int n, const int *ids, const unsigned char *hide,
                const uint16_t *play_count, const uint32_t *play_secs,
                int mode, unsigned seed, int *out_gi){
    if(!ids||n<=0||!out_gi) return -1;
    uint32_t rng = mix32(seed ? (uint32_t)seed : 1u);
    int chosen = -1;
    unsigned nc = 0;
    unsigned best = ~0u;
    for(int i=0;i<n;i++){
        int gi=ids[i];
        if(gi<0) continue;
        if(hide&&hide[gi]) continue;
        unsigned short cnt=play_count?play_count[gi]:0;
        unsigned secs=play_secs?play_secs[gi]:0;
        if(mode==1 && cnt) continue;
        if(mode==2){
            if(!cnt){
                if(best!=0){ nc=0; best=0; chosen=-1; }
            } else {
                if(best==0) continue;
                if(secs<best){ best=secs; nc=0; chosen=-1; }
                else if(secs>best) continue;
            }
        }
        nc++;
        rng = mix32(rng ^ (uint32_t)(i + 1));
        if(nc == 1 || (rng % nc) == 0) chosen = gi;
    }
    if(nc==0 || chosen<0) return -1;
    *out_gi = chosen;
    return 0;
}
