/* Host checks for src/browse.c. No display or device. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static char got[8][480];
static int ngot;
static int keep_gba(const char *name, void *ctx){
    (void)ctx;
    return strstr(name,".gba")||strstr(name,".nes");
}
static void take(const char *path, void *ctx){
    (void)ctx;
    if(ngot<8) snprintf(got[ngot++],480,"%s",path);
}

static void touch(const char *path){
    FILE *f=fopen(path,"w");
    if(!f){ perror(path); return; }
    fputs("x\n",f); fclose(f);
}

int main(int argc,char **argv){
    if(argc<2){ fprintf(stderr,"usage: %s <dir>\n",argv[0]); return 2; }
    char root[512];
    snprintf(root,sizeof(root),"%s/Roms",argv[1]);
    mkdir(root,0755);
    char p[700];
    snprintf(p,sizeof(p),"%s/GBA",root); mkdir(p,0755);
    snprintf(p,sizeof(p),"%s/GBA/disc",root); mkdir(p,0755);
    snprintf(p,sizeof(p),"%s/FC",root); mkdir(p,0755);
    snprintf(p,sizeof(p),"%s/APPS",root); mkdir(p,0755);
    snprintf(p,sizeof(p),"%s/GBA/Zelda.gba",root); touch(p);
    snprintf(p,sizeof(p),"%s/GBA/alpha.gba",root); touch(p);
    snprintf(p,sizeof(p),"%s/GBA/disc/d1.gba",root); touch(p);
    snprintf(p,sizeof(p),"%s/FC/a.nes",root); touch(p);
    snprintf(p,sizeof(p),"%s/APPS/tool.sh",root); touch(p);

    const char *roots[]={root,"/no/such/roms"};
    BrowseEnt ent[16];
    int trunc=0;
    int n=browse_list(roots,2,"",ent,16,&trunc);
    CHECK(n==2);
    CHECK(trunc==0);
    CHECK(ent[0].is_dir&&ent[1].is_dir);
    CHECK(!strcmp(ent[0].name,"FC"));
    CHECK(!strcmp(ent[1].name,"GBA"));

    n=browse_list(roots,2,"GBA",ent,16,&trunc);
    CHECK(n==3);
    CHECK(ent[0].is_dir&&!strcmp(ent[0].name,"disc"));
    CHECK(!ent[1].is_dir&&!strcmp(ent[1].name,"alpha.gba"));
    CHECK(!strcmp(ent[2].name,"Zelda.gba"));

    n=browse_list(roots,2,"GBA/disc",ent,16,&trunc);
    CHECK(n==1&&!strcmp(ent[0].name,"d1.gba"));
    CHECK(browse_list(roots,2,"GBA/../FC",ent,16,&trunc)<0);
    CHECK(browse_list(roots,2,"/GBA",ent,16,&trunc)<0);

    BrowseEnt one[1];
    n=browse_list(roots,2,"GBA",one,1,&trunc);
    CHECK(n==1&&trunc==1);

    char full[768];
    CHECK(browse_resolve(roots,2,"GBA","Zelda.gba",full,sizeof(full))==0);
    CHECK(strstr(full,"/GBA/Zelda.gba")!=NULL);
    CHECK(browse_resolve(roots,2,"GBA","nope.gba",full,sizeof(full))!=0);
    CHECK(browse_resolve(roots,2,"GBA","../FC",full,sizeof(full))!=0);

    char id[32];
    snprintf(full,sizeof(full),"%s/GBA/disc/d1.gba",root);
    CHECK(browse_system_id(roots,2,full,id,sizeof(id))==0);
    CHECK(!strcmp(id,"GBA"));
    snprintf(full,sizeof(full),"%s/FC/a.nes",root);
    CHECK(browse_system_id(roots,2,full,id,sizeof(id))==0);
    CHECK(!strcmp(id,"FC"));
    CHECK(browse_system_id(roots,2,"/tmp/not-a-rom.gba",id,sizeof(id))!=0);
    snprintf(p,sizeof(p),"%s/GBA/notes.txt",root); touch(p);
    snprintf(p,sizeof(p),"%s/GBA/Imgs",root); mkdir(p,0755);
    snprintf(p,sizeof(p),"%s/GBA/Imgs/cover.gba",root); touch(p);
    char listp[700];
    snprintf(listp,sizeof(listp),"%s/../games.txt",root);
    FILE *gf=fopen(listp,"w");
    CHECK(gf!=NULL);
    int ng=games_list(roots,2,0,gf);
    fclose(gf);
    CHECK(ng==3); /* alpha, zelda, a.nes; not the disc, notes, APPS, or Imgs */
    gf=fopen(listp,"r");
    CHECK(gf!=NULL);
    char body[2048]; size_t gotn=fread(body,1,sizeof(body)-1,gf); body[gotn]=0; fclose(gf);
    CHECK(strstr(body,"alpha.gba")!=NULL);
    CHECK(strstr(body,"d1.gba")==NULL);
    CHECK(strstr(body,"notes.txt")==NULL);
    CHECK(strstr(body,"APPS")==NULL);
    CHECK(strstr(body,"cover.gba")==NULL);
    gf=fopen(listp,"w");
    CHECK(gf!=NULL);
    ng=games_list(roots,2,2,gf);
    fclose(gf);
    CHECK(ng==4);
    gf=fopen(listp,"r");
    CHECK(gf!=NULL);
    gotn=fread(body,1,sizeof(body)-1,gf); body[gotn]=0; fclose(gf);
    CHECK(strstr(body,"disc/d1.gba")!=NULL);
    CHECK(strstr(body,"notes.txt")==NULL);
    CHECK(strstr(body,"cover.gba")==NULL);
    CHECK(strstr(body,"tool.sh")==NULL);
    CHECK(rom_name_ok("Zelda.gba")==1);
    CHECK(rom_name_ok("GBA/disc/d1.gba")==1);
    CHECK(rom_name_ok("notes.txt")==0);
    CHECK(rom_name_ok("")==0);

    ngot=0;
    CHECK(dir_walk(root,0,keep_gba,take,NULL)==0); /* Roms root has no rom files */
    char gba[700];
    snprintf(gba,sizeof(gba),"%s/GBA",root);
    ngot=0;
    CHECK(dir_walk(gba,0,keep_gba,take,NULL)==2); /* alpha + zelda, not disc/d1 */
    int saw_nested=0;
    for(int i=0;i<ngot;i++) if(strstr(got[i],"d1.gba")) saw_nested=1;
    CHECK(!saw_nested);
    ngot=0;
    CHECK(dir_walk(gba,1,keep_gba,take,NULL)==3);
    saw_nested=0;
    for(int i=0;i<ngot;i++) if(strstr(got[i],"d1.gba")) saw_nested=1;
    CHECK(saw_nested);

    if(failures){ fprintf(stderr,"%d checks failed\n",failures); return 1; }
    printf("browse ok\n");
    return 0;
}
