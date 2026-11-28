/* Pure geometry for the letterboxed launcher canvas. Keeping the arithmetic
 * here lets the host test cover every supported panel size without a display. */
#include "tsuchi.h"

void disp_scale_geometry(int fb_w, int fb_h, int *dw, int *dh, int *ox, int *oy) {
    int d = fb_w < fb_h ? fb_w : fb_h;
    if (d > SCREEN_W) d = SCREEN_W;
    if (d < 1) d = 1;
    *dw = d;
    *dh = d;
    *ox = (fb_w - d) / 2;
    *oy = (fb_h - d) / 2;
}
