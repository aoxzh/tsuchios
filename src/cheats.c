/* ROMs that have a same-stem .cht in the same directory.
 * The cheat file is only checked with access(). It is not read and not enabled.
 * A root or name containing ".." is rejected and never opened. */
#include "tsuchi.h"
#include "util.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct { char (*rows)[240]; int n, cap, trunc; } Acc;

static int keep_rom(const char *name, void *ctx){
    (void)ctx;
    return rom_name_ok(name);
}
static int has_cht(const char *rom){
    const char *base=path_basename(rom);
    if(!base||!base[0]||strstr(rom,"..")||strstr(base,"..")) return 0;
    const char *dot=strrchr(base,'.');
    size_t stem=dot&&dot!=base?(size_t)(dot-base):strlen(base);
    size_t full=strlen(rom), bl=strlen(base);
    if(stem==0||stem>160||full<bl+1) return 0;
    size_t dlen=full-bl-1;
    if(dlen+1+stem+4+1>700) return 0;
    char p[700];
    memcpy(p,rom,dlen);
    p[dlen]='/';
    memcpy(p+dlen+1,base,stem);
    memcpy(p+dlen+1+stem,".cht",5);
    return access(p,R_OK)==0;
}
static void take(const char *path, void *ctx){
    Acc *a=ctx;
    if(!has_cht(path)) return;
    size_t n=strlen(path);
    if(n==0||n>=240){ a->trunc=1; return; }
    if(a->n>=a->cap){ a->trunc=1; return; }
    memcpy(a->rows[a->n],path,n+1);
    a->n++;
}
static int skip_top(const char *name){
    return !strcasecmp(name,"APPS")||!strcasecmp(name,"System Volume Information");
}
static int by_path(const void *a, const void *b){
    return strcmp((const char *)a, (const char *)b);
}
int cheat_scan(const char **roots, int nroots, char lines[][240], int max, int *truncated){
    if(!roots||!lines||max<=0) return -1;
    for(int r=0;r<nroots;r++) if(roots[r]&&strstr(roots[r],"..")) return -1;
    if(truncated) *truncated=0;
    char found[64][240];
    Acc a;
    a.rows=found;
    a.n=0;
    a.cap=64;
    a.trunc=0;
    for(int r=0;r<nroots;r++){
        const char *root=roots[r];
        if(!root||!root[0]) continue;
        DIR *d=opendir(root);
        if(!d) continue;
        struct dirent *e;
        while((e=readdir(d))){
            if(e->d_name[0]=='.'||skip_top(e->d_name)) continue;
            size_t rl=strlen(root), nl=strlen(e->d_name);
            if(rl+1+nl>=700) continue;
            char dir[700];
            memcpy(dir,root,rl);
            dir[rl]='/';
            memcpy(dir+rl+1,e->d_name,nl+1);
            struct stat st;
            if(stat(dir,&st)||!S_ISDIR(st.st_mode)) continue;
            dir_walk(dir,2,keep_rom,take,&a);
        }
        closedir(d);
    }
    if(a.n>1) qsort(found,(size_t)a.n,240,by_path);
    int outn=a.n<max?a.n:max;
    if(a.n>max) a.trunc=1;
    for(int i=0;i<outn;i++) memcpy(lines[i],found[i],240);
    if(truncated) *truncated=a.trunc;
    return outn;
}

static void cheat_clean(const char *src, char *dst, size_t cap){
    if(!dst || cap==0) return;
    size_t o=0;
    if(src){
        for(const unsigned char *p=(const unsigned char *)src; *p && o+1<cap; p++){
            if(*p<0x20 || *p==0x7f || *p=='"') continue;
            dst[o++]=(char)*p;
        }
    }
    dst[o]=0;
}

static void cheat_unquote(const char *v, char *dst, size_t cap){
    if(!dst || cap==0) return;
    while(*v==' ' || *v=='\t') v++;
    size_t len=strlen(v);
    while(len>0 && (v[len-1]==' ' || v[len-1]=='\t')) len--;
    if(len>=2 && v[0]=='"' && v[len-1]=='"'){ v++; len-=2; }
    size_t o=0;
    for(size_t i=0; i<len && o+1<cap; i++){
        if((unsigned char)v[i]<0x20) continue;
        dst[o++]=v[i];
    }
    dst[o]=0;
}

