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
/* Pull a disc number out of a file stem. Returns 1 on success. */
static int disc_parse(const char *stem, int *disc, char *base, int cap){
    if(!stem||!disc||!base||cap<2) return 0;
    char tmp[200];
    snprintf(tmp,sizeof(tmp),"%s",stem);
    size_t n=strlen(tmp);
    /* Chinese: 第N碟 / 第N盘 / 盘N / 碟N */
    for(size_t i=0;i<n;i++){
        unsigned char c0=(unsigned char)tmp[i];
        if(c0==0xE7 && i+2<n && (unsigned char)tmp[i+1]==0xAC && (unsigned char)tmp[i+2]==0xAC){
            /* 第 */
            size_t j=i+3; int v=0, digits=0;
            while(j<n && tmp[j]>='0'&&tmp[j]<='9' && digits<2){ v=v*10+(tmp[j]-'0'); j++; digits++; }
            if(digits && j+2<n+1){
                unsigned char d0=(unsigned char)tmp[j];
                if((d0==0xE7 && (unsigned char)tmp[j+1]==0xA2 && ((unsigned char)tmp[j+2]==0x9F || (unsigned char)tmp[j+2]==0x98))
                   || (d0==0xE7 && (unsigned char)tmp[j+1]==0x9B && (unsigned char)tmp[j+2]==0x98)){
                    /* 碟 or 盘 */
                    tmp[i]=0; trim_sep(tmp);
                    if(!tmp[0]||v<1||v>9) return 0;
                    snprintf(base,(size_t)cap,"%.*s",cap-1,tmp);
                    *disc=v; return 1;
                }
            }
        }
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
    /* drop a trailing '(' left by "(Disc 1)" */
    trim_sep(tmp);
    n=strlen(tmp);
    if(n>0 && tmp[n-1]=='('){ tmp[n-1]=0; trim_sep(tmp); }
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
static void consider(Group *g, int *n, int max, int *trunc,
                     const char *folder, const char *name){
    if(!disc_image(name)) return;
    char stem[160];
    path_stem(name,stem,sizeof(stem));
    int disc=0; char base[120];
    if(!disc_parse(stem,&disc,base,(int)sizeof(base))) return;
    char m3u[400];
    if(snprintf(m3u,sizeof(m3u),"%s/%s.m3u",folder,base)>=(int)sizeof(m3u)) return;
    if(access(m3u,F_OK)==0) return;
    int at=group_find(g,*n,folder,base);
    if(at<0){
        if(*n>=max){ if(trunc)*trunc=1; return; }
        at=(*n)++;
        memset(&g[at],0,sizeof(g[at]));
        snprintf(g[at].folder,sizeof(g[at].folder),"%.*s",(int)sizeof(g[at].folder)-1,folder);
        snprintf(g[at].stem,sizeof(g[at].stem),"%.*s",(int)sizeof(g[at].stem)-1,base);
    }
    for(int i=0;i<g[at].ndisc;i++) if(g[at].disc_no[i]==disc) return;
    if(g[at].ndisc>=M3U_MAX_DISC) return;
    int i=g[at].ndisc++;
    g[at].disc_no[i]=disc;
    snprintf(g[at].file[i],sizeof(g[at].file[i]),"%.*s",(int)sizeof(g[at].file[i])-1,name);
}
static void scan_dir(const char *dir, Group *g, int *n, int max, int *trunc){
    DIR *d=opendir(dir);
    if(!d) return;
    struct dirent *e;
    while((e=readdir(d))){
        if(e->d_name[0]=='.') continue;
        consider(g,n,max,trunc,dir,e->d_name);
    }
    closedir(d);
}
int m3u_scan(const char **roots, int nroots, M3uGroup *out, int max, int *truncated){
    if(!roots||!out||max<=0) return -1;
    for(int r=0;r<nroots;r++) if(roots[r]&&strstr(roots[r],"..")) return -1;
    if(truncated) *truncated=0;
    Group *g=calloc((size_t)max,sizeof(Group));
    if(!g) return -1;
    int n=0, trunc=0;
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
            scan_dir(dir,g,&n,max,&trunc);
            /* one nested level, same as scan_nested */
            DIR *sd=opendir(dir);
            if(!sd) continue;
            struct dirent *se;
            while((se=readdir(sd))){
                if(se->d_name[0]=='.') continue;
                char sub[800];
                if(snprintf(sub,sizeof(sub),"%s/%s",dir,se->d_name)>=(int)sizeof(sub)) continue;
                if(stat(sub,&st)||!S_ISDIR(st.st_mode)) continue;
                scan_dir(sub,g,&n,max,&trunc);
            }
            closedir(sd);
        }
        closedir(d);
    }
    /* keep groups with at least two discs, sorted by disc number */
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
