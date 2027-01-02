/* Find multi-disc ROM sets that have no .m3u yet, and write one playlist.
 * Disc markers: (Disc N), Disc N, Disk N, CD N, 第N碟, 盘N.
 * Writing refuses to overwrite an existing playlist and never deletes a ROM. */
#include "tsuchi.h"
#include "util.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#define M3U_MAX_DISC 8

static int ends_ci(const char *name, const char *ext){
    size_t n=strlen(name), e=strlen(ext);
    if(n<=e) return 0;
    return strcasecmp(name+n-e,ext)==0;
}
static int disc_image(const char *name){
    return ends_ci(name,".cue")||ends_ci(name,".chd")||ends_ci(name,".pbp")
        ||ends_ci(name,".iso")||ends_ci(name,".gdi")||ends_ci(name,".ccd")
        ||ends_ci(name,".mds");
}
static int skip_top(const char *name){
    return !strcasecmp(name,"APPS")||!strcasecmp(name,"System Volume Information");
}
static void trim_sep(char *s){
    size_t n=strlen(s);
    while(n>0 && (s[n-1]==' '||s[n-1]=='-'||s[n-1]=='_'||s[n-1]=='.')) s[--n]=0;
}
static void trim_open_bracket(char *s){
    trim_sep(s);
    size_t n=strlen(s);
    if(n>0 && (s[n-1]=='(' || s[n-1]=='[')){
        s[n-1]=0; trim_sep(s);
    } else if(n>=3 && (unsigned char)s[n-3]==0xEF && (unsigned char)s[n-2]==0xBC && (unsigned char)s[n-1]==0x88){
        /* full-width '（' */
        s[n-3]=0; trim_sep(s);
    }
}
static int is_cn_disc_unit(const char *s, size_t j, size_t n){
    if(j+2>=n) return 0;
    unsigned char d0=(unsigned char)s[j], d1=(unsigned char)s[j+1], d2=(unsigned char)s[j+2];
    /* 碟 (E7 A2 9F), 盘 (E7 9B 98), 盤 (E7 9B A4) */
    return (d0==0xE7 && d1==0xA2 && d2==0x9F)
        || (d0==0xE7 && d1==0x9B && (d2==0x98 || d2==0xA4));
}
/* Pull a disc number out of a file stem. Returns 1 on success. */
static int disc_parse(const char *stem, int *disc, char *base, int cap){
    if(!stem||!disc||!base||cap<2) return 0;
    char tmp[200];
    snprintf(tmp,sizeof(tmp),"%s",stem);
    size_t n=strlen(tmp);
    /* Chinese: 第N碟 / 第N盘 / 第N盤 / 盘N / 碟N / 盤N */
    int cn_at=-1, cn_v=0;
    for(size_t i=0;i+2<n;i++){
        unsigned char c0=(unsigned char)tmp[i];
        if(c0==0xE7 && (unsigned char)tmp[i+1]==0xAC && (unsigned char)tmp[i+2]==0xAC){
            /* 第 */
            size_t j=i+3; int v=0, digits=0;
            while(j<n && tmp[j]>='0'&&tmp[j]<='9' && digits<2){ v=v*10+(tmp[j]-'0'); j++; digits++; }
            if(digits && is_cn_disc_unit(tmp, j, n) && v>=1 && v<=9){
                cn_at=(int)i; cn_v=v;
            }
        } else if(is_cn_disc_unit(tmp, i, n)){
            /* 盘N / 碟N / 盤N */
            size_t j=i+3;
            while(j<n && (tmp[j]==' '||tmp[j]=='_'||tmp[j]=='-'||tmp[j]=='.')) j++;
            int v=0, digits=0;
            while(j<n && tmp[j]>='0'&&tmp[j]<='9' && digits<2){ v=v*10+(tmp[j]-'0'); j++; digits++; }
            if(digits && v>=1 && v<=9){
                cn_at=(int)i; cn_v=v;
            }
        }
    }
    if(cn_at>=0){
        tmp[cn_at]=0;
        trim_open_bracket(tmp);
        if(!tmp[0]) return 0;
        snprintf(base,(size_t)cap,"%.*s",cap-1,tmp);
        *disc=cn_v; return 1;
    }
    /* ASCII markers, last match wins so "Game Disc 1" keeps "Game". */
    static const char *marks[]={"disc","disk","cd",NULL};
    int found=0, best_at=-1, best_v=0;
    for(int m=0;marks[m];m++){
        size_t ml=strlen(marks[m]);
        for(size_t i=0;i+ml<n;i++){
            if(i>0){
                char p=tmp[i-1];
                if(isalnum((unsigned char)p)) continue;
            }
            size_t k=0;
            while(k<ml && tolower((unsigned char)tmp[i+k])==marks[m][k]) k++;
            if(k!=ml) continue;
            size_t j=i+ml;
            while(j<n && (tmp[j]==' '||tmp[j]=='_'||tmp[j]=='-'||tmp[j]=='.')) j++;
            if(j>=n||tmp[j]<'0'||tmp[j]>'9') continue;
            int v=0, digits=0;
            while(j<n && tmp[j]>='0'&&tmp[j]<='9' && digits<2){ v=v*10+(tmp[j]-'0'); j++; digits++; }
            if(v<1||v>9) continue;
            if((int)i>best_at){ best_at=(int)i; best_v=v; found=1; }
        }
    }
    if(!found) return 0;
    tmp[best_at]=0;
    /* drop a trailing '(' or '[' left by "(Disc 1)" or "[Disc 1]" */
    trim_open_bracket(tmp);
    if(!tmp[0]) return 0;
    snprintf(base,(size_t)cap,"%.*s",cap-1,tmp);
    *disc=best_v;
    return 1;
}

