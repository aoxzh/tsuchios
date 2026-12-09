/* Read <config>/playtime.txt without loading the game library.
 * Each line is "<seconds>\t<launches>\t<rom>". Bad lines are skipped.
 * The result is the longest sessions first. */
#include "tsuchi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int later(const ActivityRow *a, const ActivityRow *b){
    if(a->secs!=b->secs) return a->secs<b->secs;
    if(a->launches!=b->launches) return a->launches<b->launches;
    return strcmp(a->rom,b->rom)>0;
}
static void keep(ActivityRow *best, int *n, int max, unsigned secs, unsigned launches, const char *rom){
    if(!rom||!rom[0]||max<=0) return;
    ActivityRow row;
    row.secs=secs;
    row.launches=launches;
    size_t L=strlen(rom);
    if(L>=sizeof(row.rom)) L=sizeof(row.rom)-1;
    memcpy(row.rom,rom,L);
    row.rom[L]=0;
    int pos=0;
    while(pos<*n && later(&row,&best[pos])) pos++;
    if(pos>=max) return;
    if(*n<max) (*n)++;
    for(int j=*n-1;j>pos;j--) best[j]=best[j-1];
    best[pos]=row;
}
int activity_top(const char *path, ActivityRow *out, int max){
    if(!path||!out||max<=0) return -1;
    if(max>8) max=8;
    ActivityRow best[8];
    int n=0;
    FILE *f=fopen(path,"r");
    if(!f) return 0;
    char line[700];
    while(fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        if(!line[0]||line[0]=='#') continue;
        char *t1=strchr(line,'\t');
        char *t2=t1?strchr(t1+1,'\t'):NULL;
        if(!t1||!t2||!t2[1]) continue;
        *t1=0; *t2=0;
        char *e=NULL;
        unsigned long secs=strtoul(line,&e,10);
        if(!e||*e) continue;
        unsigned long launches=strtoul(t1+1,&e,10);
        if(!e||*e) continue;
        keep(best,&n,max,(unsigned)secs,(unsigned)launches,t2+1);
    }
    fclose(f);
    for(int i=0;i<n;i++) out[i]=best[i];
    return n;
}
