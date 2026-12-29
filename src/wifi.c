/* wifi.c — network backend for Tsuchi.
 *
 * Two worlds have to work with the same UI:
 *
 *   stock firmware : NetworkManager (nmcli) owns the radio
 *   BaseOS         : BaseOS only brings wlan0 up; the frontend owns
 *                    association and DHCP (wpa_supplicant + BusyBox udhcpc,
 *                    exactly like NextUI's etc/wifi/wifi_init.sh)
 *
 * The backend is detected once. Everything below shells out to the platform
 * tools, which is what the rest of the launcher already does, and keeps the
 * supplicant socket in /tmp so a restart of Tsuchi reuses the running daemon.
 *
 * Optional first-boot credentials: <card>/System/wifi.conf
 *     # comments allowed
 *     ssid=MyNetwork
 *     password=secret        (omit for an open network)
 * The block is appended to <config>/wifi/wpa_supplicant.conf once, so the
 * device can join Wi-Fi (and listen on SSH) before anyone touches the pad.
 */
#define _GNU_SOURCE
#include "tsuchi.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <errno.h>
#include <pthread.h>

#define WIFI_IFACE "wlan0"
#define WPA_SOCK   "/tmp/tsuchi-wifi"

#define NET_NONE  0
#define NET_WPA   1
#define NET_NMCLI 2

static int g_backend = -1;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static char g_wifi_dir[300];
static char g_conf[320];
static char g_action[320];
static App *g_wifi_app;

static int wpa_completed(void);
static void ensure_dhcp(void);

/* Resolved platform tool paths. BaseOS hands the frontend the BusyBox PATH
 * (/sbin:/usr/sbin:/bin:/usr/bin); stock firmware has the same tools in
 * different places, and a missing /usr/sbin would otherwise hide the whole
 * supplicant. Every shell-out below uses these instead of a bare name. */
static char g_bin_wpasup[64]  = "wpa_supplicant";
static char g_bin_wpacli[64]  = "wpa_cli";
static char g_bin_ip[40]      = "ip";
static char g_bin_udhcpc[40]  = "udhcpc";
static char g_bin_killall[40] = "killall";
static char g_bin_pgrep[40]   = "pgrep";
static char g_bin_rfkill[40]  = "rfkill";
static char g_bin_nmcli[40]   = "nmcli";

static void wifi_log(const char *fmt, ...) {
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    fprintf(stderr, "wifi: %s\n", msg);
}

static void pick_tool(char *out, size_t n, const char *name) {
    /* PATH first (wrappers, test doubles), then the locations BaseOS and the
     * stock firmware actually use. */
    const char *env = getenv("PATH");
    if (env && *env) {
        char list[1024];
        snprintf(list, sizeof(list), "%s", env);
        for (char *dir = strtok(list, ":"); dir; dir = strtok(NULL, ":")) {
            char path[512];
            snprintf(path, sizeof(path), "%s/%s", *dir ? dir : ".", name);
            if (access(path, X_OK) == 0 && strlen(path) < n) {
                memcpy(out, path, strlen(path) + 1);
                return;
            }
        }
    }
    static const char *dirs[] = { "/usr/sbin", "/sbin", "/usr/bin", "/bin" };
    for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
        char path[96];
        snprintf(path, sizeof(path), "%s/%s", dirs[i], name);
        if (access(path, X_OK) == 0 && strlen(path) < n) {
            memcpy(out, path, strlen(path) + 1);
            return;
        }
    }
    snprintf(out, n, "%s", name);   /* let the shell's PATH try */
}

static void resolve_tools(void) {
    static int done = 0;
    if (done) return;
    done = 1;
    pick_tool(g_bin_wpasup, sizeof(g_bin_wpasup), "wpa_supplicant");
    pick_tool(g_bin_wpacli, sizeof(g_bin_wpacli), "wpa_cli");
    pick_tool(g_bin_ip, sizeof(g_bin_ip), "ip");
    pick_tool(g_bin_udhcpc, sizeof(g_bin_udhcpc), "udhcpc");
    pick_tool(g_bin_killall, sizeof(g_bin_killall), "killall");
    pick_tool(g_bin_pgrep, sizeof(g_bin_pgrep), "pgrep");
    pick_tool(g_bin_rfkill, sizeof(g_bin_rfkill), "rfkill");
    pick_tool(g_bin_nmcli, sizeof(g_bin_nmcli), "nmcli");
}

