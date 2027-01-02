#define _GNU_SOURCE
#include "tsuchi.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/mman.h>

/* ---------------------------------------------------------------------------
 * The library is scanned from the SD card at every start. There is no
 * pre-generated game index any more: adding a ROM is enough, no host-side
 * rebuild. games.bin, when present, is only used as a *cover cache* (rom path
 * -> offset into covers.pack).
 * ------------------------------------------------------------------------- */

typedef struct { const char *id, *name, *icon, *core; int ltype; } SysDef;

static const SysDef SYS_TABLE[] = {
    {"FC","红白机","FC.png","fceumm_libretro.so",0},
    {"SFC","超任","SFC.png","snes9x2005_plus_libretro.so",0},
    {"GBA","GBA","GBA.png","mgba_libretro.so",0},
    {"MD","世嘉MD","MD.png","genesis_plus_gx_libretro.so",0},
    {"PS","PlayStation","PS.png","pcsx_rearmed_libretro.so",0},
    {"GBC","GBC","GBC.png","gambatte_libretro.so",0},
    {"GB","Game Boy","GB.png","gambatte_libretro.so",0},
    {"NDS","NDS","NDS.png","drastic",1},
    {"PSP","PSP","PSP.png","PPSSPPSDL",2},
    {"NEOGEO","NeoGeo","NEOGEO.png","fbalpha2012_libretro.so",0},
    {"CPS1","CPS1","CPS1.png","fbalpha2012_libretro.so",0},
    {"CPS2","CPS2","CPS2.png","fbalpha2012_libretro.so",0},
    {"CPS3","CPS3","CPS3.png","fbalpha2012_libretro.so",0},
    {"MAME","MAME","MAME.png","mame2003_xtreme_libretro.so",0},
    {"FBNEO","街机","FBNEO.png","fbalpha2012_libretro.so",0},
    {"PCE","PC Engine","PCE.png","mednafen_pce_fast_libretro.so",0},
    {"SMS","世嘉SMS","SMS.png","genesis_plus_gx_libretro.so",0},
    {"GG","Game Gear","GG.png","genesis_plus_gx_libretro.so",0},
    {"WS","WonderSwan","WSC.png","mednafen_wswan_libretro.so",0},
    {"NGP","NeoGeo Pocket","NGP.png","mednafen_ngp_libretro.so",0},
    {"PICO","PICO-8","PICO.png","fake08_libretro.so",0},
    {"PORTS","独立游戏","PORTS.png","",7},
    {"N64","N64","N64.png","parallel_n64_libretro.so",0},
    {"DREAMCAST","DC","DREAMCAST.png","flycast_libretro.so",4},
    {"SATURN","Saturn","SATURN.png","yabasanshiro_libretro.so",5},
    {"VARCADE","竖屏街机","VARCADE.png","fbneo_libretro.so",0},
    {"A2600","Atari 2600","A2600.png","stella2014_libretro.so",0},
    {"VB","Virtual Boy","VB.png","mednafen_vb_libretro.so",0},
    {"GW","Game&Watch","GW.png","gw_libretro.so",0},
    {"LYNX","Lynx","LYNX.png","handy_libretro.so",0},
    {"MSX","MSX","MSX.png","bluemsx_libretro.so",0},
    {"A800","Atari 800","a800.png","atari800_libretro.so",0},
    {"A5200","Atari 5200","a52.png","a5200_libretro.so",0},
    {"A7800","Atari 7800","a7800.png","prosystem_libretro.so",0},
    {"AMIGA","Amiga","amiga.png","puae_libretro.so",0},
    {"ATARIST","Atari ST","atarist.png","hatari_libretro.so",0},
    {"C64","C64","c64.png","vice_x64_libretro.so",0},
    {"DOS","DOS","dos.png","dosbox_pure_libretro.so",0},
    {"OPENBOR","OpenBOR","openbor.png","",6},
    {"EASYRPG","RPG制作大师","easyrpg.png","easyrpg_libretro.so",0},
    {"SCUMMVM","ScummVM","scummvm.png","scummvm_libretro.so",0},
    {"FDS","磁碟机","FDS.png","fceumm_libretro.so",0},
    {"MDCD","Mega CD","MDCD.png","genesis_plus_gx_libretro.so",0},
    {"SEGA32X","32X","32x.png","picodrive_libretro.so",0},
    {"ATOMISWAVE","Atomiswave","atomiswave.png","flycast_libretro.so",0},
    {"NAOMI","NAOMI","naomi.png","flycast_libretro.so",0},
    {"NEOCD","NeoGeo CD","neocd.png","neocd_libretro.so",0},
    {"PGM2","PGM2","pgm2.png","mame2022xtreme_libretro.so",0},
    {"POKE","Pokemon Mini","poke.png","pokemini_libretro.so",0},
    {"VIC20","VIC-20","vic20.png","vice_xvic_libretro.so",0},
    {"HBMAME","HBMAME","hbmame.png","nebularm_libretro.so",0},
    {"ONS","ONS","ons.png","onscripter_libretro.so",0},
    {"JAVA","Java","java.png","",3},
};
#define NSYS_DEF ((int)(sizeof(SYS_TABLE)/sizeof(SYS_TABLE[0])))

static const char *SKIP_SYS[] = { "APPS", "System Volume Information", NULL };

/* ------------------------------------------------------------------ helpers */
static int has_ext(const char *name, const char *ext){
    size_t n=strlen(name), e=strlen(ext);
    if(n<=e) return 0;
    return strcasecmp(name+n-e, ext)==0;
}
static int is_rom(const char *name){ return rom_name_ok(name); }
static int ascii_digit(char c){ return c>='0'&&c<='9'; }
static int ascii_alpha(char c){ return (c>='A'&&c<='Z')||(c>='a'&&c<='z'); }
static void clean_display_title(const char *src,char *dst,int cap){
    const char *p=src;
    for(;;){
        const char *n=p;
        if(ascii_digit(n[0])&&ascii_digit(n[1])&&ascii_digit(n[2])&&n[3]==' '){
            n+=4;
            if(ascii_alpha(n[0])&&n[1]==' ')n+=2;
            p=n; continue;
        }
        if(ascii_alpha(p[0])&&p[1]==' '){ p+=2; continue; }
        break;
    }
    while(*p==' ')p++;
    if(!*p)p=src;
    int i=0; while(i<cap-1&&p[i]){ dst[i]=p[i]; i++; } dst[i]=0;
}
static void cpy(char *dst,const unsigned char *src,int n,int dstsz){
    int k=n<dstsz-1?n:dstsz-1; memcpy(dst,src,k); dst[k]=0;
}
static int read_file(const char *path, unsigned char **out, size_t *outlen){
    FILE *f=fopen(path,"rb"); if(!f)return -1;
    fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET);
    if(n<=0){ fclose(f); return -1; }
    unsigned char *p=malloc((size_t)n); if(!p){ fclose(f); return -1; }
    if(fread(p,1,(size_t)n,f)!=(size_t)n){ free(p); fclose(f); return -1; }
    fclose(f); *out=p; *outlen=(size_t)n; return 0;
}

/* ------------------------------------------------------------- cover cache */
static uint32_t *cov_hash;      /* 0 = empty */
static uint32_t *cov_idx;
static int cov_slots;
static uint32_t cov_nsys;
static unsigned char *cover_data;   /* games.bin contents */

