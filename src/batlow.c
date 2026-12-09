/* Launcher status-bar tint. threshold 0 turns the tint off. A threshold
 * above 50 is treated as 50. A negative level is an unknown reading and
 * is not tinted. This is the launcher icon, not an in-game overlay. */
#include "tsuchi.h"

int battery_low_at(int level, int threshold){
    if(threshold<1) return 0;
    if(threshold>50) threshold=50;
    if(level<0) return 0;
    if(level>100) level=100;
    return level<=threshold;
}
