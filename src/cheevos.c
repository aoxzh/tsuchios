/* RetroAchievements configuration (<config>/cheevos.conf).
 *
 * Headless module with no UI or hardware dependency, tested directly on the
 * host (tools/tests/test-cheevos.sh). Credentials are stored with mode 0600
 * and never printed by status helpers. play.sh reads the same file and emits
 * a transient 0600 RetroArch override snippet at game launch. */
#define _GNU_SOURCE
#include "tsuchi.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void clean_val(const char *src, char *dst, size_t cap){
    if(!dst||cap==0) return;
    size_t o=0;
    if(src){
        for(const unsigned char *p=(const unsigned char *)src; *p && o+1<cap; p++){
            if(*p<0x20 || *p==0x7f || *p=='"' || *p=='\\') continue;
            dst[o++]=(char)*p;
        }
    }
    dst[o]=0;
}

static void cfg_path(const char *config_dir, char *out, size_t cap){
    snprintf(out, cap, "%s/cheevos.conf", config_dir);
}

int cheevos_load(const char *config_dir, CheevosCfg *out){
    if(!out) return -1;
    memset(out, 0, sizeof(*out));
    out->rich_presence = 1;
    if(!config_dir || !config_dir[0]) return 0;
    char path[600];
    cfg_path(config_dir, path, sizeof(path));
    FILE *f = fopen(path, "r");
    if(!f) return 0;
    char line[256];
    while(fgets(line, sizeof(line), f)){
        line[strcspn(line, "\r\n")] = 0;
        if(!line[0] || line[0]=='#') continue;
        char *eq = strchr(line, '=');
        if(!eq) continue;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if(!strcmp(k, "enable")) out->enable = atoi(v) ? 1 : 0;
        else if(!strcmp(k, "hardcore")) out->hardcore = atoi(v) ? 1 : 0;
        else if(!strcmp(k, "rich_presence")) out->rich_presence = atoi(v) ? 1 : 0;
        else if(!strcmp(k, "username")) clean_val(v, out->username, sizeof(out->username));
        else if(!strcmp(k, "password")) clean_val(v, out->password, sizeof(out->password));
    }
    fclose(f);
    return 0;
}

int cheevos_save(const char *config_dir, const CheevosCfg *cfg){
    if(!config_dir || !config_dir[0] || !cfg) return -1;
    char path[600], tmp[620];
    cfg_path(config_dir, path, sizeof(path));
    if(snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) return -1;
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if(fd < 0) return -1;
    (void)fchmod(fd, 0600);
    FILE *f = fdopen(fd, "w");
    if(!f){ close(fd); remove(tmp); return -1; }
    char user[64], pass[96];
    clean_val(cfg->username, user, sizeof(user));
    clean_val(cfg->password, pass, sizeof(pass));
    fprintf(f, "# RetroAchievements configuration (mode 0600)\n");
    fprintf(f, "enable=%d\n", cfg->enable ? 1 : 0);
    fprintf(f, "hardcore=%d\n", cfg->hardcore ? 1 : 0);
    fprintf(f, "rich_presence=%d\n", cfg->rich_presence ? 1 : 0);
    fprintf(f, "username=%s\n", user);
    fprintf(f, "password=%s\n", pass);
    if(fclose(f) != 0){ remove(tmp); return -1; }
    if(rename(tmp, path) != 0){ remove(tmp); return -1; }
    return 0;
}

int cheevos_write_ra_cfg(const CheevosCfg *cfg, const char *out_path){
    if(!cfg || !out_path || !out_path[0]) return -1;
    char user[64], pass[96];
    clean_val(cfg->username, user, sizeof(user));
    clean_val(cfg->password, pass, sizeof(pass));
    if(!cfg->enable || !user[0]) return 0;
    int fd = open(out_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if(fd < 0) return -1;
    (void)fchmod(fd, 0600);
    FILE *f = fdopen(fd, "w");
    if(!f){ close(fd); remove(out_path); return -1; }
    fprintf(f, "cheevos_enable = \"true\"\n");
    fprintf(f, "cheevos_username = \"%s\"\n", user);
    fprintf(f, "cheevos_password = \"%s\"\n", pass);
    fprintf(f, "cheevos_hardcore_mode_enable = \"%s\"\n", cfg->hardcore ? "true" : "false");
    fprintf(f, "cheevos_richpresence_enable = \"%s\"\n", cfg->rich_presence ? "true" : "false");
    fprintf(f, "cheevos_verbose_enable = \"true\"\n");
    if(fclose(f) != 0){ remove(out_path); return -1; }
    return 1;
}

int cheevos_status_json(const char *config_dir, char *out, int cap){
    if(!out || cap < 64) return -1;
    CheevosCfg c;
    cheevos_load(config_dir, &c);
    int n = snprintf(out, (size_t)cap,
        "{\"enable\":%s,\"hardcore\":%s,\"rich_presence\":%s,\"username\":\"%s\",\"has_password\":%s}",
        c.enable ? "true" : "false",
        c.hardcore ? "true" : "false",
        c.rich_presence ? "true" : "false",
        c.username,
        c.password[0] ? "true" : "false");
    return (n > 0 && n < cap) ? n : -1;
}
