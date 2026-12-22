/* Search visibility: hidden games and favourites-only. */
#include "tsuchi.h"

#include <stdio.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#cond); failures++; } } while(0)

int main(void){
    CHECK(search_include(0,0,0)==1);
    CHECK(search_include(0,0,1)==1);
    CHECK(search_include(1,0,1)==0);
    CHECK(search_include(1,1,1)==0);
    CHECK(search_include(0,1,0)==0);
    CHECK(search_include(0,1,1)==1);
    if(failures){ fprintf(stderr,"%d checks failed\n",failures); return 1; }
    printf("searchgate ok\n");
    return 0;
}