/* ------------------------------------------------------------------ shell */

static int shf(const char *fmt, ...) {
    char cmd[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(cmd, sizeof(cmd), fmt, ap);
    va_end(ap);
    int rc = system(cmd);
    if (rc == -1) return -1;
    return WIFEXITED(rc) ? WEXITSTATUS(rc) : -1;
}

static int capf(char *out, size_t n, const char *fmt, ...) {
    char cmd[1024];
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

/* wpa_cli over the private control socket; output goes to out. */
static int wpa_cmd(char *out, size_t n, const char *fmt, ...) {
    char args[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(args, sizeof(args), fmt, ap);
    va_end(ap);
    return capf(out, n, "%s -p %s -i %s %s 2>/dev/null",
                g_bin_wpacli, WPA_SOCK, WIFI_IFACE, args);
}

/* Escape a value for a wpa_supplicant quoted string. */
static void wpa_escape(const char *in, char *out, size_t n) {
    size_t o = 0;
    for (const char *p = in ? in : ""; *p && o + 2 < n; p++) {
        if (*p == '"' || *p == '\\') out[o++] = '\\';
        out[o++] = *p;
    }
    out[o] = 0;
}

/* ---------------------------------------------------------------- backend */

int wifi_backend(void) {
    if (g_backend >= 0) return g_backend;
    resolve_tools();
    if (shf("command -v %s >/dev/null 2>&1", g_bin_wpasup) == 0) g_backend = NET_WPA;
    else if (shf("command -v %s >/dev/null 2>&1", g_bin_nmcli) == 0) g_backend = NET_NMCLI;
    else g_backend = NET_NONE;
    wifi_log("backend=%s (%s, %s)",
             g_backend == NET_WPA ? "wpa_supplicant" :
             g_backend == NET_NMCLI ? "nmcli" : "none",
             g_bin_wpasup, g_bin_nmcli);
    return g_backend;
}

static int iface_present(void) {
    /* TSUCHI_WIFI_FAKE lets the offline self-test drive the wpa_cli paths on
     * a machine without a radio (tools/wifi_selftest.sh). */
    if (getenv("TSUCHI_WIFI_FAKE")) return 1;
    return access("/sys/class/net/" WIFI_IFACE, F_OK) == 0;
}

static int supplicant_alive(void) {
    char out[128];
    if (wpa_cmd(out, sizeof(out), "ping") <= 0) return 0;
    return strstr(out, "PONG") != NULL;
}

static void write_default_conf(void) {
    if (access(g_conf, F_OK) == 0) return;
    FILE *f = fopen(g_conf, "w");
    if (!f) return;
    fprintf(f, "ctrl_interface=%s\n", WPA_SOCK);
    fprintf(f, "disable_scan_offload=1\n");
    fprintf(f, "update_config=1\n");
    fprintf(f, "wowlan_triggers=any\n\n");
    fclose(f);
}

static void write_action_script(void) {
    /* Rewritten every start: the tool paths are not known until resolve_tools.
     * Same script as System/wifi-up.sh writes; keep the two identical.
     * One udhcpc for the whole session and the address survives a
     * disconnect: killing udhcpc on DISCONNECTED and starting a fresh one
     * (which first deletes the address) on CONNECTED took the device off the
     * network for 30-80 s after every wake from sleep. CONNECTED now asks the
     * running client to renew; one is started only if none runs. */
    FILE *f = fopen(g_action, "w");
    if (!f) return;
    fprintf(f,
        "#!/bin/sh\n"
        "IFACE=\"$1\"\n"
        "EVENT=\"$2\"\n"
        "case \"$EVENT\" in\n"
        "\tCONNECTED)\n"
        "\t\tif %s -0 udhcpc 2>/dev/null; then\n"
        "\t\t\t%s -USR1 udhcpc 2>/dev/null\n"
        "\t\telse\n"
        "\t\t\t%s -i \"$IFACE\" -b -t 5 -T 2 -A 3 >/dev/null 2>&1 &\n"
        "\t\tfi\n"
        "\t\t;;\n"
        "esac\n",
        g_bin_killall, g_bin_killall, g_bin_udhcpc);
    fclose(f);
    chmod(g_action, 0755);
}

/* Copy ssid=/password= from <card>/System/wifi.conf into the supplicant
 * config, once.  Never overwrites networks the user added from the UI. */
static void seed_from_card(void) {
    char cand[5][512];
    int ncand = 0;
    if (g_wifi_app && g_wifi_app->assets[0]) {
        char parent[512];
        path_dirname(g_wifi_app->assets, parent, sizeof(parent));
        snprintf(cand[ncand], sizeof(cand[0]), "%s/System/wifi.conf", parent);
        ncand++;
    }
    snprintf(cand[ncand++], sizeof(cand[0]), "/mnt/system/System/wifi.conf");
    snprintf(cand[ncand++], sizeof(cand[0]), "/mnt/sdcard/System/wifi.conf");
    snprintf(cand[ncand++], sizeof(cand[0]), "%s/wifi.conf", g_wifi_dir);

    char path[512];
    path[0] = 0;
    for (int i = 0; i < ncand; i++) {
        if (cand[i][0] && access(cand[i], R_OK) == 0) {
            snprintf(path, sizeof(path), "%s", cand[i]);
            break;
        }
    }
    if (!path[0]) return;
    wifi_log("seeding credentials from %s", path);

    /* already seeded? */
    size_t sz = 0;
    char *cur = NULL;
    FILE *cf = fopen(g_conf, "r");
    if (cf) {
        fseek(cf, 0, SEEK_END);
        sz = (size_t)ftell(cf);
        rewind(cf);
        cur = malloc(sz + 1);
        if (cur) {
            size_t got = fread(cur, 1, sz, cf);
            cur[got] = 0;
        }
        fclose(cf);
    }
    if (cur) {
        int seeded = strstr(cur, "ssid=") != NULL;
        free(cur);
        if (seeded) return;
    }

    char ssid[128] = "", pass[128] = "";
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\0') continue;
        int L = (int)strlen(p);
        while (L > 0 && (p[L - 1] == '\n' || p[L - 1] == '\r' || p[L - 1] == ' ')) p[--L] = 0;
        if (!strncasecmp(p, "ssid=", 5)) snprintf(ssid, sizeof(ssid), "%s", p + 5);
        else if (!strncasecmp(p, "password=", 9)) snprintf(pass, sizeof(pass), "%s", p + 9);
        else if (!strncasecmp(p, "psk=", 4)) snprintf(pass, sizeof(pass), "%s", p + 4);
    }
    fclose(f);
    if (!ssid[0]) return;

    char es[300], ep[300];
    wpa_escape(ssid, es, sizeof(es));
    wpa_escape(pass, ep, sizeof(ep));
    FILE *o = fopen(g_conf, "a");
    if (!o) return;
    fprintf(o, "network={\n\tssid=\"%s\"\n", es);
    if (pass[0]) fprintf(o, "\tpsk=\"%s\"\n", ep);
    else fprintf(o, "\tkey_mgmt=NONE\n");
    fprintf(o, "}\n");
    fclose(o);
}

static int start_supplicant(void) {
    write_default_conf();
    seed_from_card();
    write_action_script();
    shf("%s unblock wifi >/dev/null 2>&1", g_bin_rfkill);
    shf("%s link set " WIFI_IFACE " up >/dev/null 2>&1", g_bin_ip);
    wifi_log("starting supplicant: %s -B -i %s -c %s", g_bin_wpasup, WIFI_IFACE, g_conf);
    shf("%s -B -i %s -c '%s' -C %s >/dev/null 2>&1",
        g_bin_wpasup, WIFI_IFACE, g_conf, WPA_SOCK);
    /* wpa_cli -B -a runs the DHCP hook on CONNECTED. */
    if (shf("%s -f 'wpa_cli.*tsuchi-wifi' >/dev/null 2>&1", g_bin_pgrep) != 0)
        shf("%s -B -p %s -i %s -a '%s' >/dev/null 2>&1",
            g_bin_wpacli, WPA_SOCK, WIFI_IFACE, g_action);
    for (int i = 0; i < 20; i++) {
        if (supplicant_alive()) {
            wifi_log("supplicant is up");
            return 1;
        }
        usleep(100000);
    }
    wifi_log("supplicant did not answer on %s", WPA_SOCK);
    return 0;
}

static int ensure_supplicant(void) {
    pthread_mutex_lock(&g_lock);
    int ok = supplicant_alive();
    if (!ok) {
        if (!iface_present()) {
            pthread_mutex_unlock(&g_lock);
            return 0;   /* driver is not up yet; the bring-up thread retries */
        }
        ok = start_supplicant();
    }
    pthread_mutex_unlock(&g_lock);
    return ok;
}

/* BaseOS creates wlan0 late (3.5 s, or ~6.9 s on the slow-radio path), so the
 * radio is brought up from its own thread and never blocks the first frame. */
static void *bringup_thread(void *arg) {
    (void)arg;
    for (int i = 0; i < 30; i++) {
        if (ensure_supplicant()) {
            wifi_log("bring-up done after %d.%d s", i * 2, 0);
            ensure_dhcp();
            return NULL;
        }
        if (i == 0) wifi_log("%s not ready yet, retrying", WIFI_IFACE);
        sleep(2);
    }
    wifi_log("gave up waiting for %s", WIFI_IFACE);
    return NULL;
}

static void mkdir_p(const char *path) {
    char tmp[300];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p != '/') continue;
        *p = 0;
        mkdir(tmp, 0755);
        *p = '/';
    }
    mkdir(tmp, 0755);
}

