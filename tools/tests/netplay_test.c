/* Host checks for src/netplay.c: defaults, host/client persistence,
 * sanitization, RetroArch cfg emission, and JSON status output. */
#include "tsuchi.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void read_all(const char *path, char *out, size_t cap){
    out[0] = 0;
    FILE *f = fopen(path, "r");
    assert(f != NULL);
    size_t n = fread(out, 1, cap - 1, f);
    out[n] = 0;
    fclose(f);
}

int main(void){
    char dir[] = "/tmp/tsuchi-netplay-XXXXXX";
    assert(mkdtemp(dir) != NULL);

    NetplayCfg c;
    assert(netplay_load(dir, &c) == 0);
    assert(c.mode == 0);
    assert(c.port == 55435);
    assert(c.frames == 1);
    assert(c.spectator == 0);
    assert(strcmp(c.nickname, "TsuchiPlayer") == 0);

    char racfg[512];
    snprintf(racfg, sizeof(racfg), "%s/ra-netplay.cfg", dir);
    assert(netplay_write_ra_cfg(&c, racfg) == 0);

    /* Host mode */
    c.mode = 1;
    c.port = 55436;
    c.frames = 2;
    snprintf(c.nickname, sizeof(c.nickname), "P1\"Host;\n");
    assert(netplay_save(dir, &c) == 0);

    NetplayCfg r;
    assert(netplay_load(dir, &r) == 0);
    assert(r.mode == 1);
    assert(r.port == 55436);
    assert(r.frames == 2);
    assert(strcmp(r.nickname, "P1Host") == 0);
    assert(netplay_write_ra_cfg(&r, racfg) == 1);
    char buf[1024];
    read_all(racfg, buf, sizeof(buf));
    assert(strstr(buf, "netplay_mode = \"false\"") != NULL);
    assert(strstr(buf, "netplay_ip_port = \"55436\"") != NULL);
    assert(strstr(buf, "netplay_nickname = \"P1Host\"") != NULL);
    assert(strstr(buf, "netplay_delay_frames = \"2\"") != NULL);

    /* Client mode requires host_ip */
    r.mode = 2;
    r.host_ip[0] = 0;
    assert(netplay_write_ra_cfg(&r, racfg) == 0);
    snprintf(r.host_ip, sizeof(r.host_ip), "192.0.2.42");
    r.spectator = 1;
    assert(netplay_save(dir, &r) == 0);
    assert(netplay_write_ra_cfg(&r, racfg) == 1);
    read_all(racfg, buf, sizeof(buf));
    assert(strstr(buf, "netplay_mode = \"true\"") != NULL);
    assert(strstr(buf, "netplay_ip_address = \"192.0.2.42\"") != NULL);
    assert(strstr(buf, "netplay_start_as_spectator = \"true\"") != NULL);

    /* Status JSON */
    char js[512];
    assert(netplay_status_json(dir, js, sizeof(js)) > 0);
    assert(strstr(js, "\"mode\":\"client\"") != NULL);
    assert(strstr(js, "\"host_ip\":\"192.0.2.42\"") != NULL);
    assert(strstr(js, "\"spectator\":true") != NULL);

    char conf[512];
    snprintf(conf, sizeof(conf), "%s/netplay.conf", dir);
    remove(racfg);
    remove(conf);
    rmdir(dir);
    return 0;
}
