/* Host check for src/reset.c. A temp directory stands in for /data/tsuchi. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static void touch(const char *path, const char *body){
    FILE *f=fopen(path,"w");
    if(!f){ perror(path); failures++; return; }
    fputs(body,f);
    fclose(f);
}

int main(int argc, char **argv){
    char path[512], outside[512];
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n", argv[0]); return 2; }
    CHECK(settings_wipe(NULL)==-1);
    CHECK(settings_wipe("relative")==-1);
    CHECK(settings_wipe("/tmp/../etc")==-1);

    snprintf(path,sizeof(path),"%s/settings.bin", argv[1]); touch(path,"s");
    snprintf(path,sizeof(path),"%s/system.conf", argv[1]); touch(path,"sleep_after=1\n");
    snprintf(path,sizeof(path),"%s/retroarch-override.cfg", argv[1]); touch(path,"a\n");
    snprintf(path,sizeof(path),"%s/ssh.off", argv[1]); touch(path,"\n");
    snprintf(path,sizeof(path),"%s/scraper.conf", argv[1]); touch(path,"url=\n");
    snprintf(path,sizeof(path),"%s/save-peer.txt", argv[1]); touch(path,"10.0.0.2\n");
    snprintf(path,sizeof(path),"%s/game-mute.txt", argv[1]); touch(path,"1\trom\n");
    snprintf(path,sizeof(path),"%s/game-cores.txt", argv[1]); touch(path,"fceumm\trom\n");
    snprintf(path,sizeof(path),"%s/game.txt", argv[1]); touch(path,"keep\n");
    snprintf(path,sizeof(path),"%s/history.txt", argv[1]); touch(path,"rom\n");
    snprintf(path,sizeof(path),"%s/playtime.txt", argv[1]); touch(path,"1\t1\trom\n");
    snprintf(path,sizeof(path),"%s/fav.txt", argv[1]); touch(path,"rom\n");
    snprintf(path,sizeof(path),"%s/fav.bin", argv[1]); touch(path,"b");
    snprintf(path,sizeof(path),"%s/collections.txt", argv[1]); touch(path,"a\trom\n");
    snprintf(path,sizeof(path),"%s/hidden.txt", argv[1]); touch(path,"rom\n");
    snprintf(path,sizeof(path),"%s/wifi", argv[1]);
    CHECK(mkdir(path,0755)==0);
    snprintf(path,sizeof(path),"%s/wifi/wpa_supplicant.conf", argv[1]); touch(path,"net\n");
    snprintf(outside,sizeof(outside),"%s/../kept-outside", argv[1]);
    touch(outside,"secret\n");
    snprintf(path,sizeof(path),"%s/wifi/leak", argv[1]);
    CHECK(symlink(outside,path)==0);

    CHECK(settings_wipe(argv[1])==0);

    snprintf(path,sizeof(path),"%s/settings.bin", argv[1]); CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/system.conf", argv[1]); CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/retroarch-override.cfg", argv[1]); CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/game-mute.txt", argv[1]); CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/game-cores.txt", argv[1]); CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/scraper.conf", argv[1]); CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/save-peer.txt", argv[1]); CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/wifi", argv[1]); CHECK(access(path,F_OK)!=0);
    snprintf(path,sizeof(path),"%s/history.txt", argv[1]); CHECK(access(path,F_OK)==0);
    snprintf(path,sizeof(path),"%s/playtime.txt", argv[1]); CHECK(access(path,F_OK)==0);
    snprintf(path,sizeof(path),"%s/fav.txt", argv[1]); CHECK(access(path,F_OK)==0);
    snprintf(path,sizeof(path),"%s/fav.bin", argv[1]); CHECK(access(path,F_OK)==0);
    snprintf(path,sizeof(path),"%s/collections.txt", argv[1]); CHECK(access(path,F_OK)==0);
    snprintf(path,sizeof(path),"%s/hidden.txt", argv[1]); CHECK(access(path,F_OK)==0);
    snprintf(path,sizeof(path),"%s/game.txt", argv[1]); CHECK(access(path,F_OK)==0);
    CHECK(access(outside,F_OK)==0);
    unlink(outside);

    if(failures){ fprintf(stderr,"%d checks failed\n", failures); return 1; }
    printf("reset ok\n");
    return 0;
}