static uint32_t fnv1a(const char *s){
    uint32_t h=2166136261u;
    while(*s){ h=(uint32_t)((h^(unsigned char)*s++)*16777619u); }
    return h?h:1u;
}
static void covers_load(App*a){
    char path[512]; snprintf(path,sizeof(path),"%s/games.bin",a->assets);
    FILE *f=fopen(path,"rb"); if(!f) return;
    fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET);
    if(n<24){ fclose(f); return; }
    unsigned char *buf=malloc((size_t)n);
    if(!buf){ fclose(f); return; }
    if(fread(buf,1,(size_t)n,f)!=(size_t)n){ free(buf); fclose(f); return; }
    fclose(f);
    if(memcmp(buf,"EMBR1\0\0\0",8)){ free(buf); return; }
    uint32_t ns=0,ng=0; memcpy(&ns,buf+12,4); memcpy(&ng,buf+16,4);
    if(ns>64||ng>20000||(size_t)n<24+(size_t)ns*244+(size_t)ng*412){ free(buf); return; }
    cov_slots=1; while(cov_slots<(int)ng*2 && cov_slots<131072) cov_slots<<=1;
    if(cov_slots<256) cov_slots=256;
    cov_hash=calloc((size_t)cov_slots,4);
    cov_idx=calloc((size_t)cov_slots,4);
    if(!cov_hash||!cov_idx){ free(cov_hash); free(cov_idx); cov_hash=cov_idx=NULL; free(buf); return; }
    cover_data=buf; cov_nsys=ns;
    for(uint32_t i=0;i<ng;i++){
        const char *rom=(const char*)(buf+24+(size_t)ns*244+(size_t)i*412+156);
        uint32_t h=fnv1a(rom), slot=h&(uint32_t)(cov_slots-1);
        while(cov_hash[slot] && cov_hash[slot]!=h) slot=(slot+1)&(uint32_t)(cov_slots-1);
        cov_hash[slot]=h; cov_idx[slot]=i+1;
    }
    fprintf(stderr,"cover cache: %u covers from games.bin\n",ng);
}
/* Returns index+1 into games.bin or 0. */
static uint32_t cover_lookup(const char *rom){
    if(!cov_hash) return 0;
    uint32_t h=fnv1a(rom), slot=h&(uint32_t)(cov_slots-1);
    int guard=0;
    while(cov_hash[slot] && guard++<cov_slots){
        if(cov_hash[slot]==h) return cov_idx[slot];
        slot=(slot+1)&(uint32_t)(cov_slots-1);
    }
    return 0;
}

/* --------------------------------------------------------------- core map */
static char core_sys[64][24];
static char core_name[64][48];
static int ncore;
static void cores_load(void){
    FILE *f=fopen("/mnt/mod/ctrl/configs/CORES.txt","r");
    if(!f) return;
    char line[160];
    while(fgets(line,sizeof(line),f)&&ncore<64){
        char *p=line;
        while(*p=='-'||*p==' '||*p=='\t')p++;
        char *comma=strchr(p,','); if(!comma)continue;
        *comma=0; char *cr=comma+1;
        while(*cr==' ')cr++;
        char *nl=strpbrk(cr,"\r\n"); if(nl)*nl=0;
        size_t el=strlen(cr); while(el&&cr[el-1]==' ')cr[--el]=0;
        snprintf(core_sys[ncore],sizeof(core_sys[ncore]),"%.23s",p);
        snprintf(core_name[ncore],sizeof(core_name[ncore]),"%.47s",cr);
        ncore++;
    }
    fclose(f);
}
static const char *core_for(const char *id){
    for(int i=0;i<ncore;i++) if(!strcasecmp(core_sys[i],id)) return core_name[i];
    return NULL;
}
/* Installed cores, for the settings page. Same trees as osctl cores and
 * play.sh: the stock runtime on the system card, the vendor alias, and an
 * Emus tree on either card. */
int cores_installed_count(void){
    static const char *dirs[]={
        "/mnt/system/stock/deep/retro/cores",
        "/mnt/sdcard/stock/deep/retro/cores",
        "/mnt/vendor/deep/retro/cores",
        "/mnt/system/Emus/h700",
        "/mnt/sdcard/Emus/h700",
        NULL
    };
    struct { dev_t dev; ino_t ino; } seen[8];
    int nseen=0, n=0;
    for(int i=0;dirs[i];i++){
        struct stat st;
        if(stat(dirs[i],&st)!=0||!S_ISDIR(st.st_mode)) continue;
        int dup=0;
        for(int k=0;k<nseen;k++) if(seen[k].dev==st.st_dev&&seen[k].ino==st.st_ino){ dup=1; break; }
        if(dup) continue;
        if(nseen<8){ seen[nseen].dev=st.st_dev; seen[nseen].ino=st.st_ino; nseen++; }
        DIR *d=opendir(dirs[i]); if(!d) continue;
        struct dirent *e;
        while((e=readdir(d))){
            const char *dot=strrchr(e->d_name,'.');
            if(dot&&!strcmp(dot,".so")) n++;
        }
        closedir(d);
    }
    return n;
}

/* ------------------------------------------------------------------ scanning */
typedef struct { char id[24]; char *files[2048]; int n; unsigned char root; unsigned int mt; } RawSys;
static RawSys raw[MAX_SYSTEMS];
static int nraw;
static const char *ROOTS[2]={"/mnt/sdcard/Roms","/mnt/mmc/Roms"};

/* ROM roots are configurable: BaseOS and other frontends do not always mount
 * the game card at /mnt/sdcard. TSUCHI_ROMS is a colon separated list. */
static void roots_from_env(void){
    static char buf[512];
    const char *e=getenv("TSUCHI_ROMS");
    if(!e||!*e) return;
    snprintf(buf,sizeof(buf),"%s",e);
    int n=0; char *p=buf;
    while(p&&*p&&n<2){
        char *sep=strchr(p,':');
        if(sep)*sep=0;
        if(*p) ROOTS[n++]=p;
        p=sep?sep+1:NULL;
    }
    for(int i=n;i<2;i++) ROOTS[i]="/nonexistent";
}

static RawSys *raw_find(const char *id){
    for(int i=0;i<nraw;i++) if(!strcmp(raw[i].id,id)) return &raw[i];
    return NULL;
}
static RawSys *raw_add(const char *id){
    if(nraw>=MAX_SYSTEMS) return NULL;
    RawSys *r=&raw[nraw++];
    memset(r,0,sizeof(*r));
    snprintf(r->id,sizeof(r->id),"%s",id);
    return r;
}
static void raw_free(void){
    for(int i=0;i<nraw;i++) for(int j=0;j<raw[i].n;j++) free(raw[i].files[j]);
    nraw=0;
}
static unsigned int path_mtime(const char *p){ struct stat st; if(stat(p,&st)) return 0; return (unsigned int)st.st_mtime; }

/* Multi-file games show up once. A .cue names its .bin tracks, a .gdi its
 * tracks, an .m3u its discs (.cue/.chd/.pbp...): every file a playlist in the
 * same folder points at is dropped from the list, the playlist stays. Same
 * idea as MustardOS's "playlists hide the files they list". Only runs when a
 * folder is rescanned (the scan cache covers ordinary boots). */
