/* Host test for stale list entries. No display. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int fails;
static void check(int ok, const char *msg){
    if(!ok){ fprintf(stderr,"FAIL %s\n",msg); fails++; }
}

static void write_file(const char *path, const char *text){
    FILE *f=fopen(path,"w");
    if(!f){ perror(path); fails++; return; }
    fputs(text,f);
    fclose(f);
}

int main(int argc, char **argv){
    if(argc<2) return 2;
    char cfg[400], keep[480], gone[480], hist[480], fav[480], hid[480], coll[480];
    snprintf(cfg,sizeof(cfg),"%s/cfg",argv[1]);
    snprintf(keep,sizeof(keep),"%s/keep.gba",argv[1]);
    snprintf(gone,sizeof(gone),"%s/gone.gba",argv[1]);
    snprintf(hist,sizeof(hist),"%s/history.txt",cfg);
    snprintf(fav,sizeof(fav),"%s/fav.txt",cfg);
    snprintf(hid,sizeof(hid),"%s/hidden.txt",cfg);
    snprintf(coll,sizeof(coll),"%s/collections.txt",cfg);
    if(mkdir(cfg,0755)!=0) return 2;
    write_file(keep,"rom\n");

    char body[1200];
    snprintf(body,sizeof(body),"%s\n%s\n",gone,keep);
    write_file(hist,body);
    write_file(fav,body);
    write_file(hid,gone);
    snprintf(body,sizeof(body),"[通勤]\n%s\n%s\n",gone,keep);
    write_file(coll,body);

    char lines[16][240];
    int trunc=0;
    int n=stale_scan(cfg,lines,16,&trunc);
    check(n==4,"one stale path in each list");
    check(trunc==0,"short lists are not truncated");
    int saw_h=0,saw_f=0,saw_d=0,saw_c=0;
    for(int i=0;i<n;i++){
        if(!strncmp(lines[i],"history\t",8)&&strstr(lines[i],gone)) saw_h=1;
        if(!strncmp(lines[i],"fav\t",4)&&strstr(lines[i],gone)) saw_f=1;
        if(!strncmp(lines[i],"hidden\t",7)&&strstr(lines[i],gone)) saw_d=1;
        if(!strncmp(lines[i],"collection\t",11)&&strstr(lines[i],gone)) saw_c=1;
        check(strstr(lines[i],keep)==NULL,"a ROM that is still there is not stale");
    }
    check(saw_h&&saw_f&&saw_d&&saw_c,"each list reports its missing path");

    check(stale_drop(cfg,"history",gone)==0,"drop the stale history row");
    check(stale_drop(cfg,"history",keep)!=0,"a ROM that is still there is not dropped");
    check(stale_drop(cfg,"history","/tmp/../gone.gba")!=0,"dot-dot is refused");
    n=stale_scan(cfg,lines,16,&trunc);
    check(n==3,"history row is gone");
    saw_h=0;
    for(int i=0;i<n;i++) if(!strncmp(lines[i],"history\t",8)) saw_h=1;
    check(!saw_h,"history no longer reports the dropped path");

    FILE *f=fopen(hist,"r");
    char left[600]="";
    if(f){ if(fgets(left,sizeof(left),f)) left[strcspn(left,"\r\n")]=0; fclose(f); }
    check(!strcmp(left,keep),"the ROM that is still there stays in history");

    if(fails){ fprintf(stderr,"%d checks failed\n",fails); return 1; }
    printf("PASS stale_test\n");
    return 0;
}
