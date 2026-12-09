/* Whether the launcher asks before starting a game.
 * 1 asks. Any other value starts immediately.
 * An agent launch can skip the question. */
#include "tsuchi.h"

int launch_needs_confirm(int setting){
    return setting==1;
}
