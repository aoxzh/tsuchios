/* Pick one game from a prepared list.
 * mode 0: any visible game
 * mode 1: never played (play_count 0)
 * mode 2: least played among those with a play count, else never played
 * Hidden games are skipped. Does not launch. */
#include "tsuchi.h"

#include <stdint.h>
#include <stdlib.h>

int pick_choose(int n, const int *ids, const unsigned char *hide,
                const uint16_t *play_count, const uint32_t *play_secs,
                int mode, unsigned seed, int *out_gi){
    if(!ids||n<=0||!out_gi) return -1;
    int cand[512];
    int nc=0;
    unsigned best=~0u;
    for(int i=0;i<n && nc<512;i++){
        int gi=ids[i];
        if(gi<0) continue;
        if(hide&&hide[gi]) continue;
        unsigned short cnt=play_count?play_count[gi]:0;
        unsigned secs=play_secs?play_secs[gi]:0;
        if(mode==1 && cnt) continue;
        if(mode==2){
            if(!cnt){
                if(best!=0){ nc=0; best=0; }
                cand[nc++]=gi;
                continue;
            }
            if(best==0) continue;
            if(secs<best){ best=secs; nc=0; }
            if(secs==best) cand[nc++]=gi;
            continue;
        }
        cand[nc++]=gi;
    }
    if(nc<=0) return -1;
    unsigned r=seed?seed:1u;
    r=r*1103515245u+12345u;
    *out_gi=cand[r%(unsigned)nc];
    return 0;
}
