/* Host check for letterbox geometry, panel rotation, and bilinear blitter (src/scale.c). */
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void expect(int w, int h, int dw, int dh, int ox, int oy) {
    int aw, ah, ax, ay;
    disp_scale_geometry(w, h, &aw, &ah, &ax, &ay);
    CHECK(aw == dw && ah == dh && ax == ox && ay == oy);
}

int main(void) {
    expect(720, 720, 720, 720, 0, 0);
    expect(640, 480, 480, 480, 80, 0);    /* RG35XX / RG40XX family */
    expect(720, 480, 480, 480, 120, 0);   /* RG34XX / RG34XX SP / RG SP */
    expect(480, 640, 480, 480, 0, 80);    /* RG28XX physical dimensions */
    expect(1280, 720, 720, 720, 280, 0);  /* HDMI: centred, not scaled */

    /* Logical size & rotation mapping (matching os/src/fbsplash.c). */
    int lw, lh, px, py;
    disp_logical_size(480, 640, 90, &lw, &lh);
    CHECK(lw == 640 && lh == 480);
    disp_rotate_point(90, 640, 480, 0, 0, &px, &py);
    CHECK(px == 0 && py == 639);          /* top-left logical -> bottom-left physical */
    disp_rotate_point(90, 640, 480, 639, 0, &px, &py);
    CHECK(px == 0 && py == 0);            /* top-right logical -> top-left physical */
    disp_rotate_point(90, 640, 480, 0, 479, &px, &py);
    CHECK(px == 479 && py == 639);        /* bottom-left logical -> bottom-right physical */

    /* Build a 720x720 quadrant test pattern:
     * TL = red, TR = green, BL = blue, BR = white. */
    px_t *src = calloc((size_t)SCREEN_W * SCREEN_H, sizeof(px_t));
    CHECK(src != NULL);
    for (int y = 0; y < SCREEN_H; y++) {
        for (int x = 0; x < SCREEN_W; x++) {
            px_t c = (y < 360) ? (x < 360 ? 0xffff0000u : 0xff00ff00u)
                               : (x < 360 ? 0xff0000ffu : 0xffffffffu);
            src[(size_t)y * SCREEN_W + x] = c;
        }
    }

    /* 1. 640x480 unrotated (RG35XX / RG40XX): letterboxed [80..559], bilinear seam. */
    px_t *fb640 = calloc(640u * 480u, sizeof(px_t));
    CHECK(fb640 != NULL);
    disp_blit_canvas(src, NULL, 0, fb640, 640, 480, 640, 0);
    CHECK(fb640[0] == 0u);                                  /* left pillarbox stays black */
    CHECK(fb640[100u * 640u + 150u] == 0xffff0000u);        /* TL quadrant = red */
    CHECK(fb640[100u * 640u + 450u] == 0xff00ff00u);        /* TR quadrant = green */
    CHECK(fb640[350u * 640u + 150u] == 0xff0000ffu);        /* BL quadrant = blue */
    CHECK(fb640[350u * 640u + 450u] == 0xffffffffu);        /* BR quadrant = white */

    /* 2. 480x640 rotated 90 deg CCW (RG28XX):
     * Logical (640x480) has TL red at lx in [80..319], ly in [0..239]
     * -> physical px = ly in [0..239], py = 639 - lx in [320..559].
     * Pillarboxes stay at py < 80 and py >= 560. */
    px_t *fb28 = calloc(480u * 640u, sizeof(px_t));
    CHECK(fb28 != NULL);
    disp_blit_canvas(src, NULL, 0, fb28, 480, 640, 480, 90);
    CHECK(fb28[10u * 480u + 240u] == 0u);                   /* top bar (right pillarbox) black */
    CHECK(fb28[600u * 480u + 240u] == 0u);                  /* bottom bar (left pillarbox) black */
    CHECK(fb28[450u * 480u + 100u] == 0xffff0000u);         /* TL logical -> lower-left physical */
    CHECK(fb28[200u * 480u + 100u] == 0xff00ff00u);         /* TR logical -> upper-left physical */
    CHECK(fb28[450u * 480u + 350u] == 0xff0000ffu);         /* BL logical -> lower-right physical */
    CHECK(fb28[200u * 480u + 350u] == 0xffffffffu);         /* BR logical -> upper-right physical */

    free(fb28);
    free(fb640);
    free(src);
    if (failures) { fprintf(stderr, "%d failure(s)\n", failures); return 1; }
    return 0;
}
