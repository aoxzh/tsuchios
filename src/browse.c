/* One-level directory listing under the ROM roots.
 *
 * rel is empty for the system folders, or "GBA" / "GBA/disc" with no "..",
 * no backslash, and no leading slash. Names that exist on more than one
 * card are listed once. Callers launch a file only after browse_resolve()
 * has pinned it back under a root. */
#include "tsuchi.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *ROM_EXT[] = {
    ".zip",".7z",".rar",".nes",".smc",".sfc",".fig",".swc",".md",".gen",".smd",".bin",
    ".gba",".gbc",".gb",".psx",".cue",".chd",".pbp",".iso",".img",".nds",".n64",".z64",
    ".v64",".pce",".sgx",".sms",".gg",".ws",".wsc",".ngp",".ngc",".col",".a26",".a52",
    ".a78",".atr",".xex",".d64",".t64",".prg",".crt",".dsk",".adf",".adz",".ipf",".st",
    ".stx",".msa",".dim",".m3u",".sh",".dge",".pak",".p8",".scummvm",".exe",".bat",
    ".lua",".32x",".vb",".lnx",".lyx",".tap",".cas",".mgw",".wav",".min",".eep",
};
#define NROM_EXT ((int)(sizeof(ROM_EXT)/sizeof(ROM_EXT[0])))

static int ext_is(const char *name, const char *ext){
    size_t n=strlen(name), e=strlen(ext);
    if(n<=e) return 0;
    return strcasecmp(name+n-e, ext)==0;
}
int rom_name_ok(const char *name){
    if(!name||!name[0]) return 0;
    const char *base=name;
    for(const char *p=name;*p;p++) if(*p=='/') base=p+1;
    if(!base[0]) return 0;
    const char *dot=strrchr(base,'.');
    if(!dot||dot[1]==0) return 0;
    for(int i=0;i<NROM_EXT;i++) if(ext_is(base,ROM_EXT[i])) return 1;
    return 0;
}

static char rootbuf[4][256];

static int rel_ok(const char *rel){
    if(!rel||!*rel) return 1;
    if(rel[0]=='/'||rel[0]=='\\') return 0;
    if(strstr(rel,"..")||strchr(rel,'\\')) return 0;
    if(rel[0]=='.'&&(rel[1]==0||rel[1]=='/')) return 0;
    for(const char *p=rel;*p;p++) if(*p=='/'&&(p[1]==0||p[1]=='/')) return 0;
    return 1;
}
static int skip_top(const char *name){
    return !strcasecmp(name,"APPS")||!strcasecmp(name,"System Volume Information");
}
static int cmp_ent(const void *a,const void *b){
    const BrowseEnt *x=a,*y=b;
    if(x->is_dir!=y->is_dir) return y->is_dir-x->is_dir;
    return strcasecmp(x->name,y->name);
}
static int have(const BrowseEnt *e,int n,const char *name){
    for(int i=0;i<n;i++) if(!strcmp(e[i].name,name)) return 1;
    return 0;
}
static int push(BrowseEnt *out,int n,int max,int *trunc,const char *name,int is_dir){
    if(!name||!name[0]||name[0]=='.') return n;
    if(have(out,n,name)) return n;
    if(n>=max){ if(trunc) *trunc=1; return n; }
    snprintf(out[n].name,sizeof(out[n].name),"%s",name);
    out[n].is_dir=is_dir?1:0;
    return n+1;
}

int browse_roots(const char **out,int max){
    if(!out||max<=0) return 0;
    const char *e=getenv("TSUCHI_ROMS");
    if(!e||!*e){
        int n=0;
        if(max>0) out[n++]="/mnt/sdcard/Roms";
        if(max>1) out[n++]="/mnt/mmc/Roms";
        return n;
    }
    int n=0;
    const char *p=e;
    while(*p&&n<max&&n<4){
        const char *sep=strchr(p,':');
        size_t len=sep?(size_t)(sep-p):strlen(p);
        if(len>0&&len<sizeof(rootbuf[0])){
            memcpy(rootbuf[n],p,len); rootbuf[n][len]=0;
            out[n]=rootbuf[n]; n++;
        }
        p=sep?sep+1:p+len;
    }
    return n;
}

int browse_list(const char **roots,int nroots,const char *rel,BrowseEnt *out,int max,int *truncated){
    if(truncated) *truncated=0;
    if(!roots||nroots<=0||!out||max<=0||!rel_ok(rel)) return -1;
    int n=0, trunc=0;
    int top=!rel||!*rel;
    for(int r=0;r<nroots;r++){
        if(!roots[r]||!roots[r][0]) continue;
        char dir[512];
        int k=top?snprintf(dir,sizeof(dir),"%s",roots[r])
                 :snprintf(dir,sizeof(dir),"%s/%s",roots[r],rel);
        if(k<=0||k>=(int)sizeof(dir)) continue;
        DIR *d=opendir(dir); if(!d) continue;
        struct dirent *e;
        while((e=readdir(d))){
            if(e->d_name[0]=='.') continue;
            if(top&&skip_top(e->d_name)) continue;
            char full[700];
            if(snprintf(full,sizeof(full),"%s/%s",dir,e->d_name)>=(int)sizeof(full)) continue;
            struct stat st;
            if(stat(full,&st)) continue;
            if(S_ISDIR(st.st_mode)) n=push(out,n,max,&trunc,e->d_name,1);
            else if(!top&&S_ISREG(st.st_mode)) n=push(out,n,max,&trunc,e->d_name,0);
        }
        closedir(d);
    }
    if(n>1) qsort(out,(size_t)n,sizeof(out[0]),cmp_ent);
    if(truncated) *truncated=trunc;
    return n;
}

