/* Named collections: <config>/collections.txt, INI-ish so a human can edit it
 * over SSH:
 *   [Collection name]
 *   /mnt/sdcard/Roms/FC/Game.nes
 * ROM paths (not indices) survive rescans; a game that disappeared is skipped
 * when the list is built. Names are limited to 39 bytes and no ']'.
 *
 * Kept apart from data.c so the save/load/toggle logic can be tested on a PC
 * (tools/tests/test-collections.sh) without the scan, fonts or display. */
#define _GNU_SOURCE
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

void collection_load(App*a){
    a->ncoll=0; a->coll_total=0; a->coll_cap=0; a->coll_paths=NULL; a->coll_start[0]=0;
    char path[512]; snprintf(path,sizeof(path),"%s/collections.txt",a->config);
    FILE*f=fopen(path,"r"); if(!f)return;
    char line[600]; int cur=-1;
    while(fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        if(!line[0]) continue;
        if(line[0]=='['){
            char*e=strchr(line,']'); if(!e){ cur=-1; continue; } *e=0;
            if(a->ncoll>=8){ cur=-1; continue; }
            snprintf(a->coll_name[a->ncoll],sizeof(a->coll_name[0]),"%.*s",(int)sizeof(a->coll_name[0])-1,line+1);
            cur=a->ncoll++;
            a->coll_start[cur]=a->coll_total;
            continue;
        }
        if(cur<0) continue;
        if(a->coll_total>=a->coll_cap){
            int nc=a->coll_cap?a->coll_cap*2:64;
            void*np=realloc(a->coll_paths,(size_t)nc*sizeof(*a->coll_paths));
            if(!np)break;
            a->coll_paths=np; a->coll_cap=nc;
        }
        snprintf(a->coll_paths[a->coll_total],sizeof(a->coll_paths[0]),"%.*s",(int)sizeof(a->coll_paths[0])-1,line);
        a->coll_total++;
    }
    fclose(f);
    a->coll_start[a->ncoll]=a->coll_total;
}
static void collection_save(App*a){
    char path[512],tmp[520]; snprintf(path,sizeof(path),"%s/collections.txt",a->config); snprintf(tmp,sizeof(tmp),"%s.tmp",path);
    FILE*f=fopen(tmp,"w"); if(!f)return;
    for(int c=0;c<a->ncoll;c++){
        fprintf(f,"[%s]\n",a->coll_name[c]);
        for(int i=a->coll_start[c];i<a->coll_start[c+1];i++) fprintf(f,"%s\n",a->coll_paths[i]);
    }
    fclose(f); rename(tmp,path);
}
int collection_create(App*a,const char*name){
    char b[40]; int o=0;
    const char*p=name; while(*p==' '||*p=='\t')p++;
    for(;*p&&o<39;p++){
        if(*p=='\n'||*p=='\r'||*p=='['||*p==']') continue;
        b[o++]=*p;
    }
    while(o>0&&(b[o-1]==' '||b[o-1]=='\t'))o--;
    b[o]=0; if(!b[0])return -1;
    for(int i=0;i<a->ncoll;i++) if(!strcasecmp(a->coll_name[i],b)) return i;
    if(a->ncoll>=8)return -1;
    snprintf(a->coll_name[a->ncoll],sizeof(a->coll_name[0]),"%s",b);
    a->coll_start[a->ncoll]=a->coll_total;
    a->ncoll++;
    a->coll_start[a->ncoll]=a->coll_total;
    collection_save(a);
    return a->ncoll-1;
}
int collection_has(App*a,int idx,const char*rom){
    if(idx<0||idx>=a->ncoll)return 0;
    for(int i=a->coll_start[idx];i<a->coll_start[idx+1];i++)
        if(!strcmp(a->coll_paths[i],rom))return 1;
    return 0;
}
int collection_toggle(App*a,int idx,const char*rom){
    if(idx<0||idx>=a->ncoll)return -1;
    for(int i=a->coll_start[idx];i<a->coll_start[idx+1];i++){
        if(strcmp(a->coll_paths[i],rom))continue;
        memmove(&a->coll_paths[i],&a->coll_paths[i+1],
                (size_t)(a->coll_total-i-1)*sizeof(*a->coll_paths));
        a->coll_total--;
        for(int k=idx+1;k<=a->ncoll;k++)a->coll_start[k]--;
        collection_save(a);
        return 0;
    }
    if(a->coll_total>=a->coll_cap){
        int nc=a->coll_cap?a->coll_cap*2:64;
        void*np=realloc(a->coll_paths,(size_t)nc*sizeof(*a->coll_paths));
        if(!np)return -1;
        a->coll_paths=np; a->coll_cap=nc;
    }
    int at=a->coll_start[idx+1];
    memmove(&a->coll_paths[at+1],&a->coll_paths[at],
            (size_t)(a->coll_total-at)*sizeof(*a->coll_paths));
    snprintf(a->coll_paths[at],sizeof(a->coll_paths[0]),"%s",rom);
    a->coll_total++;
    for(int k=idx+1;k<=a->ncoll;k++)a->coll_start[k]++;
    collection_save(a);
    return 1;
}
