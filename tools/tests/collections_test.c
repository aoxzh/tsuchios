/* Host-side check for src/collections.c (no display, no qemu). */
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(int argc, char **argv){
    if(argc < 2){ fprintf(stderr, "usage: %s <config-dir>\n", argv[0]); return 2; }
    App a; memset(&a, 0, sizeof(a)); snprintf(a.config, sizeof(a.config), "%s", argv[1]);

    collection_load(&a);
    CHECK(a.ncoll == 0 && a.coll_total == 0);

    int ca = collection_create(&a, "动作");
    int cb = collection_create(&a, "  RPG  ");      /* trimmed */
    int dup = collection_create(&a, "动作");         /* same, not a second list */
    CHECK(ca == 0 && cb == 1 && dup == 0);
    CHECK(collection_create(&a, "") == -1);
    CHECK(collection_create(&a, "[]") == -1);        /* name becomes empty */

    CHECK(collection_toggle(&a, ca, "/rom/r1.nes") == 1);
    CHECK(collection_toggle(&a, ca, "/rom/r2.gba") == 1);
    CHECK(collection_toggle(&a, cb, "/rom/r3.sfc") == 1);
    CHECK(a.coll_total == 3);
    CHECK(a.coll_start[0] == 0 && a.coll_start[1] == 2 && a.coll_start[2] == 3);
    CHECK(collection_has(&a, ca, "/rom/r1.nes"));
    CHECK(!collection_has(&a, cb, "/rom/r1.nes"));

    /* remove the first entry: later collections' ranges shift down */
    CHECK(collection_toggle(&a, ca, "/rom/r1.nes") == 0);
    CHECK(a.coll_total == 2);
    CHECK(a.coll_start[0] == 0 && a.coll_start[1] == 1 && a.coll_start[2] == 2);
    CHECK(!collection_has(&a, ca, "/rom/r1.nes"));

    /* add back: it lands at the end of collection 0, before collection 1 */
    CHECK(collection_toggle(&a, ca, "/rom/r1.nes") == 1);
    CHECK(!strcmp(a.coll_paths[0], "/rom/r2.gba"));
    CHECK(!strcmp(a.coll_paths[1], "/rom/r1.nes"));
    CHECK(!strcmp(a.coll_paths[2], "/rom/r3.sfc"));

    /* reload from disk: names, ranges and paths survive */
    App b; memset(&b, 0, sizeof(b)); snprintf(b.config, sizeof(b.config), "%s", argv[1]);
    collection_load(&b);
    CHECK(b.ncoll == 2);
    CHECK(!strcmp(b.coll_name[0], "动作") && !strcmp(b.coll_name[1], "RPG"));
    CHECK(b.coll_start[0] == 0 && b.coll_start[1] == 2 && b.coll_start[2] == 3);
    CHECK(collection_has(&b, 0, "/rom/r2.gba"));
    CHECK(collection_has(&b, 0, "/rom/r1.nes"));
    CHECK(collection_has(&b, 1, "/rom/r3.sfc"));

    /* eight is the limit */
    char nm[32];
    for(int i = b.ncoll; i < 8; i++){ snprintf(nm, sizeof(nm), "C%d", i); CHECK(collection_create(&b, nm) == i); }
    CHECK(collection_create(&b, "overflow") == -1);
    CHECK(b.ncoll == 8 && b.coll_start[8] == b.coll_total);

    if(failures){ fprintf(stderr, "%d collection check(s) failed\n", failures); return 1; }
    printf("collections: create/has/toggle/remove/save/reload OK\n");
    return 0;
}
