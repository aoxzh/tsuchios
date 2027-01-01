/* Host check for src/cheats.c. The .cht body must not appear in the report. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static int join(char *out, int cap, const char *a, const char *b){
    size_t na=strlen(a), nb=strlen(b);
    if((int)(na+1+nb+1)>cap) return -1;
    memcpy(out,a,na); out[na]='/'; memcpy(out+na+1,b,nb+1);
    return 0;
}
static void touch(const char *path, const char *body){
    FILE *f=fopen(path,"w");
    if(f){ fputs(body,f); fclose(f); }
}

int main(int argc, char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    char gba[512], sub[512], path[512];
    CHECK(join(gba,sizeof(gba),argv[1],"GBA")==0);
    CHECK(join(sub,sizeof(sub),gba,"sub")==0);
    mkdir(gba,0755); mkdir(sub,0755);
    CHECK(join(path,sizeof(path),gba,"Zelda.gba")==0); touch(path,"rom");
    CHECK(join(path,sizeof(path),gba,"Zelda.cht")==0); touch(path,"SECRETCODE");
    CHECK(join(path,sizeof(path),gba,"Link.gba")==0); touch(path,"rom");
    CHECK(join(path,sizeof(path),gba,"notes.txt")==0); touch(path,"readme");
    CHECK(join(path,sizeof(path),gba,"notes.cht")==0); touch(path,"SECRETCODE");
    CHECK(join(path,sizeof(path),sub,"Metroid.gba")==0); touch(path,"rom");
    CHECK(join(path,sizeof(path),sub,"Metroid.cht")==0); touch(path,"SECRETCODE");

    const char *roots[1]={argv[1]};
    char lines[8][240];
    int trunc=0;
    int n=cheat_scan(roots,1,lines,8,&trunc);
    CHECK(n==2);
    CHECK(trunc==0);
    int zelda=0, met=0, link=0, notes=0, secret=0;
    for(int i=0;i<n;i++){
        if(strstr(lines[i],"Zelda.gba")) zelda=1;
        if(strstr(lines[i],"Metroid.gba")) met=1;
        if(strstr(lines[i],"Link.gba")) link=1;
        if(strstr(lines[i],"notes")) notes=1;
        if(strstr(lines[i],"SECRETCODE")) secret=1;
    }
    CHECK(zelda&&met);
    CHECK(!link&&!notes&&!secret);
    CHECK(strcmp(lines[0],lines[1])<0);
    const char *bad[]={"../secret"};
    CHECK(cheat_scan(bad,1,lines,8,&trunc)<0);
    n=cheat_scan(roots,1,lines,1,&trunc);
    CHECK(n==1);
    CHECK(trunc==1);

    /* .cht parser, toggle, atomic save, and enabled counter */
    char zrom[512], zcht[512], resolved[512];
    CHECK(join(zrom,sizeof(zrom),gba,"Zelda.gba")==0);
    CHECK(join(zcht,sizeof(zcht),gba,"Zelda.cht")==0);
    touch(zcht,
        "cheats = 2\n"
        "cheat0_desc = \"Infinite Hearts\"\n"
        "cheat0_code = \"02001234:14\"\n"
        "cheat0_enable = false\n"
        "cheat1_desc = \"Max Rupees\"\n"
        "cheat1_code = \"02005678:03E7\"\n"
        "cheat1_enable = true\n");
    CHECK(cheat_path_for_rom(zrom,resolved,sizeof(resolved))==0);
    CHECK(strcmp(resolved,zcht)==0);
    CheatEntry entries[8];
    int cn=cheat_load(zcht,entries,8);
    CHECK(cn==2);
    CHECK(strcmp(entries[0].desc,"Infinite Hearts")==0);
    CHECK(entries[0].enabled==0);
    CHECK(strcmp(entries[1].desc,"Max Rupees")==0);
    CHECK(entries[1].enabled==1);
    int tot=0;
    CHECK(cheat_enabled_count(zcht,&tot)==1);
    CHECK(tot==2);
    entries[0].enabled=1;
    CHECK(cheat_save(zcht,entries,cn)==0);
    CHECK(cheat_enabled_count(zcht,&tot)==2);
    CHECK(cheat_load("../bad.cht",entries,8)<0);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("cheats ok\n");
    return 0;
}