int wifi_start(App *a) {
    g_wifi_app = a;
    snprintf(g_wifi_dir, sizeof(g_wifi_dir), "%s/wifi", a->config[0] ? a->config : "/tmp/tsuchi");
    snprintf(g_conf, sizeof(g_conf), "%s/wpa_supplicant.conf", g_wifi_dir);
    snprintf(g_action, sizeof(g_action), "%s/wpa_action.sh", g_wifi_dir);
    if (wifi_backend() != NET_WPA) {
        wifi_log("no wpa_supplicant on this system, network page stays disabled");
        return 0;
    }
    mkdir_p(g_wifi_dir);
    mkdir(WPA_SOCK, 0755);
    wifi_log("config %s", g_conf);
    pthread_t t;
    if (pthread_create(&t, NULL, bringup_thread, NULL) == 0) pthread_detach(t);
    return 0;
}

/* ------------------------------------------------------------------- scan */

static int rssi_pct(int rssi) {
    int p = (rssi + 100) * 2;
    if (p < 1) p = 1;
    if (p > 100) p = 100;
    return p;
}

static int parse_scan(const char *out, char (*ssid)[64], int *sig, int *sec, int max) {
    int n = 0;
    const char *p = out;
    while (*p && n < max) {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        char line[512];
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = 0;
        p = eol ? eol + 1 : p + len;

        if (!strncmp(line, "bssid", 5)) continue;      /* header */
        if (!strncmp(line, "Selected", 8)) continue;
        char *f[4];
        char *cur = line;
        int nf = 0;
        for (; nf < 4; nf++) {
            char *tab = strchr(cur, '\t');
            if (!tab) break;
            *tab = 0;
            f[nf] = cur;
            cur = tab + 1;
        }
        if (nf < 4) continue;
        const char *name = cur;
        if (!name[0]) continue;                        /* hidden SSID */
        int L = (int)strlen(name);
        while (L > 0 && (name[L - 1] == '\r' || name[L - 1] == ' ')) L--;
        if (L <= 0 || L >= 64) continue;

        int rssi = atoi(f[2]);
        int encrypted = (strstr(f[3], "WPA") || strstr(f[3], "WEP") ||
                         strstr(f[3], "SAE") || strstr(f[3], "OWE")) ? 1 : 0;
        int dup = -1;
        for (int i = 0; i < n; i++)
            if ((int)strlen(ssid[i]) == L && !strncmp(ssid[i], name, (size_t)L)) { dup = i; break; }
        if (dup >= 0) {
            int pct = rssi_pct(rssi);
            if (pct > sig[dup]) sig[dup] = pct;
            continue;
        }
        memcpy(ssid[n], name, (size_t)L);
        ssid[n][L] = 0;
        sig[n] = rssi_pct(rssi);
        sec[n] = encrypted;
        n++;
    }
    return n;
}

