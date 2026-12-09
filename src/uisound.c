/* Launcher click sounds. 1 is on. Any other value is off.
 * This does not change the game's own audio. */
#include "tsuchi.h"

int ui_sound_on(int setting){
    return setting==1;
}
