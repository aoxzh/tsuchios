/* Host-side HTTP check for src/webdash.c. Loopback only. */
#include "tsuchi.h"
#include "paths.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static int http(int port,const char *method,const char *path,char *out,int cap){
    int fd=socket(AF_INET,SOCK_STREAM,0);
    if(fd<0) return -1;
    struct sockaddr_in a; memset(&a,0,sizeof(a));
    a.sin_family=AF_INET; a.sin_port=htons((uint16_t)port);
    inet_pton(AF_INET,"127.0.0.1",&a.sin_addr);
    if(connect(fd,(struct sockaddr*)&a,sizeof(a))!=0){ close(fd); return -1; }
    char req[256];
    int n=snprintf(req,sizeof(req),"%s %s HTTP/1.0\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n",method,path);
    if(send(fd,req,(size_t)n,0)<0){ close(fd); return -1; }
    int o=0;
    while(o<cap-1){
        ssize_t g=recv(fd,out+o,(size_t)(cap-1-o),0);
        if(g<=0) break;
        o+=(int)g;
    }
    out[o]=0;
    close(fd);
    return o;
}

int main(int argc,char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n",argv[0]); return 2; }
    char cfg[400], state[400], path[768], cache[768], roms[400];
    snprintf(cfg,sizeof(cfg),"%s/cfg",argv[1]);
    snprintf(state,sizeof(state),"%s/state",argv[1]);
    if(mkdir(cfg,0755)&&access(cfg,F_OK)!=0){ perror(cfg); return 2; }
    FILE *f=fopen(state,"w");
    if(!f){ perror(state); return 2; }
    fputs("{\"screen\":\"home\",\"game\":\"Mario\"}\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/history.txt",cfg);
    f=fopen(path,"w"); fputs("/rom/a.nes\n/rom/b.gba\n",f); fclose(f);
    snprintf(path,sizeof(path),"%s/collections.txt",cfg);
    f=fopen(path,"w"); fputs("[通勤]\n/rom/a.nes\n",f); fclose(f);
    snprintf(path,sizeof(path),"%s/playtime.txt",cfg);
    f=fopen(path,"w");
    fputs("10\t1\t/rom/short.gba\n",f);
    fputs("90\t3\t/rom/long.gba\n",f);
    fputs("not a row\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/fav.txt",cfg);
    f=fopen(path,"w");
    fputs("/rom/star.gba\n/rom/moon.nes\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/hidden.txt",cfg);
    f=fopen(path,"w");
    fputs("/rom/secret.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-scale.txt",cfg);
    f=fopen(path,"w");
    fputs("1\t/rom/Zelda.gba\n0\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-mute.txt",cfg);
    f=fopen(path,"w");
    fputs("1\t/rom/Zelda.gba\n0\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-smooth.txt",cfg);
    f=fopen(path,"w");
    fputs("1\t/rom/Zelda.gba\n0\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-rewind.txt",cfg);
    f=fopen(path,"w");
    fputs("1\t/rom/Zelda.gba\n0\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-ffwd.txt",cfg);
    f=fopen(path,"w");
    fputs("3\t/rom/Zelda.gba\n0\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-vol.txt",cfg);
    f=fopen(path,"w");
    fputs("-6\t/rom/Zelda.gba\n0\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-aspect.txt",cfg);
    f=fopen(path,"w");
    fputs("1\t/rom/Zelda.gba\n22\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-rotate.txt",cfg);
    f=fopen(path,"w");
    fputs("1\t/rom/Zelda.gba\n3\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-ahead.txt",cfg);
    f=fopen(path,"w");
    fputs("2\t/rom/Zelda.gba\n0\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-delay.txt",cfg);
    f=fopen(path,"w");
    fputs("6\t/rom/Zelda.gba\n0\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-asave.txt",cfg);
    f=fopen(path,"w");
    fputs("2\t/rom/Zelda.gba\n0\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-crop.txt",cfg);
    f=fopen(path,"w");
    fputs("1\t/rom/Zelda.gba\n0\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-latency.txt",cfg);
    f=fopen(path,"w");
    fputs("64\t/rom/Zelda.gba\n128\t/rom/other.gba\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/system.conf",cfg);
    f=fopen(path,"w");
    fputs("hour12=1\nlow_bat=10\nui_sound=0\nshow_file=1\nconfirm_launch=1\n",f);
    fclose(f);
    snprintf(path,sizeof(path),"%s/game-cores.txt",cfg);
    f=fopen(path,"w");
    fputs("gambatte\t/rom/a.gba\n../evil\t/rom/b.gba\nmgba\t/rom/../secret.gba\n",f);
    fclose(f);
    snprintf(cache,sizeof(cache),"%s/index.cache",cfg);
    f=fopen(cache,"w"); fputs("x\n",f); fclose(f);
    snprintf(roms,sizeof(roms),"%s/Roms",argv[1]);
    mkdir(roms,0755);
    snprintf(path,sizeof(path),"%s/GBA",roms); mkdir(path,0755);
    snprintf(path,sizeof(path),"%s/GBA/Zelda.gba",roms);
    f=fopen(path,"w"); fputs("rom\n",f); fclose(f);
    snprintf(path,sizeof(path),"%s/GBA/notes.txt",roms);
    f=fopen(path,"w"); fputs("readme\n",f); fclose(f);
    snprintf(path,sizeof(path),"%s/GBA/notes.ips",roms);
    f=fopen(path,"w"); fputs("no\n",f); fclose(f);
    snprintf(path,sizeof(path),"%s/GBA/Zelda.ips",roms);
    f=fopen(path,"w"); fputs("x\n",f); fclose(f);
    snprintf(path,sizeof(path),"%s/GBA/Zelda.cht",roms);
    f=fopen(path,"w"); fputs("SECRETCODE\n",f); fclose(f);
    snprintf(path,sizeof(path),"%s/GBA/notes.cht",roms);
    f=fopen(path,"w"); fputs("SECRETCODE\n",f); fclose(f);
    snprintf(path,sizeof(path),"%s/GBA/Zelda (USA).gba",roms);
    f=fopen(path,"w"); fputs("rom\n",f); fclose(f);
    snprintf(path,sizeof(path),"%s/GBA/set.m3u",roms);
    f=fopen(path,"w"); fputs("Zelda.gba\ngone.chd\n",f); fclose(f);
    snprintf(path,sizeof(path),"%s/GBA/Imgs",roms); mkdir(path,0755);
    snprintf(path,sizeof(path),"%s/GBA/Imgs/Zelda.png",roms);
    f=fopen(path,"w"); fputs("png",f); fclose(f);
    setenv("TSUCHI_ROMS",roms,1);

    char st[4096];
    CHECK(webdash_status(cfg,state,st,sizeof(st))>0);
    CHECK(strstr(st,"\"scan_cache\":true")!=NULL);
    CHECK(strstr(st,"\"history\":true")!=NULL);
    CHECK(strstr(st,"/rom/a.nes")!=NULL);
    CHECK(strstr(st,"通勤")!=NULL);
    CHECK(strstr(st,"home")!=NULL);
    CHECK(strstr(st,"\"played\"")!=NULL);
    CHECK(strstr(st,"long.gba")!=NULL);
    {
        const char *lg=strstr(st,"long.gba");
        const char *sg=strstr(st,"short.gba");
        CHECK(lg&&sg&&lg<sg);
    }
    CHECK(strstr(st,"star.gba")!=NULL);
    CHECK(strstr(st,"moon.nes")!=NULL);
    CHECK(strstr(st,"secret.gba")!=NULL);

    char saves[400];
    snprintf(saves,sizeof(saves),"%s/Saves",argv[1]);
    mkdir(saves,0755);
    snprintf(path,sizeof(path),"%s/Zelda.state2",saves);
    f=fopen(path,"w"); fputs("sav",f); fclose(f);
    snprintf(path,sizeof(path),"%s/Zelda.state2.png",saves);
    f=fopen(path,"w"); fputs("png",f); fclose(f);
    snprintf(path,sizeof(path),"%s/Other.state",saves);
    f=fopen(path,"w"); fputs("no",f); fclose(f);
    setenv("TSUCHI_SAVES",saves,1);
    char biosd[400];
    snprintf(biosd,sizeof(biosd),"%s/bios",argv[1]);
    mkdir(biosd,0755);
    snprintf(path,sizeof(path),"%s/scph5501.bin",biosd);
    f=fopen(path,"w"); fputs("x",f); fclose(f);
    setenv("TSUCHI_BIOS",biosd,1);
    char shotsd[400];
    snprintf(shotsd,sizeof(shotsd),"%s/shots",argv[1]);
    mkdir(shotsd,0755);
    snprintf(path,sizeof(path),"%s/shot.png",shotsd);
    f=fopen(path,"w"); fputs("png",f); fclose(f);
    snprintf(path,sizeof(path),"%s/readme.txt",shotsd);
    f=fopen(path,"w"); fputs("no",f); fclose(f);
    setenv("TSUCHI_SHOTS",shotsd,1);
    setenv("TSUCHI_TZ","Asia/Tokyo",1);

    int port=18766;
    pid_t srv=fork();
    if(srv==0){ _exit(webdash_serve(cfg,state,port,8)); }
    usleep(300000);
    char out[8192];
    CHECK(http(port,"GET","/api/status",out,sizeof(out))>0);
    CHECK(strstr(out,"200 OK")!=NULL);
    CHECK(strstr(out,"\"scan_cache\":true")!=NULL);
    CHECK(strstr(out,"\"hour12\":true")!=NULL);
    CHECK(strstr(out,"AM")!=NULL||strstr(out,"PM")!=NULL);
    CHECK(strstr(out,"\"low_bat\":10")!=NULL);
    CHECK(strstr(out,"\"battery_low\":false")!=NULL);
    CHECK(strstr(out,"\"ui_sound\":false")!=NULL);
    CHECK(strstr(out,"\"show_file\":true")!=NULL);
    CHECK(strstr(out,"\"confirm_launch\":true")!=NULL);
    CHECK(http(port,"GET","/api/zones",out,sizeof(out))>0);
    CHECK(strstr(out,"\"id\":\"Asia/Tokyo\"")!=NULL);
    CHECK(strstr(out,"\"current\":3")!=NULL);
    CHECK(strstr(out,"东京")!=NULL);
    CHECK(http(port,"GET","/",out,sizeof(out))>0);
    CHECK(strstr(out,"No password")!=NULL);
    CHECK(strstr(out,"/api/task/")!=NULL);
    CHECK(http(port,"POST","/api/task/rescan",out,sizeof(out))>0);
    CHECK(strstr(out,"403")!=NULL);
    CHECK(http(port,"POST","/api/task/clear-history",out,sizeof(out))>0);
    CHECK(strstr(out,"403")!=NULL);
    snprintf(path,sizeof(path),"%s/history.txt",cfg);
    CHECK(access(path,F_OK)==0);
    CHECK(http(port,"POST","/api/task/space",out,sizeof(out))>0);
    CHECK(strstr(out,"200 OK")!=NULL);
    CHECK(strstr(out,"可用空间")!=NULL);
    CHECK(strstr(out,"扫描缓存")!=NULL);
    CHECK(access(cache,F_OK)==0);
    CHECK(http(port,"POST","/api/task/clear-scan",out,sizeof(out))>0);
    CHECK(strstr(out,"200 OK")!=NULL);
    CHECK(strstr(out,"\"ok\":true")!=NULL);
    CHECK(access(cache,F_OK)!=0);
    CHECK(http(port,"GET","/api/saves?stem=Zelda",out,sizeof(out))>0);
    CHECK(strstr(out,"\"slot\":2")!=NULL);
    CHECK(strstr(out,"\"png\":true")!=NULL);
    CHECK(strstr(out,"Other")==NULL);
    CHECK(http(port,"GET","/api/saves?stem=../Zelda",out,sizeof(out))>0);
    CHECK(strstr(out,"400")!=NULL);
    CHECK(http(port,"GET","/api/dupes",out,sizeof(out))>0);
    CHECK(strstr(out,"\"key\":\"zelda\"")!=NULL);
    CHECK(strstr(out,"Zelda (USA).gba")!=NULL);
    CHECK(http(port,"GET","/api/missing",out,sizeof(out))>0);
    CHECK(strstr(out,"gone.chd")!=NULL);
    CHECK(strstr(out,"\"missing\":\"Zelda.gba\"")==NULL);
    CHECK(http(port,"GET","/api/tracks?path=GBA/set.m3u",out,sizeof(out))>0);
    CHECK(strstr(out,"\"name\":\"Zelda.gba\"")!=NULL);
    CHECK(strstr(out,"\"present\":true")!=NULL);
    CHECK(strstr(out,"\"name\":\"gone.chd\"")!=NULL);
    CHECK(strstr(out,"\"present\":false")!=NULL);
    CHECK(http(port,"GET","/api/tracks?path=../set.m3u",out,sizeof(out))>0);
    CHECK(strstr(out,"400")!=NULL);
    CHECK(http(port,"GET","/api/geometry?w=1280&h=720",out,sizeof(out))>0);
    CHECK(strstr(out,"\"draw_w\":720")!=NULL);
    CHECK(strstr(out,"\"ox\":280")!=NULL);
    CHECK(http(port,"GET","/api/geometry?w=0&h=720",out,sizeof(out))>0);
    CHECK(strstr(out,"400")!=NULL);
    CHECK(http(port,"GET","/api/iscale?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":1")!=NULL);
    CHECK(http(port,"GET","/api/iscale?rom=/rom/other.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":0")!=NULL);
    CHECK(http(port,"GET","/api/iscale?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":null")!=NULL);
    CHECK(http(port,"GET","/api/iscale",out,sizeof(out))>0);
    CHECK(strstr(out,"400")!=NULL);
    CHECK(http(port,"GET","/api/amute?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":1")!=NULL);
    CHECK(http(port,"GET","/api/amute?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":null")!=NULL);
    CHECK(http(port,"GET","/api/vsmooth?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":1")!=NULL);
    CHECK(http(port,"GET","/api/vsmooth?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":null")!=NULL);
    CHECK(http(port,"GET","/api/rewind?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":1")!=NULL);
    CHECK(http(port,"GET","/api/rewind?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":null")!=NULL);
    CHECK(http(port,"GET","/api/ffwd?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":3")!=NULL);
    CHECK(http(port,"GET","/api/ffwd?rom=/rom/other.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":0")!=NULL);
    CHECK(http(port,"GET","/api/ffwd?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":null")!=NULL);
    CHECK(http(port,"GET","/api/gvol?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"db\":-6")!=NULL);
    CHECK(http(port,"GET","/api/gvol?rom=/rom/other.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"db\":0")!=NULL);
    CHECK(http(port,"GET","/api/gvol?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"db\":null")!=NULL);
    CHECK(http(port,"GET","/api/aspect?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":1")!=NULL);
    CHECK(strstr(out,"\"mode\":22")==NULL);
    CHECK(http(port,"GET","/api/aspect?rom=/rom/other.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":22")!=NULL);
    CHECK(http(port,"GET","/api/aspect?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":null")!=NULL);
    CHECK(http(port,"GET","/api/rotate?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":1")!=NULL);
    CHECK(strstr(out,"\"mode\":3")==NULL);
    CHECK(http(port,"GET","/api/rotate?rom=/rom/other.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":3")!=NULL);
    CHECK(http(port,"GET","/api/rotate?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":null")!=NULL);
    CHECK(http(port,"GET","/api/ahead?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":2")!=NULL);
    CHECK(strstr(out,"\"mode\":0")==NULL);
    CHECK(http(port,"GET","/api/ahead?rom=/rom/other.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":0")!=NULL);
    CHECK(http(port,"GET","/api/ahead?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":null")!=NULL);
    CHECK(http(port,"GET","/api/fdelay?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":6")!=NULL);
    CHECK(strstr(out,"\"mode\":0")==NULL);
    CHECK(http(port,"GET","/api/fdelay?rom=/rom/other.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":0")!=NULL);
    CHECK(http(port,"GET","/api/fdelay?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":null")!=NULL);
    CHECK(http(port,"GET","/api/asave?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":2")!=NULL);
    CHECK(strstr(out,"\"mode\":0")==NULL);
    CHECK(http(port,"GET","/api/asave?rom=/rom/other.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":0")!=NULL);
    CHECK(http(port,"GET","/api/asave?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":null")!=NULL);
    CHECK(http(port,"GET","/api/crop?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":1")!=NULL);
    CHECK(strstr(out,"\"mode\":0")==NULL);
    CHECK(http(port,"GET","/api/crop?rom=/rom/other.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":0")!=NULL);
    CHECK(http(port,"GET","/api/crop?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":null")!=NULL);
    CHECK(http(port,"GET","/api/latency?rom=/rom/Zelda.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":64")!=NULL);
    CHECK(strstr(out,"\"mode\":128")==NULL);
    CHECK(http(port,"GET","/api/latency?rom=/rom/other.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":128")!=NULL);
    CHECK(http(port,"GET","/api/latency?rom=/rom/missing.gba",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mode\":null")!=NULL);
    CHECK(http(port,"GET","/api/bios",out,sizeof(out))>0);
    CHECK(strstr(out,"\"id\":\"PS\"")!=NULL);
    CHECK(strstr(out,"\"status\":\"ok\"")!=NULL);
    CHECK(strstr(out,"\"id\":\"NDS\"")!=NULL);
    CHECK(strstr(out,"\"file\":\"bios7.bin\"")!=NULL);
    CHECK(http(port,"GET","/api/sidecar",out,sizeof(out))>0);
    CHECK(strstr(out,"Zelda (USA).gba")!=NULL);
    CHECK(strstr(out,"set.m3u")!=NULL);
    CHECK(strstr(out,"Zelda.gba")==NULL);
    CHECK(strstr(out,"notes.txt")==NULL);
    CHECK(http(port,"GET","/api/added",out,sizeof(out))>0);
    CHECK(strstr(out,"\"mtime\":")!=NULL);
    CHECK(strstr(out,"Zelda.gba")!=NULL);
    CHECK(strstr(out,"notes.txt")==NULL);
    CHECK(http(port,"GET","/api/overrides",out,sizeof(out))>0);
    CHECK(strstr(out,"\"core\":\"gambatte\"")!=NULL);
    CHECK(strstr(out,"/rom/a.gba")!=NULL);
    CHECK(strstr(out,"evil")==NULL);
    CHECK(strstr(out,"secret")==NULL);
    CHECK(http(port,"GET","/api/patches",out,sizeof(out))>0);
    CHECK(strstr(out,"\"kind\":\"ips\"")!=NULL);
    CHECK(strstr(out,"Zelda.gba")!=NULL);
    CHECK(strstr(out,"notes.txt")==NULL);
    CHECK(http(port,"GET","/api/cheats",out,sizeof(out))>0);
    CHECK(strstr(out,"Zelda.gba")!=NULL);
    CHECK(strstr(out,"SECRETCODE")==NULL);
    CHECK(strstr(out,"notes.txt")==NULL);
    CHECK(http(port,"GET","/api/shots",out,sizeof(out))>0);
    CHECK(strstr(out,"\"name\":\"shot.png\"")!=NULL);
    CHECK(strstr(out,"readme.txt")==NULL);
    CHECK(http(port,"GET","/api/counts",out,sizeof(out))>0);
    CHECK(strstr(out,"\"system\":\"GBA\"")!=NULL);
    CHECK(strstr(out,"\"count\":3")!=NULL);
    CHECK(http(port,"GET","/api/library",out,sizeof(out))>0);
    CHECK(strstr(out,"\"GBA\"")!=NULL);
    CHECK(http(port,"GET","/api/library?path=GBA",out,sizeof(out))>0);
    CHECK(strstr(out,"Zelda.gba")!=NULL);
    CHECK(strstr(out,"\"rom\":true")!=NULL);
    CHECK(strstr(out,"notes.txt")!=NULL);
    CHECK(strstr(out,"\"rom\":false")!=NULL);
    CHECK(http(port,"GET","/api/library?path=GBA&q=zelda",out,sizeof(out))>0);
    CHECK(strstr(out,"Zelda.gba")!=NULL);
    CHECK(strstr(out,"notes.txt")==NULL);
    CHECK(http(port,"GET","/api/library?path=GBA&q=notes",out,sizeof(out))>0);
    CHECK(strstr(out,"notes.txt")!=NULL);
    CHECK(strstr(out,"Zelda.gba")==NULL);
    CHECK(http(port,"GET","/api/library?path=GBA/..",out,sizeof(out))>0);
    CHECK(strstr(out,"400")!=NULL);
    CHECK(http(port,"GET","/library?path=GBA",out,sizeof(out))>0);
    CHECK(strstr(out,"Zelda.gba")!=NULL);
    CHECK(strstr(out,"does not start games")!=NULL);
    CHECK(strstr(out,"not a game")!=NULL);
    CHECK(http(port,"GET","/library?path=GBA&q=zelda",out,sizeof(out))>0);
    CHECK(strstr(out,"Zelda.gba")!=NULL);
    CHECK(strstr(out,"notes.txt")==NULL);
    snprintf(path,sizeof(path),"%s/history.txt",cfg);
    CHECK(access(path,F_OK)==0);

    kill(srv,SIGTERM);
    waitpid(srv,NULL,0);
    unlink(TS_WEB_PID);

    if(failures){
        fprintf(stderr,"%d checks failed\n",failures);
        return 1;
    }
    printf("webdash ok\n");
    return 0;
}