static int nm_scan(char (*ssid)[64], int *sig, int *sec, int max) {
    char out[8192];
    if (capf(out, sizeof(out),
             "timeout 6 nmcli -t -f SSID,SIGNAL,SECURITY dev wifi list 2>/dev/null") <= 0)
        return 0;
    int n = 0;
    const char *p = out;
    while (*p && n < max) {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        char line[256];
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = 0;
        p = eol ? eol + 1 : p + len;
        char *p1 = strchr(line, ':');
        if (!p1) continue;
        *p1 = 0;
        char *p2 = strchr(p1 + 1, ':');
        int s = atoi(p1 + 1);
        const char *secs = p2 ? p2 + 1 : "";
        if (!line[0] || !strcmp(line, "--")) continue;
        int dup = 0;
        for (int i = 0; i < n; i++)
            if (!strcmp(ssid[i], line)) { dup = 1; break; }
        if (dup) continue;
        snprintf(ssid[n], sizeof(ssid[0]), "%s", line);
        sig[n] = s;
        sec[n] = (strstr(secs, "WPA") || strstr(secs, "WEP")) ? 1 : 0;
        n++;
    }
    return n;
}

int wifi_scan(App *a, char (*ssid)[64], int *sig, int *sec, int max) {
    (void)a;
    int be = wifi_backend();
    if (be == NET_NMCLI) return nm_scan(ssid, sig, sec, max);
    if (be != NET_WPA) return -1;
    if (!ensure_supplicant()) return -1;
    char out[16384];
    wpa_cmd(out, sizeof(out), "scan");
    /* scan_results keeps answering from the previous sweep until the new one
     * lands, and a partial first answer is common. Give the sweep time, then
     * keep the best list seen. */
    usleep(1500000);
    int n = 0;
    for (int i = 0; i < 4; i++) {
        if (wpa_cmd(out, sizeof(out), "scan_results") <= 0) { usleep(300000); continue; }
        int got = parse_scan(out, ssid, sig, sec, max);
        if (got > n) n = got;
        if (n >= 3) break;
        usleep(300000);
    }
    wifi_log("scan: %d networks", n);
    return n;
}

