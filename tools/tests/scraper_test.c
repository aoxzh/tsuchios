/* Host-side check for src/scraper.c: JSON shapes, cache into gamelist.xml and
 * a local screenshot. TSUCHI_CURL points at the fake script from the runner. */
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(c) do { if(!(c)){ fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c); failures++; } } while(0)
static int isfile(const char*p){ struct stat st; return stat(p,&st)==0&&S_ISREG(st.st_mode); }
static int count(const char*hay,const char*needle){ int n=0; while((hay=strstr(hay,needle))){n++;hay++;} return n; }

int main(int argc,char**argv){
    if(argc<3){ fprintf(stderr,"usage: %s <romdir> <configdir>\n",argv[0]); return 2; }
    char rom[900],p[1000];
    snprintf(rom,sizeof(rom),"%s/001 C 超级马里奥.nes",argv[1]);
    FILE*f=fopen(rom,"wb"); if(f){ fputs("rom",f); fclose(f); }
    snprintf(p,sizeof(p),"%s/scraper.conf",argv[2]);
    f=fopen(p,"w");
    if(f){
        fputs("url=http://fake/api?name=%NAME%&crc=%CRC%&sys=%SYSTEM%&sid=%SYSTEMEID%\n",f);
        fputs("system.FC=3\n",f); fclose(f);
    }
    char service[64];
    CHECK(scrape_status(argv[2],service,sizeof(service))==1);
    CHECK(!strcmp(service,"自定义"));

    char msg[256];
    CHECK(scrape_game(rom,"FC",argv[2],msg,sizeof(msg))==0);
    CHECK(strstr(msg,"Flat Name")!=NULL);
    snprintf(p,sizeof(p),"%s/gamelist.xml",argv[1]);
    char *xml=NULL; long xl=0;
    f=fopen(p,"rb"); if(f){ fseek(f,0,SEEK_END); xl=ftell(f); fseek(f,0,SEEK_SET); xml=malloc((size_t)xl+1); if(xml){ fread(xml,1,(size_t)xl,f); xml[xl]=0; } fclose(f); }
    CHECK(xml&&strstr(xml,"<name>Flat Name</name>"));
    CHECK(xml&&strstr(xml,"&amp;"));
    CHECK(xml&&strstr(xml,"<image>./media/screenshots/001 C 超级马里奥.png</image>"));
    snprintf(p,sizeof(p),"%s/media/screenshots/001 C 超级马里奥.png",argv[1]);
    CHECK(isfile(p));
    GameMeta m;
    CHECK(meta_load(rom,&m)==1 && m.has_desc && m.has_image);

    /* a second scrape must not append a duplicate <game> */
    CHECK(scrape_game(rom,"FC",argv[2],msg,sizeof(msg))==0);
    if(xml){ free(xml); xml=NULL; }
    snprintf(p,sizeof(p),"%s/gamelist.xml",argv[1]);
    f=fopen(p,"rb");
    if(f){ fseek(f,0,SEEK_END); xl=ftell(f); fseek(f,0,SEEK_SET); xml=malloc((size_t)xl+1); if(xml){ fread(xml,1,(size_t)xl,f); xml[xl]=0; } fclose(f); }
    CHECK(xml&&count(xml,"<game>")==1);
    if(xml)free(xml);

    /* ScreenScraper-shaped JSON */
    const char *ss=
      "{\"response\":{\"jeu\":{"
      "\"noms\":[{\"text\":\"超级马里奥\"}],"
      "\"synopsis\":[{\"text\":\"水管工救公主\"}],"
      "\"genres\":[{\"noms\":[{\"text\":\"Platform\"}]}],"
      "\"developpeur\":{\"text\":\"Nintendo\"},\"editeur\":{\"text\":\"Nintendo\"},"
      "\"dates\":[{\"text\":\"1985\"}],\"note\":{\"text\":\"18\"},\"joueurs\":{\"text\":\"1-2\"},"
      "\"medias\":[{\"type\":\"video\",\"url\":\"http://v.mp4\"},{\"type\":\"ss\",\"url\":\"http://ss.png\"}]}}}";
    ScrapeResult r;
    CHECK(scrape_parse(ss,&r)==1);
    CHECK(!strcmp(r.name,"超级马里奥")&&!strcmp(r.desc,"水管工救公主"));
    CHECK(!strcmp(r.genre,"Platform")&&!strcmp(r.developer,"Nintendo"));
    CHECK(!strcmp(r.release,"1985")&&!strcmp(r.players,"1-2"));
    CHECK(!strcmp(r.image,"http://ss.png")&&!strcmp(r.video,"http://v.mp4"));
    CHECK(atof(r.rating)>0.85&&atof(r.rating)<0.95);

    if(failures){ fprintf(stderr,"%d scraper check(s) failed\n",failures); return 1; }
    printf("scraper: flat + ScreenScraper JSON, gamelist/screenshot cache, no duplicate OK\n");
    return 0;
}