typedef char RefName[128];
static void playlist_refs(const char *path, RefName **refs, int *nref, int *cap){
    FILE *f=fopen(path,"r"); if(!f) return;
    int cue=has_ext(path,".cue"), gdi=has_ext(path,".gdi");
    char line[512]; int lineno=0;
    while(fgets(line,sizeof(line),f) && lineno++<4000){
        line[strcspn(line,"\r\n")]=0;
        char *v=line; while(*v==' '||*v=='\t') v++;
        if(!*v || *v=='#') continue;
        char name[400]={0};
        if(cue){
            if(strncasecmp(v,"FILE",4)) continue;
            char *q1=strchr(v,'"'); if(q1){ char *q2=strchr(q1+1,'"'); if(!q2) continue; snprintf(name,sizeof(name),"%.*s",(int)(q2-q1-1),q1+1); }
            else { char *t=v+4; while(*t==' ')t++; char *sp=strchr(t,' '); snprintf(name,sizeof(name),"%.*s",sp?(int)(sp-t):(int)strlen(t),t); }
        } else if(gdi){
            /* "<n> <lba> <type> <sector> <file> <offset>"; file may be quoted */
            char *q1=strchr(v,'"');
            if(q1){ char *q2=strchr(q1+1,'"'); if(!q2) continue; snprintf(name,sizeof(name),"%.*s",(int)(q2-q1-1),q1+1); }
            else { char a[8][128]; int n=sscanf(v,"%127s %127s %127s %127s %127s",a[0],a[1],a[2],a[3],a[4]); if(n<5) continue; snprintf(name,sizeof(name),"%s",a[4]); }
        } else {
            snprintf(name,sizeof(name),"%s",v);
        }
        if(!name[0]) continue;
        for(char *c=name;*c;c++) if(*c=='\\') *c='/';
        if(*nref>=*cap){
            int nc=*cap?*cap*2:256; RefName *nr=realloc(*refs,sizeof(RefName)*(size_t)nc);
            if(!nr) break;
            *refs=nr; *cap=nc;
        }
        snprintf((*refs)[(*nref)++],128,"%s",path_basename(name));
    }
    fclose(f);
}
static void hide_playlist_members(RawSys *r){
    RefName *refs=NULL; int nref=0, cap=0;
    for(int i=0;i<r->n;i++){
        const char *f=r->files[i];
        if(has_ext(f,".m3u")||has_ext(f,".cue")||has_ext(f,".gdi")) playlist_refs(f,&refs,&nref,&cap);
    }
    if(!nref){ free(refs); return; }
    /* Hash the referenced basenames once. A linear scan of every ROM against
     * every playlist row made a 2k-file folder with hundreds of discs take
     * hundreds of milliseconds on a cold rescan. */
    int slots=16;
    while(slots<nref*2 && slots<(1<<20)) slots<<=1;
    int *tab=(nref<slots)?malloc(sizeof(int)*(size_t)slots):NULL;
    if(!tab){
        int w=0;
        for(int i=0;i<r->n;i++){
            const char *b=path_basename(r->files[i]); int hit=0;
            for(int k=0;k<nref;k++) if(!strcasecmp(b,refs[k])){ hit=1; break; }
            if(hit && !has_ext(b,".m3u")){ free(r->files[i]); continue; }
            r->files[w++]=r->files[i];
        }
        r->n=w;
        free(refs);
        return;
    }
    for(int i=0;i<slots;i++) tab[i]=-1;
    for(int k=0;k<nref;k++){
        unsigned h=2166136261u;
        for(const unsigned char *p=(const unsigned char*)refs[k];*p;p++){
            unsigned char c=*p; if(c>='A'&&c<='Z') c=(unsigned char)(c+32);
            h=(h^c)*16777619u;
        }
        unsigned slot=h&(unsigned)(slots-1);
        int dup=0, guard=0;
        while(tab[slot]>=0 && guard++<slots){
            if(!strcasecmp(refs[tab[slot]],refs[k])){ dup=1; break; }
            slot=(slot+1)&(unsigned)(slots-1);
        }
        if(!dup && tab[slot]<0) tab[slot]=k;
    }
    int w=0;
    for(int i=0;i<r->n;i++){
        const char *b=path_basename(r->files[i]); int hit=0;
        unsigned h=2166136261u;
        for(const unsigned char *p=(const unsigned char*)b;*p;p++){
            unsigned char c=*p; if(c>='A'&&c<='Z') c=(unsigned char)(c+32);
            h=(h^c)*16777619u;
        }
        unsigned slot=h&(unsigned)(slots-1);
        int guard=0;
        while(tab[slot]>=0 && guard++<slots){
            if(!strcasecmp(b,refs[tab[slot]])){ hit=1; break; }
            slot=(slot+1)&(unsigned)(slots-1);
        }
        /* an .m3u is never hidden: it is the entry the others collapse into */
        if(hit && !has_ext(b,".m3u")){ free(r->files[i]); continue; }
        r->files[w++]=r->files[i];
    }
    r->n=w;
    free(tab);
    free(refs);
}

static int keep_rom_name(const char *name,void *ctx){ (void)ctx; return is_rom(name); }
static void on_rom_file(const char *path,void *ctx){
    RawSys *r=ctx;
    if(!r||r->n>=2048) return;
    r->files[r->n++]=strdup(path);
}
static void scan_dir(const char *root, const char *sys, int only_missing, unsigned char ridx){
    if(only_missing && raw_find(sys)) return;
    char dir[320]; snprintf(dir,sizeof(dir),"%s/%s",root,sys);
    unsigned int mt=path_mtime(dir);
    DIR *d=opendir(dir); if(!d) return;
    RawSys *r=raw_find(sys); if(!r) r=raw_add(sys);
    if(r){ r->root=ridx; r->mt=mt; }
    if(r && sysconf_get(SC_SCAN_NESTED)){
        closedir(d);
        dir_walk(dir,2,keep_rom_name,on_rom_file,r);
        hide_playlist_members(r);
        return;
    }
    struct dirent *e;
    while(r && (e=readdir(d))){
        if(e->d_name[0]=='.') continue;
        if(!is_rom(e->d_name)) continue;
        if(r->n>=2048) continue;
        /* vfat fills d_type, so the common path avoids a stat() per ROM:
         * 23k stats made a cold boot scan take ~3s. */
        unsigned char t=e->d_type;
        if(t!=DT_UNKNOWN && t!=DT_REG && t!=DT_LNK) continue;
        char full[512]; snprintf(full,sizeof(full),"%s/%s",dir,e->d_name);
        if(t==DT_UNKNOWN){
            struct stat st;
            if(stat(full,&st)||!S_ISREG(st.st_mode)||st.st_size<=0) continue;
        }
        r->files[r->n++]=strdup(full);
    }
    closedir(d);
    if(r) hide_playlist_members(r);
}
static void scan_root(const char *root, int only_missing, unsigned char ridx){
    DIR *d=opendir(root); if(!d) return;
    struct dirent *e;
    while((e=readdir(d))){
        if(e->d_name[0]=='.') continue;
        int skip=0;
        for(int i=0;SKIP_SYS[i];i++) if(!strcasecmp(e->d_name,SKIP_SYS[i])){ skip=1; break; }
        if(skip) continue;
        char dir[320]; snprintf(dir,sizeof(dir),"%s/%s",root,e->d_name);
        struct stat st;
        if(stat(dir,&st)||!S_ISDIR(st.st_mode)) continue;
        scan_dir(root,e->d_name,only_missing,ridx);
    }
    closedir(d);
}

static int cmp_files(const void *pa,const void *pb){
    const char *a=*(const char* const*)pa, *b=*(const char* const*)pb;
    return strcasecmp(path_basename(a),path_basename(b));
}

/* ---- scan cache --------------------------------------------------------
 * Walking a cold 110 GB vfat card takes ~3 s (readdir alone). The cache keeps
 * that from happening on every boot: it is validated against the mtime of
 * /mnt/sdcard/Roms, /mnt/mmc/Roms and every system directory, so adding or
 * removing a ROM invalidates it and the card is rescanned automatically.
 */
/* In the writable config dir, not next to the assets: on TsuchiOS the assets
 * sit on the read-only system card, where the save always failed and every
 * boot rescanned the whole library. */
static void cache_file(App*a,char *out,int cap){ snprintf(out,(size_t)cap,"%s/index.cache",a->config); }

typedef struct { int lo,hi,bad; } ValJob;
static void *validate_worker(void *arg){
    ValJob *j=(ValJob*)arg;
    for(int i=j->lo;i<j->hi;i++){
        char dir[320];
        snprintf(dir,sizeof(dir),"%s/%s",ROOTS[raw[i].root],raw[i].id);
        if(path_mtime(dir)!=raw[i].mt){ j->bad=1; break; }
    }
    return NULL;
}

