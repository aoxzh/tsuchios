/* Host-side check for src/themepack.c (zip import + store list). */
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(c) do { if(!(c)){ fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c); failures++; } } while(0)
static int isfile(const char*p){ struct stat st; return stat(p,&st)==0&&S_ISREG(st.st_mode); }

int main(int argc,char**argv){
    if(argc<7){ fprintf(stderr,"usage: %s themes_dir root.zip folder.zip bad.zip evil.zip link.zip\n",argv[0]); return 2; }
    char out[128]; out[0]=0;
    char p[800];

    CHECK(theme_import_zip(argv[2],argv[1],out,sizeof(out))==0);
    snprintf(p,sizeof(p),"%s/%s/theme.txt",argv[1],out); CHECK(isfile(p));
    snprintf(p,sizeof(p),"%s/%s/bg.png",argv[1],out); CHECK(isfile(p));

    CHECK(theme_import_zip(argv[3],argv[1],out,sizeof(out))==0);
    CHECK(!strcmp(out,"folder"));
    snprintf(p,sizeof(p),"%s/folder/theme.txt",argv[1]); CHECK(isfile(p));

    CHECK(theme_import_zip(argv[4],argv[1],out,sizeof(out))!=0);
    CHECK(theme_import_zip(argv[5],argv[1],out,sizeof(out))!=0);
    CHECK(theme_import_zip(argv[6],argv[1],out,sizeof(out))!=0);

    char store[700]; snprintf(store,sizeof(store),"%s/store.txt",argv[1]);
    FILE*f=fopen(store,"w");
    if(f){
        fputs("# comment\nGood|https://example.com/a.zip\nBad|file:///etc/passwd\nNoSep\n",f);
        fclose(f);
    }
    ThemeStoreEntry e[4];
    CHECK(theme_store_load(store,e,4)==1);
    CHECK(!strcmp(e[0].name,"Good")&&!strcmp(e[0].url,"https://example.com/a.zip"));

    /* online catalog: JSON index parse + cache load + unsafe URL filter */
    const char*cat =
        "{\"themes\":["
        "{\"name\":\"Neon Nights\",\"author\":\"kim\",\"version\":\"1.2\","
        "\"description\":\"pink \\\"glow\\\" \\\\\\\\\",\"url\":\"https://example.com/neon.zip\"},"
        "{\"name\":\"\",\"url\":\"https://example.com/bare.zip\"},"
        "{\"name\":\"Evil\",\"url\":\"file:///etc/passwd\"}"
        "]}";
    ThemeCatalogEntry ce[8];
    CHECK(theme_catalog_parse(cat,ce,8)==2);
    CHECK(!strcmp(ce[0].name,"Neon Nights")&&!strcmp(ce[0].author,"kim"));
    CHECK(!strcmp(ce[0].version,"1.2")&&strstr(ce[0].desc,"glow"));
    CHECK(!strcmp(ce[1].name,"bare")); /* name derived from URL stem */
    char cache[700]; snprintf(cache,sizeof(cache),"%s/theme-catalog.json",argv[1]);
    f=fopen(cache,"w"); if(f){ fputs(cat,f); fclose(f); }
    CHECK(theme_catalog_load(cache,ce,8)==2);
    CHECK(theme_catalog_fetch("file:///etc/passwd",cache,out,sizeof(out))!=0);
    unlink(cache);

    /* fake curl: fetch the index into the cache file */
    const char*cu=getenv("TSUCHI_CATALOG_URL");
    if(cu&&*cu){
        char msg[160];
        CHECK(theme_catalog_fetch(cu,cache,msg,sizeof(msg))==0);
        CHECK(!strcmp(msg,"主题目录已更新"));
        CHECK(isfile(cache));
        CHECK(theme_catalog_load(cache,ce,8)==2);
        unlink(cache);
    }

    if(failures){ fprintf(stderr,"%d themepack check(s) failed\n",failures); return 1; }
    printf("themepack: root/folder import, bad/evil reject, store + catalog OK\n");
    return 0;
}
