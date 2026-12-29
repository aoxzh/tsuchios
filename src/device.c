/* H700 device profile: reads BaseOS's /etc/baseos-release (generated from
 * os/devices.json) so the launcher, display layer, power daemon, and hardware
 * helpers adapt automatically across all 11 Allwinner H700 handhelds without
 * hardcoding RG CubeXX assumptions. */
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int norm_rot(int deg) {
    int r = deg % 360;
    if (r < 0) r += 360;
    if (r == 90 || r == 180 || r == 270) return r;
    return 0;
}

static void unquote(char *s) {
    size_t n = strcspn(s, "\r\n");
    s[n] = 0;
    if (n >= 2 && s[0] == '"' && s[n - 1] == '"') {
        memmove(s, s + 1, n - 2);
        s[n - 2] = 0;
    }
}

static void derive_traits(DeviceProfile *p) {
    /* Clamshell models with a magnetic Hall lid switch. */
    p->has_lid = (!strcmp(p->target, "rg35xxsp") ||
                  !strcmp(p->target, "rg34xxsp") ||
                  !strcmp(p->target, "rgsp")) ? 1 : 0;

    /* RGB stick rings on /dev/ttyS5 (still gated at runtime by hw_led_present). */
    if (!strcmp(p->target, "rgcubexx") || !strcmp(p->target, "rg40xxh"))
        p->led_rings = 2;
    else if (!strcmp(p->target, "rg40xxv"))
        p->led_rings = 1;
    else if (!p->target[0])
        p->led_rings = 2; /* unknown / legacy image without baseos-release */
    else
        p->led_rings = 0;

    /* Analogue thumbsticks (used for UI hints / diagnostics; evdev handles sticks dynamically). */
    if (!strcmp(p->target, "rgcubexx") || !strcmp(p->target, "rg35xxh") ||
        !strcmp(p->target, "rg35xxpro") || !strcmp(p->target, "rg40xxh") ||
        !strcmp(p->target, "rg34xxsp"))
        p->has_sticks = 2;
    else if (!strcmp(p->target, "rg40xxv"))
        p->has_sticks = 1;
    else
        p->has_sticks = 0;
}

int device_load(const char *release_path, DeviceProfile *out) {
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    out->has_wifi = 1;
    out->has_bt = 1;
    out->led_rings = 2;

    const char *path = release_path;
    if (!path || !*path) path = getenv("TSUCHI_BASEOS_RELEASE");
    if (!path || !*path) path = "/etc/baseos-release";

    FILE *f = fopen(path, "r");
    if (!f) {
        snprintf(out->model, sizeof(out->model), "H700");
        derive_traits(out);
        return -1;
    }

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *val = eq + 1;
        unquote(val);
        if (!strcmp(line, "BASEOS_TARGET"))
            snprintf(out->target, sizeof(out->target), "%s", val);
        else if (!strcmp(line, "BASEOS_DEVICE"))
            snprintf(out->device, sizeof(out->device), "%s", val);
        else if (!strcmp(line, "BASEOS_MODEL"))
            snprintf(out->model, sizeof(out->model), "%s", val);
        else if (!strcmp(line, "BASEOS_PANEL_ROTATION_CCW"))
            out->rotation_ccw = norm_rot(atoi(val));
        else if (!strcmp(line, "BASEOS_WIFI"))
            out->has_wifi = atoi(val) ? 1 : 0;
        else if (!strcmp(line, "BASEOS_BLUETOOTH"))
            out->has_bt = atoi(val) ? 1 : 0;
    }
    fclose(f);

    if (!out->model[0]) {
        if (out->target[0]) snprintf(out->model, sizeof(out->model), "%s", out->target);
        else snprintf(out->model, sizeof(out->model), "H700");
    }
    derive_traits(out);
    return 0;
}

static DeviceProfile cached_dev;
static int cached_ok;

const DeviceProfile *device_profile(void) {
    if (!cached_ok) {
        device_load(NULL, &cached_dev);
        cached_ok = 1;
    }
    return &cached_dev;
}

void device_reload(void) {
    cached_ok = 0;
}