static int buf_take(const unsigned char *buf, size_t n, size_t *off, void *dst, size_t k){
    if(!buf||!off||*off+k>n) return -1;
    memcpy(dst, buf+*off, k);
    *off+=k;
    return 0;
}
static int index_cache_load(App*a){
    char path[512]; cache_file(a,path,sizeof(path));
    FILE*f=fopen(path,"rb"); if(!f) return -1;
    if(fseek(f,0,SEEK_END)!=0){ fclose(f); return -1; }
    long flen=ftell(f);
    if(flen<24||flen>32*1024*1024){ fclose(f); return -1; }
    if(fseek(f,0,SEEK_SET)!=0){ fclose(f); return -1; }
    unsigned char *blob=malloc((size_t)flen);
    if(!blob){ fclose(f); return -1; }
    if(fread(blob,1,(size_t)flen,f)!=(size_t)flen){ free(blob); fclose(f); return -1; }
    fclose(f);
    size_t off=0, n=(size_t)flen;
    char magic[4]; unsigned int ver=0,rm[2]={0,0},nr=0,nest=0;
    if(buf_take(blob,n,&off,magic,4)||memcmp(magic,"EMBI",4)){ free(blob); return -1; }
    if(buf_take(blob,n,&off,&ver,4)||ver!=4){ free(blob); return -1; }
    if(buf_take(blob,n,&off,rm,8)){ free(blob); return -1; }
    if(buf_take(blob,n,&off,&nest,4)){ free(blob); return -1; }
    if(nest!=(sysconf_get(SC_SCAN_NESTED)?1u:0u)){ free(blob); return -1; }
    for(int i=0;i<2;i++) if(path_mtime(ROOTS[i])!=rm[i]){ free(blob); return -1; }
    if(buf_take(blob,n,&off,&nr,4)||nr>MAX_SYSTEMS){ free(blob); return -1; }
    for(unsigned i=0;i<nr;i++){
        char id[24]; unsigned char ri=0;
        unsigned int mt=0,cnt=0;
        if(buf_take(blob,n,&off,id,24)||buf_take(blob,n,&off,&ri,1)||buf_take(blob,n,&off,&mt,4)||buf_take(blob,n,&off,&cnt,4)){
            free(blob); raw_free(); return -1;
        }
        id[23]=0;
        if(cnt>2048||ri>1){ free(blob); raw_free(); return -1; }
        RawSys *r=raw_add(id);
        if(!r){ free(blob); raw_free(); return -1; }
        r->root=ri; r->mt=mt;
        for(unsigned k=0;k<cnt;k++){
            unsigned short len=0;
            if(buf_take(blob,n,&off,&len,2)||len>=480){ free(blob); raw_free(); return -1; }
            char tmp[480];
            if(buf_take(blob,n,&off,tmp,len)){ free(blob); raw_free(); return -1; }
            tmp[len]=0;
            r->files[r->n++]=strdup(tmp);
        }
    }
    free(blob);
    /* Directories are validated in parallel: 57 cold stats on a slow card are
     * ~2 s sequential, ~0.4 s when the kernel can queue them. */
    {
        pthread_t th[8]; ValJob jobs[8]; int nj=nr<8?(int)nr:8;
        for(int i=0;i<nj;i++){
            jobs[i].lo=(int)((long)i*nr/nj); jobs[i].hi=(int)((long)(i+1)*nr/nj); jobs[i].bad=0;
            if(pthread_create(&th[i],NULL,validate_worker,&jobs[i])!=0){ jobs[i].bad=1; th[i]=0; }
        }
        int bad=0;
        for(int i=0;i<nj;i++){
            if(th[i]) pthread_join(th[i],NULL);
            if(jobs[i].bad) bad=1;
        }
        if(bad){ raw_free(); return -1; }
    }
    return 0;
}
static void index_cache_save(App*a,unsigned int rm0,unsigned int rm1){
    char path[512],tmp[520]; cache_file(a,path,sizeof(path)); snprintf(tmp,sizeof(tmp),"%s.tmp",path);
    FILE*f=fopen(tmp,"wb"); if(!f) return;
    unsigned int ver=4,nr=(unsigned int)nraw,rm[2]={rm0,rm1};
    unsigned int nest=sysconf_get(SC_SCAN_NESTED)?1u:0u;
    fwrite("EMBI",1,4,f); fwrite(&ver,4,1,f); fwrite(rm,4,2,f); fwrite(&nest,4,1,f); fwrite(&nr,4,1,f);
    for(int i=0;i<nraw;i++){
        char id[24]={0}; snprintf(id,sizeof(id),"%s",raw[i].id);
        unsigned int mt=raw[i].mt,cnt=(unsigned int)raw[i].n;
        unsigned char ri=raw[i].root;
        fwrite(id,1,24,f); fwrite(&ri,1,1,f); fwrite(&mt,4,1,f); fwrite(&cnt,4,1,f);
        for(int k=0;k<raw[i].n;k++){
            unsigned short len=(unsigned short)strlen(raw[i].files[k]);
            fwrite(&len,2,1,f); fwrite(raw[i].files[k],1,len,f);
        }
    }
    fclose(f);
    rename(tmp,path);
}

/* Pick systems in curated order, then anything else alphabetically. */
static int sysdef_index(const char *id){
    for(int i=0;i<NSYS_DEF;i++) if(!strcmp(SYS_TABLE[i].id,id)) return i;
    return -1;
}

