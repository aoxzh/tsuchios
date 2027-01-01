/* Host checks for src/cheevos.c: defaults, 0600 permissions, quote/newline
 * sanitization, RetroArch cfg generation, and password redaction in JSON. */
#include "tsuchi.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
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
    char dir[] = "/tmp/tsuchi-cheevos-XXXXXX";
    assert(mkdtemp(dir) != NULL);

    /* Defaults when file does not exist */
    CheevosCfg c;
    assert(cheevos_load(dir, &c) == 0);
    assert(c.enable == 0);
    assert(c.hardcore == 0);
    assert(c.rich_presence == 1);
    assert(c.username[0] == 0);
    assert(c.password[0] == 0);

    /* Disabled or empty username must not emit RetroArch cfg */
    char racfg[512];
    snprintf(racfg, sizeof(racfg), "%s/ra-cheevos.cfg", dir);
    assert(cheevos_write_ra_cfg(&c, racfg) == 0);
    c.enable = 1;
    assert(cheevos_write_ra_cfg(&c, racfg) == 0);

    /* Save with quotes/newlines/backslashes in inputs — must be sanitized */
    c.enable = 1;
    c.hardcore = 1;
    c.rich_presence = 0;
    snprintf(c.username, sizeof(c.username), "retro\"user\\1\n");
    snprintf(c.password, sizeof(c.password), "sec\"ret\\pw\r\n");
    assert(cheevos_save(dir, &c) == 0);

    /* File permissions must be 0600 */
    char conf[512];
    snprintf(conf, sizeof(conf), "%s/cheevos.conf", dir);
    struct stat st;
    assert(stat(conf, &st) == 0);
    assert((st.st_mode & 0777) == 0600);

    /* Reload and check sanitized values */
    CheevosCfg r;
    assert(cheevos_load(dir, &r) == 0);
    assert(r.enable == 1);
    assert(r.hardcore == 1);
    assert(r.rich_presence == 0);
    assert(strcmp(r.username, "retrouser1") == 0);
    assert(strcmp(r.password, "secretpw") == 0);

    /* Emit RetroArch cfg and verify contents + 0600 mode */
    assert(cheevos_write_ra_cfg(&r, racfg) == 1);
    assert(stat(racfg, &st) == 0);
    assert((st.st_mode & 0777) == 0600);
    char buf[1024];
    read_all(racfg, buf, sizeof(buf));
    assert(strstr(buf, "cheevos_enable = \"true\"") != NULL);
    assert(strstr(buf, "cheevos_username = \"retrouser1\"") != NULL);
    assert(strstr(buf, "cheevos_password = \"secretpw\"") != NULL);
    assert(strstr(buf, "cheevos_hardcore_mode_enable = \"true\"") != NULL);
    assert(strstr(buf, "cheevos_richpresence_enable = \"false\"") != NULL);

    /* Status JSON must redact password */
    char js[512];
    assert(cheevos_status_json(dir, js, sizeof(js)) > 0);
    assert(strstr(js, "\"enable\":true") != NULL);
    assert(strstr(js, "\"hardcore\":true") != NULL);
    assert(strstr(js, "\"username\":\"retrouser1\"") != NULL);
    assert(strstr(js, "\"has_password\":true") != NULL);
    assert(strstr(js, "secretpw") == NULL);

    remove(racfg);
    remove(conf);
    rmdir(dir);
    return 0;
}
