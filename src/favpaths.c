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
