/* Host-side check for src/metadata.c: gamelist.xml, sidecar text, local shots. */
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(c) do { if(!(c)){ fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c); failures++; } } while(0)
static void mk(const char *p){ char c[600]; snprintf(c,sizeof(c),"mkdir -p '%s'",p); if(system(c)){} }
static void wr(const char *p,const char *s){ FILE*f=fopen(p,"wb"); if(f){ fputs(s,f); fclose(f); } }

int main(int argc,char**argv){
    if(argc<2){ fprintf(stderr,"usage: %s <tmpdir>\n",argv[0]); return 2; }
    char d[600],rom[700],p[800];
    snprintf(d,sizeof(d),"%s/Roms/FC",argv[1]);
    mk(d);
    snprintf(p,sizeof(p),"%s/media/screenshots",d); mk(p);
    snprintf(p,sizeof(p),"%s/media/video",d); mk(p);
    snprintf(p,sizeof(p),"%s/Imgs",d); mk(p);
    snprintf(rom,sizeof(rom),"%s/001 C 超级马里奥.nes",d); wr(rom,"x");
    snprintf(p,sizeof(p),"%s/media/screenshots/001 C 超级马里奥.png",d); wr(p,"png");
    snprintf(p,sizeof(p),"%s/media/video/001 C 超级马里奥.mp4",d); wr(p,"mp4");
    snprintf(p,sizeof(p),"%s/gamelist.xml",d);
    wr(p,
       "<?xml version=\"1.0\"?>\n<gameList>\n"
       "<game><path>./000 C 别的.nes</path><desc>wrong</desc></game>\n"
       "<game>\n<path>./001 C 超级马里奥.nes</path>\n<name>Super Mario</name>\n"
       "<desc>水管工 &amp; 蘑菇王国</desc>\n<genre>Platform</genre>\n"
       "<developer>Nintendo</developer>\n<publisher>Nintendo</publisher>\n"
       "<releasedate>19850913T000000</releasedate>\n<rating>0.9</rating>\n"
       "<players>1-2</players>\n<image>./media/screenshots/001 C 超级马里奥.png</image>\n"
       "<video>./media/video/001 C 超级马里奥.mp4</video>\n</game>\n</gameList>\n");
    snprintf(rom,sizeof(rom),"%s/002 C 魂斗罗.nes",d); wr(rom,"x");
    snprintf(p,sizeof(p),"%s/002 C 魂斗罗.txt",d); wr(p,"二打一。\n");
    snprintf(p,sizeof(p),"%s/media/videos",d); mk(p);
    snprintf(p,sizeof(p),"%s/media/videos/002 C 魂斗罗.mp4",d); wr(p,"mp4");
    snprintf(rom,sizeof(rom),"%s/003 C 无简介.nes",d); wr(rom,"x");
    snprintf(p,sizeof(p),"%s/Imgs/003 C 无简介.png",d); wr(p,"png");
    snprintf(rom,sizeof(rom),"%s/004 C 什么都没有.nes",d); wr(rom,"x");

    GameMeta m;

    snprintf(rom,sizeof(rom),"%s/001 C 超级马里奥.nes",d);
    CHECK(meta_load(rom,&m)==1);
    CHECK(m.has_desc && strstr(m.desc,"水管工") && strstr(m.desc,"蘑菇王国"));
    CHECK(!strcmp(m.genre,"Platform") && !strcmp(m.developer,"Nintendo"));
    CHECK(!strcmp(m.release,"19850913T000000") && !strcmp(m.players,"1-2"));
    CHECK(m.has_image && access(m.image,R_OK)==0 && strstr(m.image,"media/screenshots"));
    CHECK(m.has_video && access(m.video,R_OK)==0);

    snprintf(rom,sizeof(rom),"%s/002 C 魂斗罗.nes",d);
    CHECK(meta_load(rom,&m)==1);
    CHECK(m.has_desc && strstr(m.desc,"二打一"));
    CHECK(!m.has_image);
    CHECK(m.has_video && strstr(m.video,"media/videos/002"));

    /* a streaming URL from the scraper is kept even though no file exists */
    snprintf(rom,sizeof(rom),"%s/005 C 在线视频.nes",d); wr(rom,"x");
    snprintf(p,sizeof(p),"%s/gamelist.xml",d);
    {
        FILE*g=fopen(p,"ab");
        if(g){ fputs("<game><path>./005 C 在线视频.nes</path><name>Online</name>"
                     "<video>https://example.com/clip.mp4</video></game>\n",g); fclose(g); }
    }
    CHECK(meta_load(rom,&m)==1);
    CHECK(m.has_video && !strcmp(m.video,"https://example.com/clip.mp4"));

    snprintf(rom,sizeof(rom),"%s/003 C 无简介.nes",d);
    CHECK(meta_load(rom,&m)==1);
    CHECK(!m.has_desc);
    CHECK(m.has_image && strstr(m.image,"/Imgs/"));

    snprintf(rom,sizeof(rom),"%s/004 C 什么都没有.nes",d);
    CHECK(meta_load(rom,&m)==0);
    CHECK(!m.has_desc && !m.has_image && !m.has_video);

    if(failures){ fprintf(stderr,"%d metadata check(s) failed\n",failures); return 1; }
    printf("metadata: gamelist, entities, sidecar, Imgs, empty OK\n");
    return 0;
}
