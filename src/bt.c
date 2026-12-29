/* bt.c — BlueZ backend for the Bluetooth page.
 *
 * BaseOS keeps the vendor Bluetooth bring-up path: /mnt/vendor/ctrl/setBluetooth.sh
 * attaches the RTL8821CS UART, then the systemctl shim starts D-Bus and
 * bluetoothd on demand.  On the stock firmware the same script exists, so the
 * bring-up below works on both.  Pairing uses bluetoothctl with a
 * NoInputNoOutput agent (Just Works); everything blocks, so each action runs
 * on its own thread and the UI only reads the result.
 */
#define _GNU_SOURCE
#include "tsuchi.h"
#include "paths.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdarg.h>
#include <strings.h>
#include <pthread.h>
#include <sys/wait.h>

#define BT_MAX 12
#define BTCTL_TIMEOUT 25

static volatile int g_busy = 0;
static pthread_mutex_t g_note_lock = PTHREAD_MUTEX_INITIALIZER;

static void bt_note(App *a, const char *fmt, ...) {
    char msg[80];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    pthread_mutex_lock(&g_note_lock);
    snprintf(a->bt_note, sizeof(a->bt_note), "%s", msg);
    pthread_mutex_unlock(&g_note_lock);
    a->dirty = 1;
}

static int sh(const char *fmt, ...) {
    char cmd[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(cmd, sizeof(cmd), fmt, ap);
    va_end(ap);
    int rc = system(cmd);
    return WIFEXITED(rc) ? WEXITSTATUS(rc) : -1;
}

static int cap(char *out, size_t n, const char *fmt, ...) {
    char cmd[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(cmd, sizeof(cmd), fmt, ap);
    va_end(ap);
    out[0] = 0;
    FILE *f = popen(cmd, "r");
    if (!f) return -1;
    size_t got = fread(out, 1, n - 1, f);
    out[got] = 0;
    pclose(f);
    return (int)got;
}

static int powered(void) {
    char out[1024];
    if (cap(out, sizeof(out), "timeout 6 bluetoothctl show 2>/dev/null") <= 0) return 0;
    return strstr(out, "Powered: yes") != NULL;
}

/* Attach hci0, start BlueZ and make the adapter pairable. Idempotent. */
static int ensure(App *a) {
    if (a->bt_ready && powered()) return 1;

    sh("rfkill unblock bluetooth >/dev/null 2>&1");
    if (access("/sys/class/bluetooth/hci0", F_OK) != 0) {
        if (access("/mnt/vendor/ctrl/setBluetooth.sh", X_OK) == 0)
            sh("/mnt/vendor/ctrl/setBluetooth.sh init >/dev/null 2>&1");
        else
            sh("hciconfig hci0 up >/dev/null 2>&1");
    }
    if (access("/mnt/vendor/ctrl/setBluetooth.sh", X_OK) == 0)
        sh("/mnt/vendor/ctrl/setBluetooth.sh enable >/dev/null 2>&1");
    sh("systemctl start bluetooth >/dev/null 2>&1");

    int ok = 0;
    for (int i = 0; i < 8; i++) {
        char out[256];
        if (cap(out, sizeof(out), "timeout 4 bluetoothctl show 2>/dev/null") > 0) { ok = 1; break; }
        usleep(500000);
    }
    if (!ok) return 0;

    sh("timeout 6 bluetoothctl power on >/dev/null 2>&1");
    sh("timeout 6 bluetoothctl pairable on >/dev/null 2>&1");
    sh("timeout 6 bluetoothctl system-alias Tsuchi >/dev/null 2>&1");

    /* A2DP source for headsets; harmless when no adapter/audio is present. */
    if (access("/usr/bin/bluealsa", X_OK) == 0 && sh("pidof bluealsa >/dev/null 2>&1") != 0)
        sh("/usr/bin/bluealsa -p a2dp-source --initial-volume=100 </dev/null >/tmp/bluealsa.log 2>&1 &");

    a->bt_ready = 1;
    a->bt_powered = powered();
    return a->bt_powered;
}

static int mac_index(char (*macs)[18], int n, const char *mac) {
    for (int i = 0; i < n; i++) if (!strcasecmp(macs[i], mac)) return i;
    return -1;
}

/* Reads the device list (and the Connected/Paired filters) into App. */
static void load_devices(App *a) {
    char out[8192];
    char cmac[32][18];
    int cconn[32], cpair[32];
    int cn = 0;

    memset(cconn, 0, sizeof(cconn));
    memset(cpair, 0, sizeof(cpair));

    char conn[2048], pair[2048];
    cap(conn, sizeof(conn), "timeout 6 bluetoothctl devices Connected 2>/dev/null");
    cap(pair, sizeof(pair), "timeout 6 bluetoothctl devices Paired 2>/dev/null");
    const char *sets[2] = { conn, pair };
    for (int s = 0; s < 2; s++) {
        const char *p = sets[s];
        while (*p) {
            const char *nl = strchr(p, '\n');
            char line[128];
            size_t len = nl ? (size_t)(nl - p) : strlen(p);
            if (len >= sizeof(line)) len = sizeof(line) - 1;
            memcpy(line, p, len); line[len] = 0;
            p = nl ? nl + 1 : p + len;
            if (strncmp(line, "Device ", 7)) continue;
            char *mac = line + 7;
            char *sp = strchr(mac, ' ');
            if (sp) *sp = 0;
            int i = mac_index(cmac, cn, mac);
            if (i < 0 && cn < 32) { snprintf(cmac[cn], sizeof(cmac[0]), "%s", mac); i = cn++; }
            if (i >= 0) { if (s == 0) cconn[i] = 1; else cpair[i] = 1; }
        }
    }

    if (cap(out, sizeof(out), "timeout 6 bluetoothctl devices 2>/dev/null") <= 0) {
        a->bt_count = 0;
        return;
    }

    typedef struct { char mac[18], name[48]; int conn, pair; } Dev;
    Dev dev[32];
    memset(dev, 0, sizeof(dev));
    int n = 0;
    const char *p = out;
    while (*p && n < 32) {
        const char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        char line[128];
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, p, len); line[len] = 0;
        p = nl ? nl + 1 : p + len;
        if (strncmp(line, "Device ", 7)) continue;
        char *mac = line + 7;
        char *sp = strchr(mac, ' ');
        if (!sp) continue;
        *sp = 0;
        char *name = sp + 1;
        while (*name == ' ') name++;
        int ci = mac_index(cmac, cn, mac);
        snprintf(dev[n].mac, sizeof(dev[n].mac), "%s", mac);
        /* BlueZ reports an unresolved alias as the MAC with dashes; that is
         * already on the second line, so show a readable placeholder. */
        int maclike = name[0] && strlen(name) == 17 && name[2] == '-' && name[5] == '-';
        if (name[0] && !maclike)
            snprintf(dev[n].name, sizeof(dev[n].name), "%s", name);
        else
            snprintf(dev[n].name, sizeof(dev[n].name), "未知设备");
        dev[n].conn = ci >= 0 ? cconn[ci] : 0;
        dev[n].pair = ci >= 0 ? cpair[ci] : 0;
        n++;
    }

    /* Insertion sort: connected first, then paired, then name. */
    for (int i = 1; i < n; i++) {
        Dev key = dev[i];
        int j = i - 1;
        while (j >= 0) {
            int better = key.conn != dev[j].conn ? key.conn > dev[j].conn :
                         key.pair != dev[j].pair ? key.pair > dev[j].pair :
                         strcasecmp(key.name, dev[j].name) < 0;
            if (!better) break;
            dev[j + 1] = dev[j];
            j--;
        }
        dev[j + 1] = key;
    }

    int take = n < BT_MAX ? n : BT_MAX;
    for (int i = 0; i < take; i++) {
        snprintf(a->bt_mac[i], sizeof(a->bt_mac[i]), "%s", dev[i].mac);
        snprintf(a->bt_name[i], sizeof(a->bt_name[i]), "%s", dev[i].name);
        a->bt_connected[i] = dev[i].conn;
        a->bt_paired[i] = dev[i].pair;
    }
    a->bt_count = take;
    if (a->bt_sel >= take) a->bt_sel = take > 0 ? take - 1 : 0;
}

static void *scan_thread(void *arg) {
    App *a = (App *)arg;
    if (ensure(a)) {
        bt_note(a, "正在扫描…");
        sh("timeout 9 bluetoothctl --timeout 6 scan on >/dev/null 2>&1");
        load_devices(a);
        a->bt_powered = powered();
        bt_note(a, a->bt_count > 0 ? tr("扫描完成 · %d 个设备") : "没有发现设备", a->bt_count);
    } else {
        bt_note(a, "蓝牙没有启动");
    }
    a->bt_scanning = 0;
    g_busy = 0;
    a->dirty = 1;
    return NULL;
}

static void *connect_thread(void *arg) {
    App *a = (App *)arg;
    int sel = a->bt_sel;
    if (sel < 0 || sel >= a->bt_count) { g_busy = 0; a->dirty = 1; return NULL; }
    char mac[18], name[48];
    snprintf(mac, sizeof(mac), "%s", a->bt_mac[sel]);
    snprintf(name, sizeof(name), "%s", a->bt_name[sel]);
    if (!ensure(a)) {
        bt_note(a, "蓝牙没有启动");
    } else {
        bt_note(a, tr("正在配对 %s…"), name);
        sh("timeout %d bluetoothctl --agent NoInputNoOutput pair %s >/dev/null 2>&1", BTCTL_TIMEOUT, mac);
        sh("timeout 6 bluetoothctl trust %s >/dev/null 2>&1", mac);
        sh("timeout %d bluetoothctl connect %s >/dev/null 2>&1", BTCTL_TIMEOUT, mac);
        load_devices(a);
        int idx = -1;
        for (int i = 0; i < a->bt_count; i++) if (!strcasecmp(a->bt_mac[i], mac)) { idx = i; break; }
        if (idx >= 0 && a->bt_connected[idx]) bt_note(a, tr("已连接 %s"), a->bt_name[idx]);
        else bt_note(a, "连接失败，检查设备是否在可配对状态");
    }
    a->bt_powered = powered();
    g_busy = 0;
    a->dirty = 1;
    return NULL;
}

static void *disconnect_thread(void *arg) {
    App *a = (App *)arg;
    int sel = a->bt_sel;
    if (sel < 0 || sel >= a->bt_count) { g_busy = 0; a->dirty = 1; return NULL; }
    char mac[18];
    snprintf(mac, sizeof(mac), "%s", a->bt_mac[sel]);
    bt_note(a, "正在断开…");
    sh("timeout 12 bluetoothctl disconnect %s >/dev/null 2>&1", mac);
    load_devices(a);
    bt_note(a, "已断开");
    g_busy = 0;
    a->dirty = 1;
    return NULL;
}

static void *power_thread(void *arg) {
    App *a = (App *)arg;
    if (a->bt_powered) {
        sh("timeout 6 bluetoothctl power off >/dev/null 2>&1");
        sh("timeout 2 rfkill block bluetooth >/dev/null 2>&1");
        a->bt_powered = 0;
        a->bt_ready = 0;
        bt_note(a, "蓝牙已关闭");
    } else {
        sh("timeout 2 rfkill unblock bluetooth >/dev/null 2>&1");
        if (ensure(a)) bt_note(a, "蓝牙已开启");
        else bt_note(a, "蓝牙启动失败");
        a->bt_powered = powered();
    }
    g_busy = 0;
    a->dirty = 1;
    return NULL;
}

typedef struct { App *a; char pin[32]; } PinJob;

/* Best-effort KeyboardDisplay pairing: bluetoothctl reads the PIN/confirm
 * answer from stdin. Some stacks still refuse devices that use a numeric
 * comparison, but this covers PIN-entry and passkey-confirm devices. */
static void *pair_pin_thread(void *arg) {
    PinJob *j = (PinJob *)arg;
    App *a = j->a;
    int sel = a->bt_sel;
    if (sel < 0 || sel >= a->bt_count) { free(j); g_busy = 0; a->dirty = 1; return NULL; }
    char mac[18], name[48];
    snprintf(mac, sizeof(mac), "%s", a->bt_mac[sel]);
    snprintf(name, sizeof(name), "%s", a->bt_name[sel]);
    bt_note(a, tr("正在用配对码连接 %s…"), name);
    FILE *f = fopen(TS_BT_PIN_IN, "w");
    if (f) { fprintf(f, "%s\nyes\n", j->pin); fclose(f); }
    sh("timeout %d sh -c 'bluetoothctl --agent KeyboardDisplay pair %s < " TS_BT_PIN_IN "' >" TS_BT_PIN_LOG " 2>&1", BTCTL_TIMEOUT, mac);
    remove(TS_BT_PIN_IN);
    sh("timeout 6 bluetoothctl trust %s >/dev/null 2>&1", mac);
    sh("timeout %d bluetoothctl connect %s >/dev/null 2>&1", BTCTL_TIMEOUT, mac);
    load_devices(a);
    int idx = -1;
    for (int i = 0; i < a->bt_count; i++) if (!strcasecmp(a->bt_mac[i], mac)) { idx = i; break; }
    if (idx >= 0 && a->bt_connected[idx]) bt_note(a, tr("已连接 %s"), a->bt_name[idx]);
    else bt_note(a, "配对码连接失败，确认设备处于配对模式");
    a->bt_powered = powered();
    g_busy = 0;
    a->dirty = 1;
    free(j);
    return NULL;
}

static int spawn(void *(*fn)(void *), App *a) {
    if (g_busy) return -1;
    g_busy = 1;
    pthread_t t;
    if (pthread_create(&t, NULL, fn, a) != 0) {
        g_busy = 0;
        return -1;
    }
    pthread_detach(t);
    return 0;
}

int bt_open(App *a) {
    a->bt_sel = 0;
    a->bt_note[0] = 0;
    if (getenv("TSUCHI_NO_HW")) {
        a->bt_scanning = 0;
        return 0;
    }
    a->bt_scanning = 1;
    if (spawn(scan_thread, a) != 0) {
        a->bt_scanning = 0;
        return -1;
    }
    return 0;
}

int bt_scan(App *a) {
    if (g_busy) return -1;
    a->bt_scanning = 1;
    return spawn(scan_thread, a);
}

int bt_connect(App *a) {
    if (a->bt_count <= 0) return -1;
    return spawn(connect_thread, a);
}

int bt_pair_pin(App *a, const char *pin) {
    if (g_busy || a->bt_count <= 0 || !pin || !*pin) return -1;
    PinJob *j = calloc(1, sizeof(*j));
    if (!j) return -1;
    j->a = a;
    snprintf(j->pin, sizeof(j->pin), "%s", pin);
    g_busy = 1;
    pthread_t t;
    if (pthread_create(&t, NULL, pair_pin_thread, j) != 0) {
        free(j); g_busy = 0; return -1;
    }
    pthread_detach(t);
    return 0;
}

int bt_disconnect(App *a) {
    if (a->bt_count <= 0) return -1;
    return spawn(disconnect_thread, a);
}

int bt_toggle(App *a) {
    return spawn(power_thread, a);
}

int bt_busy(void) { return g_busy; }

void bt_refresh(App *a) {
    if (!a->bt_ready) return;
    int p = powered();
    if (p != a->bt_powered) {
        a->bt_powered = p;
        a->dirty = 1;
    }
}
