/* Emulator runtime probing and games-card folder initialization.
 *
 * Headless module tested directly on the host (tools/tests/test-runtime.sh).
 * Detects whether the 32-bit RetroArch runtime is present on TF1
 * (/mnt/system/stock) or drop-in TF2 (/mnt/sdcard/stock), checks per-system
 * cores, and creates the standard Roms/Bios/Saves/Screenshots/Cheats scaffold
 * so users never have to create 20 folders by hand. */
#include "tsuchi.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int has_retroarch(const char *root){
    if(!root || !root[0] || strstr(root, "..")) return 0;
    char bin[512];
    int n = snprintf(bin, sizeof(bin), "%s/deep/retro/retroarch", root);
    if(n <= 0 || n >= (int)sizeof(bin)) return 0;
    return access(bin, X_OK) == 0;
}

static int count_cores_in(const char *root){
    if(!root || !root[0]) return 0;
    char dir[512];
    int n = snprintf(dir, sizeof(dir), "%s/deep/retro/cores", root);
    if(n <= 0 || n >= (int)sizeof(dir)) return 0;
    DIR *d = opendir(dir);
    if(!d) return 0;
    int cnt = 0;
    struct dirent *e;
    while((e = readdir(d))){
        const char *dot = strrchr(e->d_name, '.');
        if(dot && !strcmp(dot, ".so")) cnt++;
    }
    closedir(d);
    return cnt;
}

static int dir_exists(const char *base, const char *sub){
    char p[512];
    int n = snprintf(p, sizeof(p), "%s/%s", base, sub);
    if(n <= 0 || n >= (int)sizeof(p)) return 0;
    struct stat st;
    return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

int runtime_probe(const char *override_root, RuntimeInfo *out){
    if(!out) return -1;
    memset(out, 0, sizeof(*out));
    const char *env = getenv("TSUCHI_STOCK");
    const char *cands[6];
    int nc = 0;
    if(override_root && override_root[0]) cands[nc++] = override_root;
    else {
        if(env && env[0]) cands[nc++] = env;
        cands[nc++] = "/mnt/system/stock";
        cands[nc++] = "/mnt/sdcard/stock";
        cands[nc++] = "/mnt/vendor";
    }
    for(int i = 0; i < nc; i++){
        if(!has_retroarch(cands[i])) continue;
        out->ready = 1;
        snprintf(out->root, sizeof(out->root), "%.*s", (int)sizeof(out->root) - 1, cands[i]);
        out->core_count = count_cores_in(cands[i]);
        out->has_ppsspp = dir_exists(cands[i], "deep/ppsspp");
        out->has_drastic = dir_exists(cands[i], "deep/drastic");
        return 0;
    }
    out->core_count = override_root ? 0 : cores_installed_count();
    return 0;
}

int runtime_core_present(const char *root, const char *core_name){
    if(!root || !root[0] || !core_name || !core_name[0]) return 0;
    if(strstr(root, "..") || strchr(core_name, '/') || strstr(core_name, "..")) return 0;
    char p[512];
    int n = snprintf(p, sizeof(p), "%s/deep/retro/cores/%s_libretro.so", root, core_name);
    if(n <= 0 || n >= (int)sizeof(p)) return 0;
    return access(p, R_OK) == 0;
}

static int ensure_dir(const char *path, int *created){
    struct stat st;
    if(stat(path, &st) == 0) return S_ISDIR(st.st_mode) ? 0 : -1;
    if(mkdir(path, 0755) == 0){
        if(created) (*created)++;
        return 0;
    }
    return (errno == EEXIST) ? 0 : -1;
}

int runtime_init_dirs(const char *card_root){
    if(!card_root || !card_root[0] || strstr(card_root, "..")) return -1;
    struct stat st;
    if(stat(card_root, &st) != 0 || !S_ISDIR(st.st_mode)) return -1;
    int created = 0;
    char p[512];
    int n = snprintf(p, sizeof(p), "%s/Roms", card_root);
    if(n <= 0 || n >= (int)sizeof(p)) return -1;
    if(ensure_dir(p, &created) != 0) return -1;

    static const char *const SYS_DIRS[] = {
        "FC", "SFC", "GB", "GBC", "GBA", "MD", "PS", "PSP", "NDS", "N64",
        "PCE", "PCECD", "SEGACD", "NEOGEO", "ARCADE", "FBNEO",
        "DREAMCAST", "SATURN", "PORTS", NULL
    };
    for(int i = 0; SYS_DIRS[i]; i++){
        n = snprintf(p, sizeof(p), "%s/Roms/%s", card_root, SYS_DIRS[i]);
        if(n <= 0 || n >= (int)sizeof(p)) return -1;
        if(ensure_dir(p, &created) != 0) return -1;
    }
    static const char *const TOP_DIRS[] = {
        "Bios", "Saves", "Screenshots", "Cheats", NULL
    };
    for(int i = 0; TOP_DIRS[i]; i++){
        n = snprintf(p, sizeof(p), "%s/%s", card_root, TOP_DIRS[i]);
        if(n <= 0 || n >= (int)sizeof(p)) return -1;
        if(ensure_dir(p, &created) != 0) return -1;
    }
    return created;
}
