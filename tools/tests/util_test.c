/* Host-side check for src/util.c. No display, device or qemu needed. */
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void write_file(const char *path, const char *text, size_t len) {
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(2); }
    if (len) fwrite(text, 1, len, f);
    fclose(f);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s <temp-dir>\n", argv[0]); return 2; }

    CHECK(!strcmp(path_basename("/mnt/sdcard/Roms/GBA/Game.gba"), "Game.gba"));
    CHECK(!strcmp(path_basename("Game.gba"), "Game.gba"));
    CHECK(!strcmp(path_basename("dir/"), ""));

    char out[64];
    path_stem("/mnt/sdcard/Roms/GBA/Game (USA).gba", out, sizeof(out));
    CHECK(!strcmp(out, "Game (USA)"));
    path_stem(".hidden", out, sizeof(out));
    CHECK(!strcmp(out, ".hidden"));
    path_stem("noext", out, sizeof(out));
    CHECK(!strcmp(out, "noext"));
    path_stem("a.b.c", out, sizeof(out));
    CHECK(!strcmp(out, "a.b"));

    path_dirname("/mnt/sdcard/Roms/GBA/Game.gba", out, sizeof(out));
    CHECK(!strcmp(out, "/mnt/sdcard/Roms/GBA"));
    path_dirname("/mnt", out, sizeof(out));
    CHECK(!strcmp(out, "/"));
    path_dirname("/", out, sizeof(out));
    CHECK(!strcmp(out, "/"));
    path_dirname("Game.gba", out, sizeof(out));
    CHECK(!strcmp(out, "."));
    path_dirname("a/", out, sizeof(out));
    CHECK(!strcmp(out, "."));
    path_dirname("/a/", out, sizeof(out));
    CHECK(!strcmp(out, "/"));
    path_dirname("/a//b", out, sizeof(out));
    CHECK(!strcmp(out, "/a"));

    char trim[] = " \t x y \r\n";
    str_trim(trim);
    CHECK(!strcmp(trim, "x y"));

    shell_quote("a'b", out, sizeof(out));
    CHECK(!strcmp(out, "'a'\\''b'"));
    shell_quote("plain", out, sizeof(out));
    CHECK(!strcmp(out, "'plain'"));

    size_t n = url_encode("a b/c", out, sizeof(out));
    CHECK(!strcmp(out, "a%20b%2Fc"));
    CHECK(n == strlen(out));

    char path[512];
    snprintf(path, sizeof(path), "%s/sample.txt", argv[1]);
    write_file(path, " hello \r\n", 9);
    char *buf = NULL;
    size_t len = 0;
    CHECK(read_text_file(path, &buf, &len) == 0);
    CHECK(len == 9);
    CHECK(buf && !strcmp(buf, " hello \r\n"));
    free(buf);
    CHECK(file_readable(path));
    CHECK(file_is_regular(path));
    CHECK(!file_is_regular(argv[1]));

    snprintf(path, sizeof(path), "%s/missing.txt", argv[1]);
    CHECK(read_text_file(path, &buf, &len) != 0);
    CHECK(!file_readable(path));
    CHECK(!file_is_regular(path));

    snprintf(path, sizeof(path), "%s/empty.txt", argv[1]);
    write_file(path, "", 0);
    CHECK(read_text_file(path, &buf, &len) != 0);

    if (failures) { fprintf(stderr, "%d failure(s)\n", failures); return 1; }
    return 0;
}