int cheat_path_for_rom(const char *rom, char *out, int cap){
    if(!rom || !rom[0] || !out || cap<16) return -1;
    const char *base=path_basename(rom);
    if(!base || !base[0] || strstr(rom,"..") || strstr(base,"..")) return -1;
    const char *dot=strrchr(base,'.');
    size_t stem=(dot && dot!=base) ? (size_t)(dot-base) : strlen(base);
    size_t full=strlen(rom), bl=strlen(base);
    if(stem==0 || full<bl+1) return -1;
    size_t dlen=full-bl-1;
    if((int)(dlen+1+stem+4+1) > cap) return -1;
    memcpy(out, rom, dlen);
    out[dlen]='/';
    memcpy(out+dlen+1, base, stem);
    memcpy(out+dlen+1+stem, ".cht", 5);
    return access(out, R_OK)==0 ? 0 : -1;
}

int cheat_load(const char *cht_path, CheatEntry *out, int max){
    if(!cht_path || !cht_path[0] || strstr(cht_path,"..") || !out || max<=0) return -1;
    FILE *f=fopen(cht_path, "r");
    if(!f) return -1;
    memset(out, 0, (size_t)max * sizeof(*out));
    int declared=0, max_idx=-1;
    char line[512];
    while(fgets(line, sizeof(line), f)){
        line[strcspn(line, "\r\n")]=0;
        char *p=line;
        while(*p==' ' || *p=='\t') p++;
        if(!*p || *p=='#') continue;
        char *eq=strchr(p, '=');
        if(!eq) continue;
        *eq=0;
        char *k=p;
        size_t kl=strlen(k);
        while(kl>0 && (k[kl-1]==' ' || k[kl-1]=='\t')) k[--kl]=0;
        const char *v=eq+1;
        if(!strcmp(k, "cheats")){
            char num[32]; cheat_unquote(v, num, sizeof(num));
            int n=atoi(num);
            if(n>0) declared=n;
            continue;
        }
        if(strncmp(k, "cheat", 5)!=0) continue;
        char *end=NULL;
        long idx=strtol(k+5, &end, 10);
        if(!end || *end!='_' || idx<0 || idx>=max) continue;
        if((int)idx > max_idx) max_idx=(int)idx;
        const char *field=end+1;
        if(!strcmp(field, "desc")){
            cheat_unquote(v, out[idx].desc, sizeof(out[idx].desc));
        } else if(!strcmp(field, "code")){
            cheat_unquote(v, out[idx].code, sizeof(out[idx].code));
        } else if(!strcmp(field, "enable")){
            char b[16]; cheat_unquote(v, b, sizeof(b));
            out[idx].enabled=(!strcasecmp(b,"true") || !strcmp(b,"1")) ? 1 : 0;
        }
    }
    fclose(f);
    int n=declared;
    if(max_idx+1 > n) n=max_idx+1;
    if(n > max) n=max;
    for(int i=0;i<n;i++){
        if(!out[i].desc[0]) snprintf(out[i].desc, sizeof(out[i].desc), "Cheat %d", i+1);
    }
    return n;
}

int cheat_save(const char *cht_path, const CheatEntry *entries, int count){
    if(!cht_path || !cht_path[0] || strstr(cht_path,"..") || (!entries && count>0) || count<0) return -1;
    char tmp[720];
    if(snprintf(tmp, sizeof(tmp), "%s.tmp", cht_path) >= (int)sizeof(tmp)) return -1;
    FILE *f=fopen(tmp, "w");
    if(!f) return -1;
    fprintf(f, "cheats = %d\n\n", count);
    for(int i=0;i<count;i++){
        char desc[96], code[128];
        cheat_clean(entries[i].desc, desc, sizeof(desc));
        cheat_clean(entries[i].code, code, sizeof(code));
        fprintf(f, "cheat%d_desc = \"%s\"\n", i, desc);
        fprintf(f, "cheat%d_code = \"%s\"\n", i, code);
        fprintf(f, "cheat%d_enable = %s\n\n", i, entries[i].enabled ? "true" : "false");
    }
    if(fclose(f)!=0){ remove(tmp); return -1; }
    if(rename(tmp, cht_path)!=0){ remove(tmp); return -1; }
    return 0;
}

int cheat_enabled_count(const char *cht_path, int *total_out){
    if(total_out) *total_out=0;
    CheatEntry entries[64];
    int n=cheat_load(cht_path, entries, 64);
    if(n<0) return -1;
    int on=0;
    for(int i=0;i<n;i++) if(entries[i].enabled) on++;
    if(total_out) *total_out=n;
    return on;
}
