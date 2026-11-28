/* Host check for the letterbox geometry (src/scale.c). */
#include "tsuchi.h"
#include <stdio.h>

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
    expect(640, 480, 480, 480, 80, 0);    /* RG35XX family */
    expect(720, 480, 480, 480, 120, 0);   /* RG34XX / RG40XX */
    expect(480, 640, 480, 480, 0, 80);    /* RG28XX, held landscape */
    expect(1280, 720, 720, 720, 280, 0);  /* HDMI: centred, not scaled */
    if (failures) { fprintf(stderr, "%d failure(s)\n", failures); return 1; }
    return 0;
}