/* ---------------------------------------------------------------- connect */

static int wpa_completed(void) {
    char out[512];
    if (wpa_cmd(out, sizeof(out), "status") <= 0) return 0;
    return strstr(out, "wpa_state=COMPLETED") != NULL;
}

static int has_ipv4(void) {
    char out[512];
    if (capf(out, sizeof(out), "%s -4 addr show dev %s 2>/dev/null",
             g_bin_ip, WIFI_IFACE) <= 0) return 0;
    return strstr(out, "inet ") != NULL;
}

/* An existing supplicant may have associated before our wpa_cli watcher was
 * running, so the CONNECTED event (and its DHCP hook) can be missed. */
static void ensure_dhcp(void) {
    if (!wpa_completed()) return;
    if (has_ipv4()) {
        wifi_log("dhcp: already has an address");
        return;
    }
    /* One client only: a running udhcpc is still working on a lease, and a
     * second one fights it (seen after a wake: two clients, address gone). */
    if (shf("%s -0 udhcpc 2>/dev/null", g_bin_killall) == 0) {
        wifi_log("dhcp: udhcpc already running");
        return;
    }
    wifi_log("dhcp: starting udhcpc on %s", WIFI_IFACE);
    shf("%s -i %s -b -t 5 -T 2 -A 3 >/dev/null 2>&1 &", g_bin_udhcpc, WIFI_IFACE);
}

static int wpa_wait_connected(int tries) {
    for (int i = 0; i < tries; i++) {
        if (wpa_completed()) return 0;
        usleep(250000);
    }
    return 1;
}

int wifi_connect_saved(App *a, const char *ssid) {
    (void)a;
    int be = wifi_backend();
    if (be == NET_NMCLI) {
        char q[160];
        shell_quote(ssid, q, sizeof(q));
        return shf("timeout 8 nmcli connection up id %s >/dev/null 2>&1", q) == 0 ? 0 : 1;
    }
    if (be != NET_WPA) return 1;
    if (!ensure_supplicant()) return 2;

    char out[4096];
    if (wpa_cmd(out, sizeof(out), "list_networks") <= 0) return 1;
    int id = -1;
    const char *p = out;
    while (*p) {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        char line[256];
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = 0;
        p = eol ? eol + 1 : p + len;
        if (!strncmp(line, "network id", 10)) continue;
        char *t1 = strchr(line, '\t');
        if (!t1) continue;
        *t1 = 0;
        char *name = t1 + 1;
        char *t2 = strchr(name, '\t');
        if (t2) *t2 = 0;
        if (!strcmp(name, ssid)) { id = atoi(line); break; }
    }
    if (id < 0) return -1;
    wpa_cmd(out, sizeof(out), "select_network %d", id);
    wpa_cmd(out, sizeof(out), "save_config");
    return wpa_wait_connected(60);
}

