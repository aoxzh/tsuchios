/* Whether a ROM may appear in search. Hidden games stay out, the same as
 * the home list, Recent, and collections. Favourites-only hides the rest.
 * The folder browser can still open a hidden file. */
#include "tsuchi.h"

int search_include(int hidden, int fav_only, int favourite){
    if(hidden) return 0;
    if(fav_only && !favourite) return 0;
    return 1;
}