int browse_resolve(const char **roots,int nroots,const char *rel,const char *name,char *out,int cap){
    if(!out||cap<=0||!name||!name[0]||strchr(name,'/')||!rel_ok(rel)) return -1;
    if(name[0]=='.') return -1;
    for(int r=0;r<nroots;r++){
        if(!roots[r]||!roots[r][0]) continue;
        int k;
        if(!rel||!*rel) k=snprintf(out,(size_t)cap,"%s/%s",roots[r],name);
        else k=snprintf(out,(size_t)cap,"%s/%s/%s",roots[r],rel,name);
        if(k<=0||k>=cap) continue;
        if(access(out,F_OK)==0) return 0;
    }
    out[0]=0;
    return -1;
}

int browse_system_id(const char **roots,int nroots,const char *full,char *out,int cap){
    if(!out||cap<=1||!full||!roots) return -1;
    out[0]=0;
    for(int r=0;r<nroots;r++){
        const char *root=roots[r];
        if(!root||!root[0]) continue;
        size_t n=strlen(root);
        if(strncmp(full,root,n)!=0||full[n]!='/') continue;
        const char *id=full+n+1;
        const char *sl=strchr(id,'/');
        if(!sl||sl==id) return -1;
        int len=(int)(sl-id);
        if(len>=cap) return -1;
        memcpy(out,id,(size_t)len);
        out[len]=0;
        if(strchr(out,'/')||strstr(out,"..")){ out[0]=0; return -1; }
        return 0;
    }
    return -1;
}

static int skip_walk_dir(const char *name){
    return !strcasecmp(name,"Imgs")||!strcasecmp(name,"media")||!strcasecmp(name,"saves");
}
int dir_walk(const char *dir,int depth,
             int (*keep)(const char *name,void *ctx),
             void (*onfile)(const char *path,void *ctx),void *ctx){
    if(!dir||!keep||!onfile||depth<0) return 0;
    DIR *d=opendir(dir); if(!d) return 0;
    int n=0;
    struct dirent *e;
    while((e=readdir(d))){
        if(e->d_name[0]=='.') continue;
        char full[700];
        int k=snprintf(full,sizeof(full),"%s/%s",dir,e->d_name);
        if(k<=0||k>=(int)sizeof(full)) continue;
        struct stat st;
        if(stat(full,&st)) continue;
        if(S_ISDIR(st.st_mode)){
            if(depth>0&&!skip_walk_dir(e->d_name))
                n+=dir_walk(full,depth-1,keep,onfile,ctx);
            continue;
        }
        if(!S_ISREG(st.st_mode)||st.st_size<=0) continue;
        if(!keep(e->d_name,ctx)) continue;
        onfile(full,ctx);
        n++;
    }
    closedir(d);
    return n;
}

typedef struct { FILE *out; char sys[160]; } GameOut;
static int keep_listed_rom(const char *name,void *ctx){
    (void)ctx;
    return rom_name_ok(name);
}
static void emit_game(const char *path,void *ctx){
    GameOut *g=ctx;
    if(g&&g->out) fprintf(g->out,"%s\t%s\n",g->sys,path);
}
int games_list(const char **roots,int nroots,int depth,FILE *out){
    if(!roots||!out) return -1;
    if(depth<0) depth=0;
    if(depth>2) depth=2;
    int n=0;
    for(int r=0;r<nroots;r++){
        const char *root=roots[r];
        if(!root||!root[0]) continue;
        DIR *d=opendir(root);
        if(!d) continue;
        struct dirent *e;
        while((e=readdir(d))){
            if(e->d_name[0]=='.'||skip_top(e->d_name)) continue;
            size_t rl=strlen(root), nl=strlen(e->d_name);
            if(rl+nl+2>700||nl>=160) continue;
            char dir[700];
            memcpy(dir,root,rl);
            dir[rl]='/';
            memcpy(dir+rl+1,e->d_name,nl+1);
            struct stat st;
            if(stat(dir,&st)||!S_ISDIR(st.st_mode)) continue;
            GameOut g;
            g.out=out;
            memcpy(g.sys,e->d_name,nl+1);
            n+=dir_walk(dir,depth,keep_listed_rom,emit_game,&g);
        }
        closedir(d);
    }
    return n;
}
