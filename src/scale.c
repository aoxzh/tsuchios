/* Pure geometry, panel rotation, and bilinear presentation blitter for every
 * H700 display (720x720, 640x480, 720x480, 480x640 rotated 90 deg CCW on
 * RG28XX, and 1280x720 HDMI). Kept free of /dev/fb0 so host tests can verify
 * exact scaling and rotation across all targets without hardware. */
#include "tsuchi.h"
#include <stdint.h>
#include <string.h>

void disp_scale_geometry(int fb_w, int fb_h, int *dw, int *dh, int *ox, int *oy) {
    int d = fb_w < fb_h ? fb_w : fb_h;
    if (d > SCREEN_W) d = SCREEN_W;
    if (d < 1) d = 1;
    *dw = d;
    *dh = d;
    *ox = (fb_w - d) / 2;
    *oy = (fb_h - d) / 2;
}

/* Upright logical panel dimensions for a physical framebuffer turned by
 * rot_ccw degrees counter-clockwise (same convention as os/src/fbsplash.c). */
void disp_logical_size(int fb_w, int fb_h, int rot_ccw, int *lw, int *lh) {
    if (rot_ccw == 90 || rot_ccw == 270) {
        *lw = fb_h;
        *lh = fb_w;
    } else {
        *lw = fb_w;
        *lh = fb_h;
    }
}

/* Map an upright logical pixel (lx, ly) inside lw x lh to physical framebuffer
 * coordinates (px, py) under a counter-clockwise panel rotation. */
void disp_rotate_point(int rot_ccw, int lw, int lh, int lx, int ly, int *px, int *py) {
    switch (rot_ccw) {
        case 90:  *px = ly;          *py = lw - 1 - lx; break;
        case 180: *px = lw - 1 - lx; *py = lh - 1 - ly; break;
        case 270: *px = lh - 1 - ly; *py = lx;          break;
        default:  *px = lx;          *py = ly;          break;
    }
}

static inline px_t blend_px(px_t a, px_t b, int alpha) {
    int ia = alpha, ib = 255 - alpha;
    unsigned r = (((a >> 16) & 255) * ib + ((b >> 16) & 255) * ia) / 255;
    unsigned g = (((a >> 8)  & 255) * ib + ((b >> 8)  & 255) * ia) / 255;
    unsigned bl = ((a & 255) * ib + (b & 255) * ia) / 255;
    return 0xff000000u | (r << 16) | (g << 8) | bl;
}

static inline px_t bilerp_px(px_t c00, px_t c10, px_t c01, px_t c11, unsigned wx, unsigned wy) {
    unsigned ix = 256u - wx, iy = 256u - wy;
    unsigned w00 = (ix * iy) >> 8;
    unsigned w10 = (wx * iy) >> 8;
    unsigned w01 = (ix * wy) >> 8;
    unsigned w11 = 256u - w00 - w10 - w01;
    unsigned r  = ((((c00 >> 16) & 255u) * w00 + ((c10 >> 16) & 255u) * w10 +
                    ((c01 >> 16) & 255u) * w01 + ((c11 >> 16) & 255u) * w11 + 128u) >> 8);
    unsigned g  = ((((c00 >> 8)  & 255u) * w00 + ((c10 >> 8)  & 255u) * w10 +
                    ((c01 >> 8)  & 255u) * w01 + ((c11 >> 8)  & 255u) * w11 + 128u) >> 8);
    unsigned bl = (((c00 & 255u) * w00 + (c10 & 255u) * w10 +
                    (c01 & 255u) * w01 + (c11 & 255u) * w11 + 128u) >> 8);
    return 0xff000000u | (r << 16) | (g << 8) | bl;
}

/* Present the 720x720 logical canvas onto an arbitrary physical framebuffer,
 * with optional cross-fade (prev != NULL && 0 < blend < 255), bilinear
 * downscaling on smaller panels, and counter-clockwise rotation (RG28XX). */
