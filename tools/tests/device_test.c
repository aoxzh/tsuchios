/* Host check for src/device.c across BaseOS H700 device profiles. */
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void write_file(const char *path, const char *body) {
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f) { fputs(body, f); fclose(f); }
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s <tmpdir>\n", argv[0]); return 2; }
    char p[512];
    DeviceProfile d;

    /* Missing file -> safe H700 defaults. */
    snprintf(p, sizeof(p), "%s/missing", argv[1]);
    CHECK(device_load(p, &d) != 0);
    CHECK(!strcmp(d.model, "H700") && d.rotation_ccw == 0 && d.has_wifi == 1 && d.has_bt == 1 && d.has_lid == 0);

    /* RG28XX: portrait 90 deg CCW, no Wi-Fi, no Bluetooth, no lid, no RGB rings. */
    snprintf(p, sizeof(p), "%s/rg28xx", argv[1]);
    write_file(p,
        "# BaseOS release\n"
        "BASEOS_TARGET=rg28xx\n"
        "BASEOS_DEVICE=rg28xx\n"
        "BASEOS_MODEL=\"RG28XX\"\n"
        "BASEOS_PANEL_ROTATION_CCW=90\n"
        "BASEOS_WIFI=0\n"
        "BASEOS_BLUETOOTH=0\n");
    CHECK(device_load(p, &d) == 0);
    CHECK(!strcmp(d.target, "rg28xx") && !strcmp(d.model, "RG28XX"));
    CHECK(d.rotation_ccw == 90 && d.has_wifi == 0 && d.has_bt == 0);
    CHECK(d.has_lid == 0 && d.led_rings == 0 && d.has_sticks == 0);

    /* RG35XX SP: clamshell lid switch, Wi-Fi+BT, unrotated. */
    snprintf(p, sizeof(p), "%s/rg35xxsp", argv[1]);
    write_file(p,
        "BASEOS_TARGET=rg35xxsp\n"
        "BASEOS_DEVICE=rg35xx\n"
        "BASEOS_MODEL=\"RG35XX SP\"\n"
        "BASEOS_PANEL_ROTATION_CCW=0\n"
        "BASEOS_WIFI=1\n"
        "BASEOS_BLUETOOTH=1\n");
    CHECK(device_load(p, &d) == 0);
    CHECK(!strcmp(d.model, "RG35XX SP") && d.has_lid == 1 && d.has_sticks == 0 && d.led_rings == 0);

    /* RG34XX SP: clamshell + dual sticks. */
    snprintf(p, sizeof(p), "%s/rg34xxsp", argv[1]);
    write_file(p, "BASEOS_TARGET=rg34xxsp\nBASEOS_MODEL=\"RG34XX SP\"\n");
    CHECK(device_load(p, &d) == 0);
    CHECK(d.has_lid == 1 && d.has_sticks == 2);

    /* RG40XX V: single stick + single RGB ring. */
    snprintf(p, sizeof(p), "%s/rg40xxv", argv[1]);
    write_file(p, "BASEOS_TARGET=rg40xxv\nBASEOS_MODEL=\"RG40XX V\"\n");
    CHECK(device_load(p, &d) == 0);
    CHECK(d.has_lid == 0 && d.has_sticks == 1 && d.led_rings == 1);

    /* RG CubeXX: dual sticks + dual RGB rings. */
    snprintf(p, sizeof(p), "%s/rgcubexx", argv[1]);
    write_file(p, "BASEOS_TARGET=rgcubexx\nBASEOS_MODEL=\"RG CubeXX\"\n");
    CHECK(device_load(p, &d) == 0);
    CHECK(d.has_lid == 0 && d.has_sticks == 2 && d.led_rings == 2);

    if (failures) { fprintf(stderr, "%d device check(s) failed\n", failures); return 1; }
    return 0;
}
