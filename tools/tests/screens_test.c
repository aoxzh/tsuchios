/* Host-side check for src/screens.c: the screen-name registry. */
#include "tsuchi.h"
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(void) {
    CHECK(screen_count() == SCR_COUNT);
    for (int i = 0; i < screen_count(); i++) {
        int id = screen_id_at(i);
        CHECK(id >= 0);
        const char *name = screen_name(id);
        CHECK(name && strcmp(name, "?") != 0);
        if (screen_remote(id)) CHECK(screen_from_name(name) == id);
        else CHECK(screen_from_name(name) == -1);
    }
    CHECK(screen_id_at(-1) == -1);
    CHECK(screen_id_at(screen_count()) == -1);
    CHECK(!strcmp(screen_name(SCR_INFO), "info"));
    CHECK(screen_from_name("about") == SCR_INFO);
    CHECK(screen_from_name("no-such-page") == -1);
    CHECK(screen_from_name(NULL) == -1);
    CHECK(!strcmp(screen_name(SCR_COUNT), "?"));
    if (failures) { fprintf(stderr, "%d failure(s)\n", failures); return 1; }
    return 0;
}