void disp_blit_canvas(const px_t *src, const px_t *prev, int blend,
                      px_t *dst, int fb_w, int fb_h, int fb_pitch, int rot_ccw) {
    if (!src || !dst || fb_w < 1 || fb_h < 1 || fb_pitch < fb_w) return;
    int fade = (prev != NULL && blend > 0 && blend < 255);
    int lw, lh, dw, dh, ox, oy;
    disp_logical_size(fb_w, fb_h, rot_ccw, &lw, &lh);
    disp_scale_geometry(lw, lh, &dw, &dh, &ox, &oy);

    /* Fast 1:1 unrotated path (RG CubeXX 720x720 and 1280x720 HDMI). */
    if (rot_ccw == 0 && dw == SCREEN_W && dh == SCREEN_H) {
        int direct = (fb_pitch == SCREEN_W && ox == 0 && oy == 0);
        if (!fade) {
            if (direct) {
                memcpy(dst, src, (size_t)SCREEN_W * SCREEN_H * sizeof(px_t));
            } else {
                for (int y = 0; y < SCREEN_H; y++)
                    memcpy(dst + (size_t)(y + oy) * fb_pitch + ox,
                           src + (size_t)y * SCREEN_W, SCREEN_W * sizeof(px_t));
            }
        } else {
            for (int y = 0; y < SCREEN_H; y++) {
                px_t *out = dst + (size_t)(y + oy) * fb_pitch + ox;
                const px_t *cur = src + (size_t)y * SCREEN_W;
                const px_t *old = prev + (size_t)y * SCREEN_W;
                for (int x = 0; x < SCREEN_W; x++)
                    out[x] = blend_px(old[x], cur[x], blend);
            }
        }
        return;
    }

    /* Precompute fixed-point bilinear sample taps along X (8-bit fraction). */
    uint16_t sx0[SCREEN_W], sx1[SCREEN_W];
    uint16_t wx[SCREEN_W];
    for (int dx = 0; dx < dw; dx++) {
        int pos = ((dx * 2 + 1) * SCREEN_W * 128) / dw - 128;
        if (pos < 0) pos = 0;
        int maxp = (SCREEN_W - 1) * 256;
        if (pos > maxp) pos = maxp;
        int i0 = pos >> 8;
        int i1 = (i0 + 1 < SCREEN_W) ? (i0 + 1) : i0;
        sx0[dx] = (uint16_t)i0;
        sx1[dx] = (uint16_t)i1;
        wx[dx]  = (uint16_t)(pos & 255);
    }

    for (int dy = 0; dy < dh; dy++) {
        int pos = ((dy * 2 + 1) * SCREEN_H * 128) / dh - 128;
        if (pos < 0) pos = 0;
        int maxp = (SCREEN_H - 1) * 256;
        if (pos > maxp) pos = maxp;
        int sy0 = pos >> 8;
        int sy1 = (sy0 + 1 < SCREEN_H) ? (sy0 + 1) : sy0;
        unsigned wy = (unsigned)(pos & 255);

        const px_t *r0 = src + (size_t)sy0 * SCREEN_W;
        const px_t *r1 = src + (size_t)sy1 * SCREEN_W;
        const px_t *p0 = fade ? (prev + (size_t)sy0 * SCREEN_W) : NULL;
        const px_t *p1 = fade ? (prev + (size_t)sy1 * SCREEN_W) : NULL;

        if (rot_ccw == 0) {
            px_t *out = dst + (size_t)(oy + dy) * fb_pitch + ox;
            for (int dx = 0; dx < dw; dx++) {
                int x0 = sx0[dx], x1 = sx1[dx];
                px_t c = bilerp_px(r0[x0], r0[x1], r1[x0], r1[x1], wx[dx], wy);
                if (fade) {
                    px_t o = bilerp_px(p0[x0], p0[x1], p1[x0], p1[x1], wx[dx], wy);
                    c = blend_px(o, c, blend);
                }
                out[dx] = c;
            }
        } else {
            int ly = oy + dy;
            for (int dx = 0; dx < dw; dx++) {
                int x0 = sx0[dx], x1 = sx1[dx];
                px_t c = bilerp_px(r0[x0], r0[x1], r1[x0], r1[x1], wx[dx], wy);
                if (fade) {
                    px_t o = bilerp_px(p0[x0], p0[x1], p1[x0], p1[x1], wx[dx], wy);
                    c = blend_px(o, c, blend);
                }
                int px, py;
                disp_rotate_point(rot_ccw, lw, lh, ox + dx, ly, &px, &py);
                if (px >= 0 && px < fb_w && py >= 0 && py < fb_h)
                    dst[(size_t)py * fb_pitch + px] = c;
            }
        }
    }
}
