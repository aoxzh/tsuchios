/* Host check for the launcher click-sound switch. No audio device. */
#include "tsuchi.h"

#include <stdio.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    CHECK(ui_sound_on(1)==1);
    CHECK(ui_sound_on(0)==0);
    CHECK(ui_sound_on(2)==0);
    CHECK(ui_sound_on(-1)==0);

    sysconf_load(argv[1]);
    CHECK(sysconf_get(SC_UI_SOUND)==1);
    sysconf_set(SC_UI_SOUND,0);
    CHECK(sysconf_save(argv[1])==0);
    sysconf_load(argv[1]);
    CHECK(sysconf_get(SC_UI_SOUND)==0);
    CHECK(ui_sound_on(sysconf_get(SC_UI_SOUND))==0);
    CHECK(sysconf_key("ui_sound")==SC_UI_SOUND);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("uisound ok\n");
    return 0;
}
