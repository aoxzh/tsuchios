/* <config>/hidden.txt: one ROM path per line. The game list skips these.
 * The folder browser can still open the file. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int rom_ok(const char *rom){
    return rom&&rom[0]&&!strchr(rom,'\t')&&!strchr(rom,'\n')&&!strchr(rom,'\r');
}
int hidden_has(const char *path, const char *rom){
    if(!path||!rom_ok(rom)) return 0;
    FILE *f=fopen(path,"r");
    if(!f) return 0;
    char line[300];
    int yes=0;
    while(fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        if(!strcmp(line,rom)){ yes=1; break; }
    }
    fclose(f);
    return yes;
}
int hidden_set(const char *path, const char *rom, int hide){
    if(!path||!path[0]||!rom_ok(rom)) return -1;
    if(hide!=0&&hide!=1) return -1;
    char tmp[540];
    int k=snprintf(tmp,sizeof(tmp),"%s.tmp",path);
    if(k<=0||k>=(int)sizeof(tmp)) return -1;
    FILE *in=fopen(path,"r");
    FILE *out=fopen(tmp,"w");
    if(!out){ if(in) fclose(in); return -1; }
    if(in){
        char line[300];
        while(fgets(line,sizeof(line),in)){
            char keep[300];
            size_t n=strlen(line);
            if(n>=sizeof(keep)) n=sizeof(keep)-1;
            memcpy(keep,line,n);
            keep[n]=0;
            keep[strcspn(keep,"\r\n")]=0;
            if(!strcmp(keep,rom)) continue;
            if(!keep[0]) continue;
            fprintf(out,"%s\n",keep);
        }
        fclose(in);
    }
    if(hide) fprintf(out,"%s\n",rom);
    if(fclose(out)!=0){ remove(tmp); return -1; }
    if(rename(tmp,path)!=0){ remove(tmp); return -1; }
    return 0;
}
int hidden_read(const char *path, char rows[][180], int max){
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