typedef struct {
    char folder[240];
    char stem[120];
    int ndisc;
    int disc_no[M3U_MAX_DISC];
    char file[M3U_MAX_DISC][160];
} Group;

typedef struct {
    Group *items;
    int n, cap, trunc;
} GroupVec;

static int group_find(Group *g, int n, const char *folder, const char *stem){
    for(int i=0;i<n;i++)
        if(!strcmp(g[i].folder,folder)&&!strcasecmp(g[i].stem,stem)) return i;
    return -1;
}
static int by_disc(const void *a, const void *b){
    const Group *x=a,*y=b;
    int c=strcmp(x->folder,y->folder);
    if(c) return c;
    return strcasecmp(x->stem,y->stem);
}
static void consider(GroupVec *gv, const char *folder, const char *name){
    if(!disc_image(name)) return;
    char stem[160];
    path_stem(name,stem,sizeof(stem));
    int disc=0; char base[120];
    if(!disc_parse(stem,&disc,base,(int)sizeof(base))) return;
    char m3u[400];
    if(snprintf(m3u,sizeof(m3u),"%s/%s.m3u",folder,base)>=(int)sizeof(m3u)) return;
    if(access(m3u,F_OK)==0) return;
    int at=group_find(gv->items,gv->n,folder,base);
    if(at<0){
        if(gv->n>=gv->cap){
            if(gv->cap>=2048){ gv->trunc=1; return; }
            int ncap=gv->cap?gv->cap*2:64;
            if(ncap>2048) ncap=2048;
            Group *ng=realloc(gv->items,(size_t)ncap*sizeof(Group));
            if(!ng){ gv->trunc=1; return; }
            gv->items=ng;
            gv->cap=ncap;
        }
        at=gv->n++;
        memset(&gv->items[at],0,sizeof(gv->items[at]));
        snprintf(gv->items[at].folder,sizeof(gv->items[at].folder),"%.*s",(int)sizeof(gv->items[at].folder)-1,folder);
        snprintf(gv->items[at].stem,sizeof(gv->items[at].stem),"%.*s",(int)sizeof(gv->items[at].stem)-1,base);
    }
    for(int i=0;i<gv->items[at].ndisc;i++) if(gv->items[at].disc_no[i]==disc) return;
    if(gv->items[at].ndisc>=M3U_MAX_DISC) return;
    int i=gv->items[at].ndisc++;
    gv->items[at].disc_no[i]=disc;
    snprintf(gv->items[at].file[i],sizeof(gv->items[at].file[i]),"%.*s",(int)sizeof(gv->items[at].file[i])-1,name);
}
static void scan_dir(const char *dir, GroupVec *gv){
    DIR *d=opendir(dir);
    if(!d) return;
    struct dirent *e;
    while((e=readdir(d))){
        if(e->d_name[0]=='.') continue;
        consider(gv,dir,e->d_name);
    }
    closedir(d);
}
int m3u_scan(const char **roots, int nroots, M3uGroup *out, int max, int *truncated){
    if(!roots||!out||max<=0) return -1;
    for(int r=0;r<nroots;r++) if(roots[r]&&strstr(roots[r],"..")) return -1;
    if(truncated) *truncated=0;
    GroupVec gv={0};
    gv.cap=max<64?64:max;
    gv.items=calloc((size_t)gv.cap,sizeof(Group));
    if(!gv.items) return -1;
    for(int r=0;r<nroots;r++){
        const char *root=roots[r];
        if(!root||!root[0]) continue;
        DIR *d=opendir(root);
        if(!d) continue;
        struct dirent *e;
        while((e=readdir(d))){
            if(e->d_name[0]=='.'||skip_top(e->d_name)) continue;
            char dir[512];
            if(snprintf(dir,sizeof(dir),"%s/%s",root,e->d_name)>=(int)sizeof(dir)) continue;
            struct stat st;
            if(stat(dir,&st)||!S_ISDIR(st.st_mode)) continue;
            scan_dir(dir,&gv);
            /* one nested level, same as scan_nested */
            DIR *sd=opendir(dir);
            if(!sd) continue;
            struct dirent *se;
            while((se=readdir(sd))){
                if(se->d_name[0]=='.') continue;
                char sub[800];
                if(snprintf(sub,sizeof(sub),"%s/%s",dir,se->d_name)>=(int)sizeof(sub)) continue;
                if(stat(sub,&st)||!S_ISDIR(st.st_mode)) continue;
                scan_dir(sub,&gv);
            }
            closedir(sd);
        }
        closedir(d);
    }
    /* keep groups with at least two discs, sorted by disc number */
    Group *g=gv.items;
    int n=gv.n, trunc=gv.trunc;
    int w=0;
    for(int i=0;i<n;i++){
        if(g[i].ndisc<2) continue;
        for(int a=0;a<g[i].ndisc;a++)
            for(int b=a+1;b<g[i].ndisc;b++)
                if(g[i].disc_no[b]<g[i].disc_no[a]){
                    int td=g[i].disc_no[a]; g[i].disc_no[a]=g[i].disc_no[b]; g[i].disc_no[b]=td;
                    char tf[160]; snprintf(tf,sizeof(tf),"%s",g[i].file[a]);
                    snprintf(g[i].file[a],sizeof(g[i].file[a]),"%s",g[i].file[b]);
                    snprintf(g[i].file[b],sizeof(g[i].file[b]),"%s",tf);
                }
        g[w++]=g[i];
    }
    n=w;
    if(n>1) qsort(g,(size_t)n,sizeof(Group),by_disc);
    if(n>max){ n=max; trunc=1; }
    for(int i=0;i<n;i++){
        memset(&out[i],0,sizeof(out[i]));
        snprintf(out[i].folder,sizeof(out[i].folder),"%s",g[i].folder);
        snprintf(out[i].stem,sizeof(out[i].stem),"%s",g[i].stem);
        out[i].ndisc=g[i].ndisc;
        for(int k=0;k<g[i].ndisc;k++){
            out[i].disc_no[k]=g[i].disc_no[k];
            snprintf(out[i].file[k],sizeof(out[i].file[k]),"%s",g[i].file[k]);
        }
    }
    free(g);
    if(truncated) *truncated=trunc;
    return n;
}
int m3u_write(const M3uGroup *g){
    if(!g||g->ndisc<2||!g->folder[0]||!g->stem[0]) return -1;
    if(strstr(g->folder,"..")||strstr(g->stem,"..")||strchr(g->stem,'/')) return -1;
    char path[400], tmp[408];
    if(snprintf(path,sizeof(path),"%s/%s.m3u",g->folder,g->stem)>=(int)sizeof(path)) return -1;
    if(access(path,F_OK)==0) return -1;
    if(snprintf(tmp,sizeof(tmp),"%s.tmp",path)>=(int)sizeof(tmp)) return -1;
    FILE *f=fopen(tmp,"w");
    if(!f) return -1;
    for(int i=0;i<g->ndisc;i++){
        if(!g->file[i][0]||strchr(g->file[i],'/')||strstr(g->file[i],"..")){ fclose(f); unlink(tmp); return -1; }
        fprintf(f,"%s\n",g->file[i]);
    }
    if(fclose(f)!=0){ unlink(tmp); return -1; }
    if(rename(tmp,path)!=0){ unlink(tmp); return -1; }
    return 0;
}
