/* <config>/fav.txt: one ROM path per line, the same games as fav.bin.
 * Paths, so a rescan does not renumber them. The bitset stays the launcher's
 * own copy; this file is what agents and the LAN page read. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

int fav_paths_write(const char *path, const char *const *roms, int n){
    if(!path||!path[0]) return -1;
    char tmp[540];
    int k=snprintf(tmp,sizeof(tmp),"%s.tmp",path);
    if(k<=0||k>=(int)sizeof(tmp)) return -1;
    FILE *f=fopen(tmp,"w");
    if(!f) return -1;
    if(n<0) n=0;
    for(int i=0;i<n;i++){
        const char *r=roms?roms[i]:NULL;
        if(!r||!r[0]) continue;
        if(strchr(r,'\n')||strchr(r,'\r')) continue;
        fprintf(f,"%s\n",r);
    }
    if(fclose(f)!=0){ remove(tmp); return -1; }
    if(rename(tmp,path)!=0){ remove(tmp); return -1; }
    return 0;
}
/* Rewrite fav.txt as the favourites that are in the library now, then any
 * earlier path that is not in the library. A missing ROM stays listed so
 * 游戏库检查 can show it, and so putting the file back restores the star.
 * in_library may be NULL, which keeps every earlier path that is not already
 * in keep. */
int fav_paths_rewrite(const char *path, const char *const *keep, int nkeep,
                      int (*in_library)(const char *rom, void *ctx), void *ctx){
    if(!path||!path[0]) return -1;
    char old[64][180];
    int nold=fav_paths_read(path,old,64);
    if(nold<0) nold=0;
    const char *out[128];
    int n=0;
    if(nkeep<0) nkeep=0;
    for(int i=0;i<nkeep&&n<128;i++){
        const char *r=keep?keep[i]:NULL;
        if(!r||!r[0]||strchr(r,'\n')||strchr(r,'\r')) continue;
        int dup=0;
        for(int k=0;k<n;k++) if(!strcmp(out[k],r)){ dup=1; break; }
        if(!dup) out[n++]=r;
    }
    for(int i=0;i<nold&&n<128;i++){
        if(in_library&&in_library(old[i],ctx)) continue;
        int dup=0;
        for(int k=0;k<n;k++) if(!strcmp(out[k],old[i])){ dup=1; break; }
        if(!dup) out[n++]=old[i];
    }
    return fav_paths_write(path,out,n);
}
int fav_paths_read(const char *path, char rows[][180], int max){
    if(!path||!rows||max<=0) return -1;
    FILE *f=fopen(path,"r");
    if(!f) return 0;
    int n=0;
    char line[300];
    while(n<max&&fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        if(!line[0]||line[0]=='#') continue;
        size_t L=strlen(line);
        if(L>=180) L=179;
        memcpy(rows[n],line,L);
        rows[n][L]=0;
        n++;
    }
    fclose(f);
    return n;
}
