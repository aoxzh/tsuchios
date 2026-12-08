/* Host check for the file-name display switch. No display. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    CHECK(strcmp(disp_name("Zelda","Zelda (USA)",0),"Zelda")==0);
    CHECK(strcmp(disp_name("Zelda","Zelda (USA)",1),"Zelda (USA)")==0);
    CHECK(strcmp(disp_name("","Zelda (USA)",0),"Zelda (USA)")==0);
    CHECK(strcmp(disp_name("Zelda","",1),"Zelda")==0);
    CHECK(strcmp(disp_name(NULL,NULL,1),"")==0);

    sysconf_load(argv[1]);
    CHECK(sysconf_get(SC_SHOW_FILE)==0);
    sysconf_set(SC_SHOW_FILE,1);
    CHECK(sysconf_save(argv[1])==0);
    sysconf_load(argv[1]);
    CHECK(sysconf_get(SC_SHOW_FILE)==1);
    CHECK(strcmp(disp_name("Zelda","Zelda (USA)",sysconf_get(SC_SHOW_FILE)),"Zelda (USA)")==0);
    CHECK(sysconf_key("show_file")==SC_SHOW_FILE);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("dispname ok\n");
    return 0;
}