static int build_index(App*a){
    raw_free();
    a->systems=NULL; a->games=NULL;
    a->roms_hint[0]=0;
    /* List every root we look in, present or not: on a one-card setup there
     * is no Roms folder anywhere yet, and the empty-library screen has to say
     * where to create one. */
    for(int i=0;i<2;i++){
        if(!ROOTS[i][0]||!strcmp(ROOTS[i],"/nonexistent")) continue;
        size_t have=strlen(a->roms_hint);
        if(have+strlen(ROOTS[i])+2>=sizeof(a->roms_hint)) continue;
        if(have) strcat(a->roms_hint," ");
        strcat(a->roms_hint,ROOTS[i]);
    }
    unsigned int rm0=path_mtime(ROOTS[0]), rm1=path_mtime(ROOTS[1]);
    if(index_cache_load(a)!=0){
        scan_root(ROOTS[0],0,0);
        scan_root(ROOTS[1],1,1);
        if(nraw>0) index_cache_save(a,rm0,rm1);
    } else {
        fprintf(stderr,"scan cache hit\n");
    }
    if(nraw==0){
        /* Distinguish "card has no ROMs" (start with an empty library and say
         * so) from "card is not mounted yet" (let data_load retry). */
        int mounted=0;
        for(int i=0;i<2;i++) if(ROOTS[i][0]&&access(ROOTS[i],F_OK)==0) mounted=1;
        if(mounted){ fprintf(stderr,"scan: no ROMs under %s\n",a->roms_hint); return 0; }
        return 1;   /* no ROM root exists (yet): caller decides how long to wait */
    }

    int total=0;
    for(int i=0;i<nraw;i++){ qsort(raw[i].files,(size_t)raw[i].n,sizeof(char*),cmp_files); total+=raw[i].n; }
    if(total==0){ fprintf(stderr,"scan: ROM dirs empty under %s\n",a->roms_hint); return 0; }
    if(total>MAX_GAMES) total=MAX_GAMES;

    /* ordering: curated table first, then the rest sorted by id */
    int order[MAX_SYSTEMS], nord=0;
    for(int i=0;i<NSYS_DEF;i++){
        RawSys *r=raw_find(SYS_TABLE[i].id);
        if(r&&r->n>0) order[nord++]=i;
    }
    int rest[MAX_SYSTEMS], nrest=0;
    for(int i=0;i<nraw;i++) if(sysdef_index(raw[i].id)<0&&raw[i].n>0) rest[nrest++]=i;
    for(int i=1;i<nrest;i++) for(int j=i;j>0&&strcmp(raw[rest[j-1]].id,raw[rest[j]].id)>0;j--){
        int t=rest[j]; rest[j]=rest[j-1]; rest[j-1]=t;
    }

    int nsys=nord+nrest;
    a->systems=calloc((size_t)nsys,sizeof(System));
    a->games=calloc((size_t)total,sizeof(Game));
    if(!a->systems||!a->games) return -1;

    int gi=0;
    for(int k=0;k<nsys;k++){
        RawSys *r; const SysDef *def=NULL; int ri=-1;
        if(k<nord){ def=&SYS_TABLE[order[k]]; r=raw_find(def->id); }
        else { ri=rest[k-nord]; r=&raw[ri]; int di=sysdef_index(r->id); if(di>=0) def=&SYS_TABLE[di]; }

        System*s=&a->systems[k];
        snprintf(s->id,sizeof(s->id),"%s",r->id);
        snprintf(s->name,sizeof(s->name),"%s",def?def->name:r->id);
        snprintf(s->icon,sizeof(s->icon),"%s",def?def->icon:"default.png");
        const char *core=core_for(r->id);
        if(!core && def) core=def->core;
        snprintf(s->core,sizeof(s->core),"%s",core?core:"");
        s->ltype=(uint32_t)(def?def->ltype:0);
        s->accent=0x2a3340;
        s->first=(uint32_t)gi;
        int added=0;
        for(int j=0;j<r->n&&gi<total;j++){
            const char *path=r->files[j];
            Game*g=&a->games[gi];
            const char *base=path_basename(path);
            path_stem(path,g->title,sizeof(g->title));
            clean_display_title(g->title,g->title_clean,sizeof(g->title_clean));
            snprintf(g->rom,sizeof(g->rom),"%s",path);
            g->sys=(uint32_t)k;
            uint32_t ci=cover_lookup(path);
            if(ci&&cover_data){
                const unsigned char *p=cover_data+24+(size_t)cov_nsys*244+(size_t)(ci-1)*412;
                memcpy(&g->cover_off,p+8,4); memcpy(&g->cover_size,p+12,4);
                memcpy(&g->cw,p+16,2); memcpy(&g->ch,p+18,2); memcpy(&g->accent,p+20,4);
                if(g->cover_size) a->covers++;
            } else {
                /* artwork shipped next to the ROM? */
                char img[512];
                const char *dot=strrchr(base,'.'); int st=(int)(dot?(size_t)(dot-base):strlen(base));
                snprintf(img,sizeof(img),"%.*s/Imgs/%.*s.png",(int)(strlen(path)-strlen(base)-1),path,st,base);
                if(access(img,R_OK)==0 && strlen(img)<sizeof(g->img)){
                    memcpy(g->img,img,strlen(img)+1);
                    a->covers++;   /* artwork next to the ROM is a cover too */
                }
            }
            gi++; added++;
        }
        s->count=(uint32_t)added;
    }
    a->nsys=nsys; a->ngames=gi;
    fprintf(stderr,"scan: %d systems, %d games, %d covers\n",nsys,gi,a->covers);
    return 0;
}

/* ------------------------------------------------------------------- search */
void search_build(App*a){
    if(a->spy||a->ngames<=0) return;
    size_t n=(size_t)a->ngames;
    unsigned char *buf=calloc(n,96+48);
    if(!buf) return;
    a->search_data=buf;
    a->spy=(char(*)[96])buf;
    a->sini=(char(*)[48])(buf+n*96);
    a->search_count=(int)n;
    for(int i=0;i<a->ngames;i++){
        const char *title=a->games[i].title_clean[0]?a->games[i].title_clean:a->games[i].title;
        alpha_search_keys(title, a->spy[i], 96, a->sini[i], 48);
    }
    fprintf(stderr,"search index: %d games\n",a->ngames);
}

/* --------------------------------------------------------------------- load */
/* Last-resort path: if the card is not mounted (or has no Roms dir), fall back
 * to the old pre-generated index so the launcher still shows a library. */
static int legacy_index(App*a){
    if(!cover_data) return -1;
    uint32_t ns=0,ng=0;
    memcpy(&ns,cover_data+12,4); memcpy(&ng,cover_data+16,4);
    if(ns>64||ng>20000) return -1;
    a->systems=calloc(ns,sizeof(System));
    a->games=calloc(ng,sizeof(Game));
    if(!a->systems||!a->games) return -1;
    unsigned char *q=cover_data+24;
    for(uint32_t i=0;i<ns;i++,q+=244){
        cpy(a->systems[i].id,q,24,sizeof(a->systems[i].id));
        cpy(a->systems[i].name,q+24,64,sizeof(a->systems[i].name));
        cpy(a->systems[i].icon,q+88,64,sizeof(a->systems[i].icon));
        memcpy(&a->systems[i].first,q+152,4); memcpy(&a->systems[i].count,q+156,4);
        memcpy(&a->systems[i].accent,q+160,4);
        cpy(a->systems[i].core,q+168,64,sizeof(a->systems[i].core));
        memcpy(&a->systems[i].ltype,q+232,4);
        const char *mc=core_for(a->systems[i].id);
        if(mc) snprintf(a->systems[i].core,sizeof(a->systems[i].core),"%s",mc);
    }
    q=cover_data+24+(size_t)ns*244;
    a->covers=0;
    for(uint32_t i=0;i<ng;i++,q+=412){
        Game*g=&a->games[i];
        memcpy(&g->sys,q,4); memcpy(&g->flags,q+4,4); memcpy(&g->cover_off,q+8,4); memcpy(&g->cover_size,q+12,4);
        if(g->cover_size)a->covers++;
        memcpy(&g->cw,q+16,2); memcpy(&g->ch,q+18,2); memcpy(&g->accent,q+20,4);
        cpy(g->title,q+28,128,sizeof(g->title));
        clean_display_title(g->title,g->title_clean,sizeof(g->title_clean));
        cpy(g->rom,q+156,256,sizeof(g->rom));
    }
    a->nsys=(int)ns; a->ngames=(int)ng;
    fprintf(stderr,"legacy index fallback: %u systems, %u games\n",ns,ng);
    return 0;
}

