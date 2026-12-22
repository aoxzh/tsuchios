/* Whether the launcher asks before starting a game.
 * 1 asks. Any other value starts immediately.
 * An agent launch can skip the question. */
#include "tsuchi.h"

int launch_needs_confirm(int setting){
    return setting==1;
}
/* 1 when this launch should stop on the confirm dialog.
 * skip is the one-shot pass from boot_last, an agent launch, or the
 * confirm button. The caller clears skip only when the game actually starts. */
int launch_confirm_ask(int setting, int skip){
    return !skip && launch_needs_confirm(setting);
}
