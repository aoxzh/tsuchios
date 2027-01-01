/* LAN Netplay configuration (<config>/netplay.conf).
 *
 * Headless module tested directly on the host (tools/tests/test-netplay.sh).
 * play.sh reads the same file to launch RetroArch as Host (-H) or Client (-C)
 * with matching port, nickname, delay frames, and spectator mode. */
#define _GNU_SOURCE
#include "tsuchi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void np_clean(const char *src, char *dst, size_t cap){
    if(!dst || cap == 0) return;
    size_t o = 0;
    if(src){
        for(const unsigned char *p = (const unsigned char *)src; *p && o + 1 < cap; p++){
            if(*p < 0x20 || *p == 0x7f || *p == '"' || *p == '\\' || *p == '\'' || *p == ';') continue;
            dst[o++] = (char)*p;
        }
    }
    dst[o] = 0;
}

static void np_path(const char *config_dir, char *out, size_t cap){
    snprintf(out, cap, "%s/netplay.conf", config_dir);
}

int netplay_load(const char *config_dir, NetplayCfg *out){
    if(!out) return -1;
    memset(out, 0, sizeof(*out));
    out->mode = 0;
    out->port = 55435;
    out->frames = 1;
    out->spectator = 0;
    snprintf(out->nickname, sizeof(out->nickname), "TsuchiPlayer");
    if(!config_dir || !config_dir[0]) return 0;
    char path[600];
    np_path(config_dir, path, sizeof(path));
    FILE *f = fopen(path, "r");
    if(!f) return 0;
    char line[256];
    while(fgets(line, sizeof(line), f)){
        line[strcspn(line, "\r\n")] = 0;
        if(!line[0] || line[0] == '#') continue;
        char *eq = strchr(line, '=');
        if(!eq) continue;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if(!strcmp(k, "mode")){
            int m = atoi(v);
            out->mode = (m >= 0 && m <= 2) ? m : 0;
        } else if(!strcmp(k, "port")){
            int p = atoi(v);
            if(p >= 1024 && p <= 65535) out->port = p;
        } else if(!strcmp(k, "frames")){
            int fr = atoi(v);
            if(fr >= 0 && fr <= 10) out->frames = fr;
        } else if(!strcmp(k, "spectator")){
            out->spectator = atoi(v) ? 1 : 0;
        } else if(!strcmp(k, "host_ip")){
            np_clean(v, out->host_ip, sizeof(out->host_ip));
        } else if(!strcmp(k, "nickname")){
            char tmp[48];
            np_clean(v, tmp, sizeof(tmp));
            if(tmp[0]) snprintf(out->nickname, sizeof(out->nickname), "%s", tmp);
        }
    }
    fclose(f);
    return 0;
}

int netplay_save(const char *config_dir, const NetplayCfg *cfg){
    if(!config_dir || !config_dir[0] || !cfg) return -1;
    char path[600], tmp[620];
    np_path(config_dir, path, sizeof(path));
    if(snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) return -1;
    FILE *f = fopen(tmp, "w");
    if(!f) return -1;
    int mode = (cfg->mode >= 0 && cfg->mode <= 2) ? cfg->mode : 0;
    int port = (cfg->port >= 1024 && cfg->port <= 65535) ? cfg->port : 55435;
    int frames = (cfg->frames >= 0 && cfg->frames <= 10) ? cfg->frames : 1;
    char hip[64], nick[48];
    np_clean(cfg->host_ip, hip, sizeof(hip));
    np_clean(cfg->nickname, nick, sizeof(nick));
    if(!nick[0]) snprintf(nick, sizeof(nick), "TsuchiPlayer");
    fprintf(f, "# TsuchiOS LAN Netplay configuration\n");
    fprintf(f, "mode=%d\n", mode);
    fprintf(f, "port=%d\n", port);
    fprintf(f, "frames=%d\n", frames);
    fprintf(f, "spectator=%d\n", cfg->spectator ? 1 : 0);
    fprintf(f, "host_ip=%s\n", hip);
    fprintf(f, "nickname=%s\n", nick);
    if(fclose(f) != 0){ remove(tmp); return -1; }
    if(rename(tmp, path) != 0){ remove(tmp); return -1; }
    return 0;
}

int netplay_write_ra_cfg(const NetplayCfg *cfg, const char *out_path){
    if(!cfg || !out_path || !out_path[0]) return -1;
    if(cfg->mode != 1 && cfg->mode != 2) return 0;
    char hip[64], nick[48];
    np_clean(cfg->host_ip, hip, sizeof(hip));
    np_clean(cfg->nickname, nick, sizeof(nick));
    if(!nick[0]) snprintf(nick, sizeof(nick), "TsuchiPlayer");
    if(cfg->mode == 2 && !hip[0]) return 0;
    int port = (cfg->port >= 1024 && cfg->port <= 65535) ? cfg->port : 55435;
    int frames = (cfg->frames >= 0 && cfg->frames <= 10) ? cfg->frames : 1;
    FILE *f = fopen(out_path, "w");
    if(!f) return -1;
    fprintf(f, "netplay_mode = \"%s\"\n", cfg->mode == 2 ? "true" : "false");
    fprintf(f, "netplay_ip_port = \"%d\"\n", port);
    fprintf(f, "netplay_nickname = \"%s\"\n", nick);
    fprintf(f, "netplay_delay_frames = \"%d\"\n", frames);
    fprintf(f, "netplay_start_as_spectator = \"%s\"\n", (cfg->mode == 2 && cfg->spectator) ? "true" : "false");
    fprintf(f, "netplay_use_mitm_server = \"false\"\n");
    if(cfg->mode == 2) fprintf(f, "netplay_ip_address = \"%s\"\n", hip);
    if(fclose(f) != 0){ remove(out_path); return -1; }
    return 1;
}

int netplay_status_json(const char *config_dir, char *out, int cap){
    if(!out || cap < 96) return -1;
    NetplayCfg c;
    netplay_load(config_dir, &c);
    const char *mstr = c.mode == 1 ? "host" : (c.mode == 2 ? "client" : "off");
    int n = snprintf(out, (size_t)cap,
        "{\"mode\":\"%s\",\"port\":%d,\"frames\":%d,\"spectator\":%s,\"host_ip\":\"%s\",\"nickname\":\"%s\"}",
        mstr, c.port, c.frames, c.spectator ? "true" : "false", c.host_ip, c.nickname);
    return (n > 0 && n < cap) ? n : -1;
}
