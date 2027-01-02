/* Host check for src/runtime.c. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int cores_installed_count(void){ return 0; }

static void touch(const char *path, int exec){
    FILE *f = fopen(path, "w");
    if(!f){ perror(path); return; }
    fputs("#!/bin/sh\n", f);
    fclose(f);
    if(exec) chmod(path, 0755);
}

int main(int argc, char **argv){
    if(argc < 2){ fprintf(stderr, "usage: %s <dir>\n", argv[0]); return 2; }
    char rt[512], p[600];
    snprintf(rt, sizeof(rt), "%s/stock", argv[1]);
    RuntimeInfo info;
    CHECK(runtime_probe(rt, &info) == 0);
    CHECK(info.ready == 0);
    CHECK(info.core_count == 0);

    /* Create fake stock runtime with 2 cores + ppsspp */
    snprintf(p, sizeof(p), "%s/stock", argv[1]); mkdir(p, 0755);
    snprintf(p, sizeof(p), "%s/stock/deep", argv[1]); mkdir(p, 0755);
    snprintf(p, sizeof(p), "%s/stock/deep/retro", argv[1]); mkdir(p, 0755);
    snprintf(p, sizeof(p), "%s/stock/deep/retro/cores", argv[1]); mkdir(p, 0755);
    snprintf(p, sizeof(p), "%s/stock/deep/ppsspp", argv[1]); mkdir(p, 0755);
    snprintf(p, sizeof(p), "%s/stock/deep/retro/retroarch", argv[1]); touch(p, 1);
    snprintf(p, sizeof(p), "%s/stock/deep/retro/cores/mgba_libretro.so", argv[1]); touch(p, 0);
    snprintf(p, sizeof(p), "%s/stock/deep/retro/cores/fceumm_libretro.so", argv[1]); touch(p, 0);
    snprintf(p, sizeof(p), "%s/stock/deep/retro/cores/readme.txt", argv[1]); touch(p, 0);

    CHECK(runtime_probe(rt, &info) == 0);
    CHECK(info.ready == 1);
    CHECK(strcmp(info.root, rt) == 0);
    CHECK(info.core_count == 2);
    CHECK(info.has_ppsspp == 1);
    CHECK(info.has_drastic == 0);
    CHECK(runtime_core_present(info.root, "mgba") == 1);
    CHECK(runtime_core_present(info.root, "fceumm") == 1);
    CHECK(runtime_core_present(info.root, "flycast") == 0);
    CHECK(runtime_core_present(info.root, "../evil") == 0);

    /* Long path (>128 chars) must not truncate info.root. */
    char deep[256], deep2[320], linkp[400];
    snprintf(deep, sizeof(deep), "%s/very_long_directory_segment_one_for_runtime_root_test", argv[1]);
    mkdir(deep, 0755);
    snprintf(deep2, sizeof(deep2), "%s/very_long_directory_segment_two_for_runtime_root_test", deep);
    mkdir(deep2, 0755);
    snprintf(linkp, sizeof(linkp), "%s/stock_runtime_symlink_target_long_enough", deep2);
    CHECK(symlink(rt, linkp) == 0);
    CHECK(strlen(linkp) > 128);
    CHECK(runtime_probe(linkp, &info) == 0);
    CHECK(info.ready == 1);
    CHECK(strcmp(info.root, linkp) == 0);
    CHECK(runtime_core_present(info.root, "mgba") == 1);

    /* Folder scaffold: idempotent and rejects traversal. */
    char card[512];
    snprintf(card, sizeof(card), "%s/card", argv[1]);
    mkdir(card, 0755);
    int created = runtime_init_dirs(card);
    CHECK(created == 24); /* Roms + 19 systems + Bios/Saves/Screenshots/Cheats */
    CHECK(runtime_init_dirs(card) == 0);
    snprintf(p, sizeof(p), "%s/Roms/GBA", card); CHECK(access(p, F_OK) == 0);
    snprintf(p, sizeof(p), "%s/Bios", card); CHECK(access(p, F_OK) == 0);
    snprintf(p, sizeof(p), "%s/Screenshots", card); CHECK(access(p, F_OK) == 0);
    CHECK(runtime_init_dirs("../escape") < 0);
    CHECK(runtime_init_dirs("/no/such/card") < 0);

    if(failures){ fprintf(stderr, "%d checks failed\n", failures); return 1; }
    printf("runtime ok\n");
    return 0;
}