int wifi_connect_psk(App *a, const char *ssid, const char *psk) {
    (void)a;
    /* Never mutate the supplicant config without a real SSID: save_config
     * rewrites the file, so a bogus entry costs the user their network. */
    if (!ssid || !*ssid) return 1;
    int be = wifi_backend();
    if (be == NET_NMCLI) {
        char qs[160], qp[200];
        shell_quote(ssid, qs, sizeof(qs));
        shell_quote(psk ? psk : "", qp, sizeof(qp));
        return shf("timeout 15 nmcli device wifi connect %s password %s >/dev/null 2>&1",
                   qs, qp) == 0 ? 0 : 1;
    }
    if (be != NET_WPA) return 1;
    if (!ensure_supplicant()) return 2;

    char out[256];
    if (wpa_cmd(out, sizeof(out), "add_network") <= 0) return 1;
    int id = atoi(out);
    if (id < 0) return 1;

    char es[300], ep[300], vs[640], vp[640];
    wpa_escape(ssid, es, sizeof(es));
    wpa_escape(psk ? psk : "", ep, sizeof(ep));
    snprintf(vs, sizeof(vs), "\"%s\"", es);
    snprintf(vp, sizeof(vp), "\"%s\"", ep);
    char qs[900], qp[900];
    shell_quote(vs, qs, sizeof(qs));
    shell_quote(vp, qp, sizeof(qp));

    wpa_cmd(out, sizeof(out), "set_network %d ssid %s", id, qs);
    if (psk && *psk) wpa_cmd(out, sizeof(out), "set_network %d psk %s", id, qp);
    else wpa_cmd(out, sizeof(out), "set_network %d key_mgmt NONE", id);
    wpa_cmd(out, sizeof(out), "enable_network %d", id);
    wpa_cmd(out, sizeof(out), "select_network %d", id);
    wpa_cmd(out, sizeof(out), "save_config");
    if (wpa_wait_connected(60) == 0) return 0;

    wpa_cmd(out, sizeof(out), "remove_network %d", id);
    wpa_cmd(out, sizeof(out), "save_config");
    return 1;
}

void wifi_read_ssid(App *a) {
    /* Demo values for reproducible screenshots/UI tests only. */
    const char *demo=getenv("TSUCHI_DEMO_WIFI");
    if(demo&&*demo){
        a->wifi=1;
        snprintf(a->wifi_ssid,sizeof(a->wifi_ssid),"%s","ExampleNet");
        snprintf(a->wifi_ip,sizeof(a->wifi_ip),"%s","192.0.2.42");
        return;
    }
    a->wifi_ssid[0] = 0;
    a->wifi_ip[0] = 0;
    int be = wifi_backend();
    if (be == NET_WPA) {
        char out[512];
        if (wpa_cmd(out, sizeof(out), "status") <= 0) return;
        if (!strstr(out, "wpa_state=COMPLETED")) return;
        a->wifi = 1;
        /* wpa_cli status starts with bssid=..., so a plain strstr("ssid=")
         * matches inside bssid and shows a MAC address instead of the name.
         * Only accept ssid=/ip_address= at the start of a line. */
        char *line = out;
        while (line && *line) {
            char *nl = strchr(line, '\n');
            size_t len = nl ? (size_t)(nl - line) : strlen(line);
            if (len > 5 && !strncmp(line, "ssid=", 5)) {
                size_t n = len - 5;
                if (n > sizeof(a->wifi_ssid) - 1) n = sizeof(a->wifi_ssid) - 1;
                memcpy(a->wifi_ssid, line + 5, n);
                a->wifi_ssid[n] = 0;
            } else if (len > 11 && !strncmp(line, "ip_address=", 11)) {
                size_t n = len - 11;
                if (n > sizeof(a->wifi_ip) - 1) n = sizeof(a->wifi_ip) - 1;
                memcpy(a->wifi_ip, line + 11, n);
                a->wifi_ip[n] = 0;
            }
            line = nl ? nl + 1 : NULL;
        }
    } else if (be == NET_NMCLI) {
        char out[128];
        if (capf(out, sizeof(out), "timeout 1 iwgetid -r 2>/dev/null") <= 0) return;
        int o = 0;
        while (out[o] && out[o] != '\n' && out[o] != '\r' && o < (int)sizeof(a->wifi_ssid) - 1) o++;
        out[o] = 0;
        snprintf(a->wifi_ssid, sizeof(a->wifi_ssid), "%.*s", o, out);
    }
}