int data_load(App*a){
    double t0=now_sec();
    roots_from_env();
    cores_load();
    covers_load(a);
    double t1=now_sec();
    sysconf_load(a->config);   /* scan_nested is read while the library is built */
    /* A missing library is never fatal. A frontend that exits here is
     * restarted by the OS and exits again, forever, with a black screen: the
     * one-card setup (no Roms folder on any card) did exactly that. Wait
     * briefly in case a card is still being mounted, then start with whatever
     * we have -- possibly nothing, which the UI explains on screen. */
    int scanned=-1;
    for(int attempt=0;attempt<5;attempt++){
        scanned=build_index(a);
        if(scanned<=0) break;           /* 0: scanned, -1: out of memory */
        usleep(200000);
    }
    double t2=now_sec();
    if(scanned!=0){
        free(a->systems); a->systems=NULL;
        free(a->games); a->games=NULL;
        a->nsys=0; a->ngames=0;
        if(legacy_index(a)){
            free(a->systems); a->systems=NULL;
            free(a->games); a->games=NULL;
            a->nsys=0; a->ngames=0;
            fprintf(stderr,"scan: no ROM folder found (looked in %s); starting with an empty library\n",
                    a->roms_hint[0]?a->roms_hint:"(none)");
        }
    }

    char path[512];
    snprintf(path,sizeof(path),"%s/covers.pack",a->assets);
    a->pack_fd=open(path,O_RDONLY);
    if(a->pack_fd>=0){
        struct stat st;
        if(!fstat(a->pack_fd,&st)){
            a->pack_size=st.st_size;
            a->pack=mmap(NULL,a->pack_size,PROT_READ,MAP_PRIVATE,a->pack_fd,0);
            if(a->pack==MAP_FAILED) a->pack=NULL;
        }
    }
    if(!a->pack) fprintf(stderr,"warning: covers.pack missing\n");

    snprintf(path,sizeof(path),"%s/font.ttf",a->assets);
    size_t flen=0;
    if(read_file(path,&a->fontdata,&flen)){
        snprintf(path,sizeof(path),"/mnt/vendor/bin/default.ttf");
        if(read_file(path,&a->fontdata,&flen)){ fprintf(stderr,"font not found\n"); return -1; }
    }
    if(!stbtt_InitFont(&a->font,a->fontdata,0)){ fprintf(stderr,"stbtt_InitFont failed\n"); return -1; }
    double t3=now_sec();
    a->atlas=calloc((size_t)ATLAS_W*ATLAS_H,1); if(!a->atlas)return -1;
    a->set.theme=0; a->set.volume=70; a->set.brightness=140; a->set.fav_filter=0; a->set.last_system=0; a->set.last_game=0;
    themes_load(a);             /* before settings: the saved index is clamped to it */
    settings_load(a); fav_load(a);
    if(theme(a)->font[0]) font_apply(a,theme(a)->font);   /* theme TTF, else assets/font.ttf */
    history_load(a);            /* history + play time feed the sort orders */
    collection_load(a);         /* named lists of ROM paths */
    hidden_load(a);             /* path list; the home list skips these */
    if(a->set.last_system<0||a->set.last_system>=a->nsys)a->set.last_system=0;
    a->sys_index=a->set.last_system;
    build_list(a);
    if(a->nlist>0){
        int want=0; for(int i=0;i<a->nlist;i++) if(a->list[i]==a->set.last_game){want=i;break;}
        a->list_pos=want;
    } else a->list_pos=0;
    fprintf(stderr,"data: %d systems, %d games, list %d, pack %zu MB (covers+cores %.0fms, scan %.0fms, font %.0fms, total %.0fms)\n",
            a->nsys,a->ngames,a->nlist,a->pack_size/1048576,
            (t1-t0)*1000.0,(t2-t1)*1000.0,(t3-t2)*1000.0,(now_sec()-t0)*1000.0);
    return 0;
}

/* Load a theme TTF (or return to the default) and drop the glyph atlas: every
 * cached glyph was rasterised from the old face. A bad file leaves the
 * current font untouched, so a broken theme cannot make the UI text vanish. */
int font_apply(App*a,const char*path){
    char def[512];
    if(!path||!*path){ snprintf(def,sizeof(def),"%s/font.ttf",a->assets); path=def; }
    unsigned char*data=NULL; size_t len=0;
    if(read_file(path,&data,&len)){ fprintf(stderr,"font %s: cannot read\n",path); return -1; }
    stbtt_fontinfo fi;
    if(!stbtt_InitFont(&fi,data,0)){ fprintf(stderr,"font %s: not a TTF\n",path); free(data); return -1; }
    if(a->fontdata) free(a->fontdata);
    a->fontdata=data; a->font=fi;
    if(a->atlas) memset(a->atlas,0,(size_t)ATLAS_W*ATLAS_H);
    memset(a->glyphs,0,sizeof(a->glyphs));
    a->atlas_x=a->atlas_y=a->atlas_row=0;
    fprintf(stderr,"font: %s\n",path);
    return 0;
}

/* ----------------------------------------------------------------- settings */
void settings_load(App*a){
    char path[512]; snprintf(path,sizeof(path),"%s/settings.bin",a->config);
    FILE*f=fopen(path,"rb"); if(!f)return; char magic[4]; uint32_t v=0;
    /* v1: 6 ints; v2 appends the icon pack; v3 the sort order; v4 the language;
     * v5 reduce motion + high contrast. Versions only
     * ever append, so a newer file (after rolling back to this build) is read
     * for the fields this build knows instead of being thrown away. */
    if(fread(magic,1,4,f)==4 && !memcmp(magic,"EMBS",4) && fread(&v,4,1,f)==1 && v>=1 && v<1000){
        int vals[11]={0}; int n=v==1?6:v==2?7:v==3?8:v==4?9:11;
        if(fread(vals,sizeof(int),(size_t)n,f)==(size_t)n){ a->set.theme=vals[0]; a->set.volume=vals[1]; a->set.brightness=vals[2]; a->set.fav_filter=vals[3]; a->set.last_system=vals[4]; a->set.last_game=vals[5]; a->set.icon_pack=vals[6]; a->set.sort=vals[7]; a->set.lang=vals[8]; a->set.reduce_motion=vals[9]; a->set.high_contrast=vals[10]; }
    }
    fclose(f);
    if(a->set.icon_pack<0||a->set.icon_pack>=ICON_PACKS)a->set.icon_pack=0;
    if(a->set.sort<0||a->set.sort>=SORT_MODES)a->set.sort=SORT_NAME;
    if(a->set.lang<0||a->set.lang>1)a->set.lang=0;
    if(a->set.reduce_motion<0||a->set.reduce_motion>1)a->set.reduce_motion=0;
    if(a->set.high_contrast<0||a->set.high_contrast>1)a->set.high_contrast=0;
    if(a->set.theme<0||a->set.theme>=a->nthemes)a->set.theme=0;
    if(a->set.volume<0)a->set.volume=0; if(a->set.volume>100)a->set.volume=100;
    if(a->set.brightness<20)a->set.brightness=20; if(a->set.brightness>255)a->set.brightness=255;
}
void settings_save(App*a){
    char path[512],tmp[520]; snprintf(path,sizeof(path),"%s/settings.bin",a->config); snprintf(tmp,sizeof(tmp),"%s.tmp",path);
    FILE*f=fopen(tmp,"wb"); if(!f)return; fwrite("EMBS",1,4,f); uint32_t v=5; fwrite(&v,4,1,f);
    int vals[11]={a->set.theme,a->set.volume,a->set.brightness,a->set.fav_filter,a->set.last_system,a->set.last_game,a->set.icon_pack,a->set.sort,a->set.lang,a->set.reduce_motion,a->set.high_contrast};
    fwrite(vals,sizeof(vals),1,f); fclose(f); rename(tmp,path);
}
void fav_save(App*a);
static void fav_export(App*a);
static int game_by_rom(App*a,const char*rom);
static int rom_in_library(const char *rom, void *ctx){
    return game_by_rom((App*)ctx, rom)>=0;
}
void fav_load(App*a){
    a->fav=calloc((size_t)a->ngames,1); a->fav_count=0; if(!a->fav)return;
    char txt[512]; snprintf(txt,sizeof(txt),"%s/fav.txt",a->config);
    FILE *tf=fopen(txt,"r");
    if(tf){
        /* fav.txt is the path list. fav.bin is a bitset of the library size
         * at the last save, so a missing ROM used to drop every star and
         * then fav_export wiped the path. */
        char line[300];
        while(fgets(line,sizeof(line),tf)){
            line[strcspn(line,"\r\n")]=0;
            if(!line[0]||line[0]=='#') continue;
            int gi=game_by_rom(a,line);
            if(gi>=0&&!a->fav[gi]){ a->fav[gi]=1; a->fav_count++; }
        }
        fclose(tf);
        fav_export(a);
        return;
    }
    char path[512]; snprintf(path,sizeof(path),"%s/fav.bin",a->config); FILE*f=fopen(path,"rb"); if(!f){ fav_export(a); return; }
    char magic[4]; uint32_t v=0,cnt=0;
    if(fread(magic,1,4,f)==4 && !memcmp(magic,"EMBF",4) && fread(&v,4,1,f)==1 && v==1 && fread(&cnt,4,1,f)==1 && cnt==(uint32_t)a->ngames){
        size_t bytes=((size_t)a->ngames+7)/8; if(fread(a->fav,1,bytes,f)!=bytes){ memset(a->fav,0,bytes); }
    }
    fclose(f);
    for(int i=0;i<a->ngames;i++) if(a->fav[i])a->fav_count++;
    fav_export(a);
}
void fav_save(App*a){
    char path[512],tmp[520]; snprintf(path,sizeof(path),"%s/fav.bin",a->config); snprintf(tmp,sizeof(tmp),"%s.tmp",path);
    FILE*f=fopen(tmp,"wb"); if(!f)return; fwrite("EMBF",1,4,f); uint32_t v=1,cnt=a->ngames; fwrite(&v,4,1,f); fwrite(&cnt,4,1,f);
    size_t bytes=((size_t)a->ngames+7)/8; fwrite(a->fav,1,bytes,f); fclose(f); rename(tmp,path);
    fav_export(a);
}
static void fav_export(App*a){
    if(!a||!a->config[0]) return;
    const char **list=NULL;
    int n=0;
    if(a->fav&&a->fav_count>0){
        list=calloc((size_t)a->fav_count,sizeof(char*));
        if(!list) return;
        for(int i=0;i<a->ngames&&n<a->fav_count;i++)
            if(a->fav[i]&&a->games[i].rom[0]) list[n++]=a->games[i].rom;
    }
    char path[512];
    int k=snprintf(path,sizeof(path),"%s/fav.txt",a->config);
    if(k>0&&k<(int)sizeof(path)) fav_paths_rewrite(path,list,n,rom_in_library,a);
    free(list);
}
/* ------------------------------------------------------------------ history
 * One ROM path per line, newest first. Paths, not indices: the library is
 * rescanned at every start and indices move when ROMs are added. */
