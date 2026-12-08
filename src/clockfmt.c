/* Launcher clock text. hour12 0 is 24-hour HH:MM. Any other value is
 * 12-hour with AM/PM. This is the status bar, not an in-game overlay. */
#include "tsuchi.h"

#include <stdio.h>

int clock_format(int hour, int min, int hour12, char *out, int cap){
    if(!out||cap<9) return -1;
    if(hour<0||hour>23||min<0||min>59) return -1;
    int n;
    if(hour12){
        int h=hour%12; if(h==0) h=12;
        n=snprintf(out,(size_t)cap,"%d:%02d %s",h,min,hour<12?"AM":"PM");
    } else {
        n=snprintf(out,(size_t)cap,"%02d:%02d",hour,min);
    }
    return n>0&&n<cap?0:-1;
}
