/* Which title the launcher list shows. show_file 0 keeps the cleaned
 * title. Any other non-zero value shows the file stem when it is present. */
#include "tsuchi.h"

const char *disp_name(const char *clean, const char *raw, int show_file){
    if(show_file && raw && raw[0]) return raw;
    if(clean && clean[0]) return clean;
    return raw ? raw : "";
}