/* rom path -> game index. History and play-time files are resolved at every
 * start; a linear scan per line was O(lines x games) on the boot path. */
static int *rom_hash; static int rom_hash_n; static App *rom_hash_app;
static unsigned rom_h(const char*s){ unsigned h=2166136261u; while(*s){ h^=(unsigned char)*s++; h*=16777619u; } return h; }
static int game_by_rom(App*a,const char*rom){
    if(rom_hash_app!=a||rom_hash_n<2*a->ngames){
        free(rom_hash); rom_hash_n=1; while(rom_hash_n<2*a->ngames+2) rom_hash_n<<=1;
        rom_hash=malloc(sizeof(int)*(size_t)rom_hash_n); rom_hash_app=a;
        if(!rom_hash){ rom_hash_n=0; for(int i=0;i<a->ngames;i++) if(!strcmp(a->games[i].rom,rom)) return i; return -1; }
        for(int i=0;i<rom_hash_n;i++) rom_hash[i]=-1;
        for(int i=0;i<a->ngames;i++){
            unsigned k=rom_h(a->games[i].rom)&(unsigned)(rom_hash_n-1);
            while(rom_hash[k]>=0) k=(k+1)&(unsigned)(rom_hash_n-1);
            rom_hash[k]=i;
        }
    }
    unsigned k=rom_h(rom)&(unsigned)(rom_hash_n-1);
    while(rom_hash[k]>=0){ if(!strcmp(a->games[rom_hash[k]].rom,rom)) return rom_hash[k]; k=(k+1)&(unsigned)(rom_hash_n-1); }
    return -1;
}
int game_find_rom(App *a, const char *rom){ return a&&rom?game_by_rom(a,rom):-1; }
static void playtime_load(App*a);
void history_load(App*a){
    a->nrecent=0;
    playtime_load(a);
    char path[512]; snprintf(path,sizeof(path),"%s/history.txt",a->config);
    FILE*f=fopen(path,"r"); if(!f) return;
    char line[600];
    while(a->nrecent<HISTORY_MAX && fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0; if(!line[0]) continue;
        int gi=game_by_rom(a,line); if(gi<0) continue;
        int dup=0; for(int k=0;k<a->nrecent;k++) if(a->recent[k]==gi){dup=1;break;}
        if(!dup) a->recent[a->nrecent++]=gi;
    }
    fclose(f);
}
/* ------------------------------------------------------------------ play time
 * The launcher exits to run a game and is started again when the game quits,
 * so a session is measured across two processes: launching writes
 * <config>/playing ("<boot_id> <boottime> <rom>"), the next start adds the
 * elapsed time. Boot time, not the wall clock (no RTC until NTP), and the
 * boot id, so a game that ends in a power-off is dropped instead of counted
 * against the next boot. Sessions under 5 s (crashed core) or over 12 h are
 * ignored. playtime.txt is "<seconds>\t<launches>\t<rom>" per line. */
static double boot_seconds(void){
    struct timespec ts; if(clock_gettime(CLOCK_BOOTTIME,&ts)) clock_gettime(CLOCK_MONOTONIC,&ts);
    return (double)ts.tv_sec+ts.tv_nsec/1e9;
}
static void boot_id(char*out,size_t n){
    out[0]=0; FILE*f=fopen("/proc/sys/kernel/random/boot_id","r"); if(!f){ snprintf(out,n,"-"); return; }
    if(!fgets(out,(int)n,f)) out[0]=0; fclose(f); out[strcspn(out,"\r\n")]=0; if(!out[0]) snprintf(out,n,"-");
}
static void playtime_save(App*a){
    char path[512],tmp[520]; snprintf(path,sizeof(path),"%s/playtime.txt",a->config); snprintf(tmp,sizeof(tmp),"%s.tmp",path);
    FILE*f=fopen(tmp,"w"); if(!f) return;
    for(int i=0;i<a->ngames;i++) if(a->play_count[i]||a->play_secs[i])
        fprintf(f,"%u\t%u\t%s\n",(unsigned)a->play_secs[i],(unsigned)a->play_count[i],a->games[i].rom);
    fclose(f); rename(tmp,path);
}
static void playtime_load(App*a){
    free(a->play_secs); free(a->play_count);
    a->play_secs=calloc((size_t)(a->ngames?a->ngames:1),sizeof(uint32_t));
    a->play_count=calloc((size_t)(a->ngames?a->ngames:1),sizeof(uint16_t));
    if(!a->play_secs||!a->play_count) return;
    char path[512]; snprintf(path,sizeof(path),"%s/playtime.txt",a->config);
    FILE*f=fopen(path,"r"); char line[700];
    if(f){
        while(fgets(line,sizeof(line),f)){
            line[strcspn(line,"\r\n")]=0;
            unsigned secs=0,cnt=0; int off=0;
            if(sscanf(line,"%u\t%u\t%n",&secs,&cnt,&off)<2||!off) continue;
            int gi=game_by_rom(a,line+off); if(gi<0) continue;
            a->play_secs[gi]=secs; a->play_count[gi]=(uint16_t)(cnt>65535?65535:cnt);
        }
        fclose(f);
    }
    playtime_close(a);
}
/* Close the session the last launch opened. Called at start (the launcher
 * exited to run the game) and right after an inline game returns (BaseOS:
 * the launcher waits for the game instead of exiting). */
void playtime_close(App*a){
    if(!a->play_secs) return;
    char path[512],line[700]; snprintf(path,sizeof(path),"%s/playing",a->config);
    FILE*f=fopen(path,"r"); if(!f) return;
    char bid[64],now_id[64]; double t0=0; int off=0;
    if(fgets(line,sizeof(line),f) && sscanf(line,"%63s %lf %n",bid,&t0,&off)>=2 && off){
        line[strcspn(line,"\r\n")]=0;
        boot_id(now_id,sizeof(now_id));
        double el=boot_seconds()-t0; int gi=game_by_rom(a,line+off);
        if(gi>=0 && !strcmp(bid,now_id) && el>=5 && el<=12*3600){
            a->play_secs[gi]+=(uint32_t)el; playtime_save(a);
        }
    }
    fclose(f); unlink(path);
}
void playtime_text(App*a,int gi,char*out,int n){
    out[0]=0; if(!a->play_count||gi<0||gi>=a->ngames||!a->play_count[gi]) return;
    unsigned s=a->play_secs[gi], h=s/3600, m=(s%3600)/60;
    char t[48];
    if(h) snprintf(t,sizeof(t),m?tr("%u 小时 %u 分"):tr("%u 小时"),h,m);
    else if(m) snprintf(t,sizeof(t),tr("%u 分钟"),m);
    else snprintf(t,sizeof(t),"不到 1 分钟");
    /* e.g. "玩过 5 次 · 1 小时 20 分" */
    snprintf(out,(size_t)n,tr("玩过 %u 次 · %s"),(unsigned)a->play_count[gi],t);
}
void history_push(App*a,int gi){
    if(gi<0||gi>=a->ngames) return;
    if(a->play_count){
        if(a->play_count[gi]<65535) a->play_count[gi]++;
        playtime_save(a);
        char path[512],id[64]; snprintf(path,sizeof(path),"%s/playing",a->config); boot_id(id,sizeof(id));
        FILE*pf=fopen(path,"w"); if(pf){ fprintf(pf,"%s %.1f %s\n",id,boot_seconds(),a->games[gi].rom); fclose(pf); }
    }
    int n=0; int out[HISTORY_MAX]; out[n++]=gi;
    for(int k=0;k<a->nrecent&&n<HISTORY_MAX;k++) if(a->recent[k]!=gi) out[n++]=a->recent[k];
    memcpy(a->recent,out,sizeof(int)*(size_t)n); a->nrecent=n;
    char path[512],tmp[520]; snprintf(path,sizeof(path),"%s/history.txt",a->config); snprintf(tmp,sizeof(tmp),"%s.tmp",path);
    FILE*f=fopen(tmp,"w"); if(!f) return;
    for(int k=0;k<n;k++) fprintf(f,"%s\n",a->games[a->recent[k]].rom);
    fclose(f); rename(tmp,path);
}

/* Name order follows the display title (alpha_cmp: pinyin, case-fold,
 * labels stripped) so letter groups are contiguous. Recent / most-played
 * keep their own keys and break ties by game index. */
static App *sort_app; static int *sort_rank;
static const char *sort_title(App *a, int gi){
    if(gi<0||gi>=a->ngames) return "";
    return disp_name(a->games[gi].title_clean, a->games[gi].title, sysconf_get(SC_SHOW_FILE));
}
#define SORT_FOLD 160
typedef struct { int gi; char fold[SORT_FOLD]; } NameKey;
static int cmp_namekey(const void *x, const void *y){
    const NameKey *a=x, *b=y;
    int c=alpha_cmp_folded(a->fold, b->fold);
    if(c) return c;
    return a->gi<b->gi?-1:a->gi>b->gi;
}
static int cmp_sorted(const void*x,const void*y){
    int i=*(const int*)x, j=*(const int*)y; App*a=sort_app;
    if(a->set.sort==SORT_RECENT){
        int ri=sort_rank[i], rj=sort_rank[j];
        if(ri!=rj) return ri<rj?-1:1;
    } else if(a->set.sort==SORT_PLAYED && a->play_secs){
        uint32_t si=a->play_secs[i], sj=a->play_secs[j];
        if(si!=sj) return si>sj?-1:1;
        int ci=a->play_count[i], cj=a->play_count[j];
        if(ci!=cj) return ci>cj?-1:1;
    }
    return i<j?-1:i>j;
}
static void sort_list(App*a,int*l,int n){
    if(n<2) return;
    sort_app=a;
    if(a->set.sort==SORT_NAME){
        /* Fold each title once. alpha_cmp used to rebuild pinyin on every
         * qsort comparison, which dominated system switches on large lists. */
        NameKey *keys=malloc(sizeof(NameKey)*(size_t)n);
        if(!keys) return;
        for(int i=0;i<n;i++){
            keys[i].gi=l[i];
            alpha_fold(sort_title(a,l[i]), keys[i].fold, SORT_FOLD);
        }
        qsort(keys,(size_t)n,sizeof(NameKey),cmp_namekey);
        for(int i=0;i<n;i++) l[i]=keys[i].gi;
        free(keys);
        return;
    }
    sort_rank=malloc(sizeof(int)*(size_t)(a->ngames?a->ngames:1)); if(!sort_rank) return;
    for(int i=0;i<a->ngames;i++) sort_rank[i]=HISTORY_MAX;
    for(int k=0;k<a->nrecent;k++) if(a->recent[k]>=0&&a->recent[k]<a->ngames) sort_rank[a->recent[k]]=k;
    qsort(l,(size_t)n,sizeof(int),cmp_sorted);
    free(sort_rank); sort_rank=NULL;
}

void hidden_load(App*a){
    if(!a) return;
    if(a->ngames>0){
        if(!a->hide) a->hide=calloc((size_t)a->ngames,1);
        else memset(a->hide,0,(size_t)a->ngames);
    }
    if(!a->config[0]) return;
    char path[512];
    int k=snprintf(path,sizeof(path),"%s/hidden.txt",a->config);
    if(k<=0||k>=(int)sizeof(path)) return;
    FILE *f=fopen(path,"r");
    if(!f) return;
    char line[300];
    while(fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        if(!line[0]||line[0]=='#') continue;
        int gi=game_by_rom(a,line);
        if(gi>=0&&a->hide) a->hide[gi]=1;
    }
    fclose(f);
}
void build_list(App*a){
    free(a->list); a->list=NULL; a->nlist=0;
    if(a->recent_mode && a->nrecent>0){
        int *tmp=malloc(sizeof(int)*(size_t)a->nrecent); if(!tmp) return;
        int n=0;
        for(int i=0;i<a->nrecent;i++){
            int gi=a->recent[i];
            if(gi<0||gi>=a->ngames) continue;
            if(a->hide&&a->hide[gi]) continue;
            tmp[n++]=gi;
        }
        a->list=tmp; a->nlist=n;
        if(a->list_pos<0)a->list_pos=0; if(a->list_pos>=a->nlist)a->list_pos=a->nlist?a->nlist-1:0;
        return;
    }
    a->recent_mode=0;
    if(a->coll_mode>=0&&a->ncoll>0){
        int c=a->coll_mode; if(c>=a->ncoll)c=a->ncoll-1; a->coll_mode=c;
        int first=a->coll_start[c], cnt=a->coll_start[c+1]-first;
        int *tmp=malloc((size_t)(cnt?cnt:1)*sizeof(int)); if(!tmp)return; int n=0;
        for(int i=0;i<cnt;i++){
            int gi=game_by_rom(a,a->coll_paths[first+i]);
            if(gi<0)continue;
            if(a->hide&&a->hide[gi])continue;
            if(a->set.fav_filter&&!a->fav[gi])continue;
            tmp[n++]=gi;
        }
        sort_list(a,tmp,n);
        a->list=tmp; a->nlist=n;
        if(a->list_pos<0)a->list_pos=0; if(a->list_pos>=n)a->list_pos=n?n-1:0;
        return;
    }
    a->coll_mode=-1;
    if(a->nsys<=0)return;
    int sys=a->sys_index; if(sys<0||sys>=a->nsys)sys=0;
    int first=a->systems[sys].first, cnt=a->systems[sys].count;
    int *tmp=malloc((size_t)(cnt?cnt:1)*sizeof(int)); if(!tmp)return; int n=0;
    for(int i=0;i<cnt;i++){ int gi=first+i; if(gi<0||gi>=a->ngames)continue; if(a->hide&&a->hide[gi])continue; if(a->set.fav_filter && !a->fav[gi])continue; tmp[n++]=gi; }
    sort_list(a,tmp,n);
    a->list=tmp; a->nlist=n;
    if(a->list_pos<0)a->list_pos=0; if(a->list_pos>=n)a->list_pos=n?n-1:0;
}
Game *current_game(App*a){ if(!a->list||a->nlist<=0||a->list_pos<0||a->list_pos>=a->nlist)return NULL; return &a->games[a->list[a->list_pos]]; }
System *current_system(App*a){ if(a->sys_index<0||a->sys_index>=a->nsys)return NULL; return &a->systems[a->sys_index]; }
